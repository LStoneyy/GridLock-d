#include "core/bot.hpp"

#include <cmath>
#include <sstream>
#include <vector>

#include "core/session.hpp"
#include "core/solver.hpp"

namespace gridlock {

namespace {

constexpr double kDt = 1.0 / kStepsPerSecond;
constexpr double kBotMaxSpeed = 20.0;      // px/s, see specs/05-level-pruefer.md
constexpr double kSteerLockEps = 0.001;    // rad, "close enough to full lock / straight"
constexpr double kStopSpeedEps = 0.3;      // px/s, "close enough to standstill"
constexpr long kMaxStepsPerSegment = 3600; // 30s of sim time at 120Hz: a generous per-segment cap
constexpr long kMaxTotalSteps = 120 * 600; // 10 minutes of sim time: an overall runaway guard
constexpr int kMaxSegments = 100;
constexpr double kDeviationPosPx = 0.3;
constexpr double kDeviationAngleDeg = 1.0;
constexpr double kPi = 3.14159265358979323846;

Pose rearFromCentre(const Pose& centre, double halfWheelbase) {
    const Vec2 heading{std::cos(centre.angle), std::sin(centre.angle)};
    return Pose{centre.pos - heading * halfWheelbase, centre.angle};
}

// One run of consecutive PathSteps sharing the same direction and steer; endPose is the last
// step's (centre) pose in that run; length is the rear axle's arc length up to there.
struct Segment {
    int direction = 0;
    int steer = 0;
    Pose endPose;
    double length = 0.0;
};

// Rear-axle arc length between two poses on the same constant-steer arc (each less than half
// a turn apart, which single path steps always are).
double arcLengthBetween(const Pose& a, const Pose& b, double halfWheelbase) {
    const double chord = (rearFromCentre(b, halfWheelbase).pos - rearFromCentre(a, halfWheelbase).pos).length();
    const double halfTurn = std::fabs(normalizeAngle(b.angle - a.angle)) / 2.0;
    return halfTurn < 1e-6 ? chord : chord * halfTurn / std::sin(halfTurn);
}

std::vector<Segment> mergeToSegments(const Pose& start, const std::vector<PathStep>& path, double halfWheelbase) {
    std::vector<Segment> segments;
    Pose previous = start;
    for (const PathStep& step : path) {
        const double stepLength = arcLengthBetween(previous, step.pose, halfWheelbase);
        previous = step.pose;
        if (!segments.empty() && segments.back().direction == step.direction && segments.back().steer == step.steer) {
            segments.back().endPose = step.pose;
            segments.back().length += stepLength;
        } else {
            segments.push_back(Segment{step.direction, step.steer, step.pose, stepLength});
        }
    }
    return segments;
}

// Tries to solve from pose/direction first with 1px margin, then with 0.5px; returns the
// first Found result, or the 1px attempt's result if neither found a path (its status is
// what callers report).
SolveResult planWithFallback(const Level& level, const Pose& pose, int direction) {
    SolverOptions options;
    options.margin = 1.0;
    SolveResult result = solve(level, pose, direction, options);
    if (result.status == SolveStatus::Found) return result;

    options.margin = 0.5;
    SolveResult fallback = solve(level, pose, direction, options);
    if (fallback.status == SolveStatus::Found) return fallback;
    return result;
}

std::string statusName(SolveStatus status) {
    switch (status) {
        case SolveStatus::Found: return "Found";
        case SolveStatus::NotFound: return "NotFound";
        case SolveStatus::LimitReached: return "LimitReached";
        case SolveStatus::StartTooTight: return "StartTooTight";
    }
    return "Unknown";
}

// Drives one segment: steers at standstill to lock (or back to straight), then drives at up
// to kBotMaxSpeed, braking (without reversing) to stop close to the segment's end pose.
// Returns false if the per-segment or overall step budget ran out (a stall).
bool driveSegment(Session& session, const Segment& segment, const VehicleParams& params, long& totalSteps) {
    const double halfWheelbase = params.wheelbase / 2.0;
    const double targetSteerRad = segment.steer * params.maxSteerAngle;

    long stepsThisSegment = 0;
    const auto budgetOk = [&]() {
        return stepsThisSegment <= kMaxStepsPerSegment && totalSteps <= kMaxTotalSteps;
    };

    // Phase 1: steer at standstill. In Phase::Ready this never starts the clock (see
    // core/session.hpp); once driving, the car is already stopped between segments, so the
    // wheels turn without the car moving (stepVehicle only turns a moving car).
    while (std::fabs(session.vehicle().steer - targetSteerRad) > kSteerLockEps) {
        DriveInput input;
        if (segment.steer > 0) input.right = true;
        else if (segment.steer < 0) input.left = true;
        session.step(input, kDt);
        ++stepsThisSegment;
        ++totalSteps;
        if (session.phase() == Phase::Finished) return true;
        if (!budgetOk()) return false;
    }

    // Phase 2: drive toward the segment's end, bang-bang speed control capped at
    // kBotMaxSpeed, braking (opposite pedal) once close enough that the car's own braking
    // distance at the current speed reaches the target -- never long enough to reverse.
    // Progress is the arc length driven, not the distance to the target point: that distance
    // grows again after a tiny overshoot, which would make the bot accelerate away for good.
    double driven = 0.0;
    Vec2 lastRearPos = rearFromCentre(session.vehicle().pose, halfWheelbase).pos;
    while (true) {
        const double speed = session.vehicle().speed;
        const double speedMag = std::fabs(speed);
        const double distRemaining = segment.length - driven;
        const double brakingDist = (speedMag * speedMag) / (2.0 * params.brakeDeceleration);
        const bool inBrakingZone = distRemaining <= brakingDist + 0.01;

        if (inBrakingZone && speedMag < kStopSpeedEps) {
            break;  // stopped close to the target; small residual error is expected/accepted
        }

        DriveInput input;
        if (segment.steer > 0) input.right = true;
        else if (segment.steer < 0) input.left = true;

        if (inBrakingZone) {
            if (segment.direction > 0) input.reverse = true;
            else input.throttle = true;
        } else if (speedMag < kBotMaxSpeed - 0.5) {
            if (segment.direction > 0) input.throttle = true;
            else input.reverse = true;
        }

        session.step(input, kDt);
        const Vec2 rearPos = rearFromCentre(session.vehicle().pose, halfWheelbase).pos;
        driven += (rearPos - lastRearPos).length();
        lastRearPos = rearPos;
        ++stepsThisSegment;
        ++totalSteps;
        if (session.phase() == Phase::Finished) return true;
        if (!budgetOk()) return false;
    }
    return true;
}

}  // namespace

BotResult runBot(const Level& level) {
    BotResult result;
    const VehicleParams params;  // the player always drives the default Sedan

    SolveResult plan = planWithFallback(level, level.start, 0);
    if (plan.status != SolveStatus::Found) {
        result.reason = "initial plan not found (solver: " + statusName(plan.status) + ")";
        return result;
    }

    Session session(level);
    std::vector<Segment> segments = mergeToSegments(level.start, plan.path, params.wheelbase / 2.0);
    std::size_t idx = 0;
    int lastDirection = 0;
    int segmentsDriven = 0;
    long totalSteps = 0;

    while (session.phase() != Phase::Finished) {
        if (idx >= segments.size()) {
            SolveResult replanned = planWithFallback(level, session.vehicle().pose, lastDirection);
            if (replanned.status != SolveStatus::Found) {
                result.reason = "ran out of plan and replanning failed (solver: " + statusName(replanned.status) + ")";
                result.hits = session.hits();
                result.segments = segmentsDriven;
                result.timeSeconds = session.timeSeconds();
                return result;
            }
            segments = mergeToSegments(session.vehicle().pose, replanned.path, params.wheelbase / 2.0);
            idx = 0;
            if (segments.empty()) break;  // already at the goal
        }

        const Segment segment = segments[idx];
        const bool ok = driveSegment(session, segment, params, totalSteps);
        ++segmentsDriven;
        lastDirection = segment.direction;

        if (segmentsDriven > kMaxSegments) {
            result.reason = "exceeded " + std::to_string(kMaxSegments) + " segments";
            result.hits = session.hits();
            result.segments = segmentsDriven;
            result.timeSeconds = session.timeSeconds();
            return result;
        }
        if (!ok) {
            result.reason = "segment drive exceeded its step budget (stalled)";
            result.hits = session.hits();
            result.segments = segmentsDriven;
            result.timeSeconds = session.timeSeconds();
            return result;
        }
        if (session.phase() == Phase::Finished) break;

        ++idx;
        const double posDev = (session.vehicle().pose.pos - segment.endPose.pos).length();
        const double angDev =
            std::fabs(normalizeAngle(session.vehicle().pose.angle - segment.endPose.angle)) * 180.0 / kPi;
        if (posDev > kDeviationPosPx || angDev > kDeviationAngleDeg || idx >= segments.size()) {
            // Either drifted enough from the plan to be worth correcting, or simply out of
            // steps (checked again at the top of the loop); either way, replan at most once
            // per segment boundary rather than every single step.
            if (posDev > kDeviationPosPx || angDev > kDeviationAngleDeg) {
                SolveResult replanned = planWithFallback(level, session.vehicle().pose, segment.direction);
                if (replanned.status == SolveStatus::Found) {
                    segments = mergeToSegments(session.vehicle().pose, replanned.path, params.wheelbase / 2.0);
                    idx = 0;
                }
                // If replanning fails here, keep following the remainder of the old plan (if
                // any is left); the loop's own "ran out of plan" branch handles a genuine
                // dead end once that remainder is exhausted too.
            }
        }
    }

    result.hits = session.hits();
    result.segments = segmentsDriven;
    result.timeSeconds = session.timeSeconds();
    result.success = session.phase() == Phase::Finished && result.hits == 0 && segmentsDriven <= kMaxSegments;
    if (!result.success && result.reason.empty()) {
        if (session.phase() != Phase::Finished) {
            result.reason = "did not reach the exit";
        } else if (result.hits > 0) {
            result.reason = std::to_string(result.hits) + " collision(s)";
        }
    }
    return result;
}

}  // namespace gridlock
