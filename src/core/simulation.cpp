#include "core/simulation.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <map>

namespace gridlock {

namespace {

constexpr double kContactGapSeconds = 0.3;
constexpr double kContactMargin = 0.1;
// Pushed out slightly further than the measured depth, so rounding cannot leave a residual
// overlap that would trigger the wedged fallback.
constexpr double kSeparationSlop = 1e-6;

Obb carBox(const Pose& pose, const VehicleParams& params) {
    return Obb{pose.pos, Vec2{params.length / 2.0, params.width / 2.0}, pose.angle};
}

double clampAbs(double value, double maxAbs) {
    if (value > maxAbs) return maxAbs;
    if (value < -maxAbs) return -maxAbs;
    return value;
}

}  // namespace

Simulation::Simulation(VehicleParams params, std::vector<Obstacle> obstacles, Pose startPose)
    : params_(params), obstacles_(std::move(obstacles)), startPose_(startPose) {
    reset();
}

void Simulation::reset() {
    state_ = VehicleState{};
    state_.pose = startPose_;
    stepCount_ = 0;
    lastContactStep_.clear();
}

std::vector<CollisionEvent> Simulation::step(const DriveInput& input, double dt) {
    ++stepCount_;
    const Pose poseBeforeStep = state_.pose;

    // Whole step counts times dt cannot drift, unlike an accumulated float.
    const auto isOngoingContact = [&](int obstacleId) {
        const auto it = lastContactStep_.find(obstacleId);
        return it != lastContactStep_.end() &&
               static_cast<double>(stepCount_ - it->second) * dt < kContactGapSeconds;
    };

    stepVehicle(state_, input, params_, dt);

    // Captured once, right after integration and before any collision response touches
    // speed: the "before the response" speed every impactSpeed below is computed from.
    const double preResponseSpeed = state_.speed;
    const Vec2 heading{std::cos(state_.pose.angle), std::sin(state_.pose.angle)};

    // First-seen normal per touched obstacle id, across every resolution pass (not just the
    // deepest), used below both for event impact speeds and to know what was touched at all.
    std::map<int, Vec2> touchedNormal;
    bool speedResponseApplied = false;

    for (int pass = 0; pass < 4; ++pass) {
        const Obb box = carBox(state_.pose, params_);

        const Obstacle* deepest = nullptr;
        Overlap deepestOverlap;
        for (const Obstacle& obstacle : obstacles_) {
            const Overlap overlap = intersect(box, obstacle.box);
            if (!overlap.overlap) {
                continue;
            }
            touchedNormal.try_emplace(obstacle.id, overlap.normal);
            if (deepest == nullptr || overlap.depth > deepestOverlap.depth) {
                deepest = &obstacle;
                deepestOverlap = overlap;
            }
        }
        if (deepest == nullptr) {
            break;
        }

        // Resolve the deepest overlap this pass by pushing the car out along its normal.
        state_.pose.pos = state_.pose.pos + deepestOverlap.normal * (deepestOverlap.depth + kSeparationSlop);

        // Speed response: once per step, for the step's deepest overlap (found in pass 0,
        // which, since later passes only resolve overlaps the first pass left or revealed,
        // never finds a deeper one than pass 0 already did).
        if (!speedResponseApplied) {
            speedResponseApplied = true;
            const double headingDotNormal = heading.dot(deepestOverlap.normal);
            if (preResponseSpeed * headingDotNormal < 0.0) {
                const double f = std::fabs(headingDotNormal);
                if (isOngoingContact(deepest->id)) {
                    // Scraping: the shallower the angle to the obstacle, the faster the car may slide.
                    const double limit = preResponseSpeed > 0.0 ? params_.maxSpeedForward : params_.maxSpeedReverse;
                    state_.speed = clampAbs(preResponseSpeed, limit * (1.0 - f));
                } else {
                    const double bounce = clampAbs(f * 0.25 * preResponseSpeed, 15.0);
                    state_.speed = preResponseSpeed * (1.0 - f) - bounce;
                }
            }
        }
    }

    // Invariant: overlap-free after resolution (tolerance 0.001px). If 4 passes were not
    // enough (the car is wedged), fall back to the pose from before this step, speed 0.
    const Obb resolvedBox = carBox(state_.pose, params_);
    for (const Obstacle& obstacle : obstacles_) {
        if (intersect(resolvedBox, obstacle.box).depth > kSeparationSlop) {
            state_.pose = poseBeforeStep;
            state_.speed = 0.0;
            break;
        }
    }

    // Sliding exactly parallel to an obstacle produces no overlap, so an ongoing contact is kept
    // alive while the car stays within a small margin of it.
    Obb contactBox = resolvedBox;
    contactBox.half = contactBox.half + Vec2{kContactMargin, kContactMargin};
    for (const Obstacle& obstacle : obstacles_) {
        if (!touchedNormal.contains(obstacle.id) && isOngoingContact(obstacle.id) &&
            intersect(contactBox, obstacle.box).overlap) {
            lastContactStep_[obstacle.id] = stepCount_;
        }
    }

    // Hit counting: report an obstacle touched this step only if it had gone untouched for
    // at least 0.3s before now (continuous/held contact counts once). Elapsed time is whole
    // step counts times dt, not an accumulated float, so it cannot drift; this assumes dt is
    // the same on every call (see Simulation::step's declaration).
    std::vector<CollisionEvent> events;
    for (const auto& [id, normal] : touchedNormal) {
        if (!isOngoingContact(id)) {
            events.push_back(CollisionEvent{id, std::fabs(preResponseSpeed * heading.dot(normal))});
        }
        lastContactStep_[id] = stepCount_;
    }
    return events;
}

namespace {

bool parseStepCount(std::string_view text, int& value) {
    if (text.empty() || !std::isdigit(static_cast<unsigned char>(text.front()))) {
        return false;
    }
    int parsed = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), parsed);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size() || parsed <= 0) {
        return false;
    }
    value = parsed;
    return true;
}

}  // namespace

std::optional<std::vector<DriveScriptStep>> parseDriveScript(std::string_view text, std::string& error) {
    if (text.empty()) {
        error = "drive script must not be empty";
        return std::nullopt;
    }

    std::vector<DriveScriptStep> steps;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t comma = text.find(',', start);
        const std::string_view segment = text.substr(start, comma == std::string_view::npos ? std::string_view::npos : comma - start);

        const std::size_t colon = segment.find(':');
        if (colon == std::string_view::npos) {
            error = "segment '" + std::string(segment) + "' is missing ':'";
            return std::nullopt;
        }
        const std::string_view keys = segment.substr(0, colon);
        const std::string_view countText = segment.substr(colon + 1);

        DriveInput input;
        if (keys.empty()) {
            error = "segment '" + std::string(segment) + "' has no keys before ':'";
            return std::nullopt;
        }
        if (keys != "-") {
            for (const char key : keys) {
                switch (key) {
                    case 'w': input.throttle = true; break;
                    case 'a': input.left = true; break;
                    case 's': input.reverse = true; break;
                    case 'd': input.right = true; break;
                    default:
                        error = "segment '" + std::string(segment) + "' has an invalid key '" + key + "' (use w/a/s/d, or - for none)";
                        return std::nullopt;
                }
            }
        }

        int stepCount = 0;
        if (!parseStepCount(countText, stepCount)) {
            error = "segment '" + std::string(segment) + "' needs a positive integer step count after ':'";
            return std::nullopt;
        }

        steps.push_back(DriveScriptStep{input, stepCount});

        if (comma == std::string_view::npos) {
            break;
        }
        start = comma + 1;
    }

    return steps;
}

}  // namespace gridlock
