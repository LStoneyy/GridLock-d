#include "game/screens/play.hpp"

#include <algorithm>
#include <cstdio>

#include "core/viewport.hpp"
#include "game/render/hud.hpp"

namespace gridlock {

namespace {

// Nearest point on box's own (rotated) rectangle to point, clamped per-axis in its local
// frame; used to turn a CollisionEvent (which only carries an obstacle id and impact speed,
// see core/simulation.hpp) into a sensible spark spawn point.
Vec2 nearestPointOnObb(const Obb& box, Vec2 point) {
    const Vec2 axisX = Vec2{1.0, 0.0}.rotated(box.angle);
    const Vec2 axisY = Vec2{0.0, 1.0}.rotated(box.angle);
    const Vec2 rel = point - box.center;
    const double lx = std::clamp(rel.dot(axisX), -box.half.x, box.half.x);
    const double ly = std::clamp(rel.dot(axisY), -box.half.y, box.half.y);
    return box.center + axisX * lx + axisY * ly;
}

// "Braking": input requests the opposite direction to the car's current motion.
bool isBraking(double speed, const DriveInput& input) {
    if (speed > 0.0 && input.reverse && !input.throttle) return true;
    if (speed < 0.0 && input.throttle && !input.reverse) return true;
    return false;
}

// "Reversing": rolling backwards, or standing still with reverse held.
bool isReversing(double speed, const DriveInput& input) {
    return speed < 0.0 || (speed == 0.0 && input.reverse && !input.throttle);
}

}  // namespace

Play::Play(const Level& level, int levelNumber, int totalLevels)
    : level_(level),
      levelNumber_(levelNumber),
      totalLevels_(totalLevels),
      session_(level),
      obstacles_(levelObstacles(level_)),
      world_(level_) {
    prevPose_ = session_.vehicle().pose;
    currPose_ = prevPose_;
}

void Play::resetToStart() {
    session_.reset();
    prevPose_ = session_.vehicle().pose;
    currPose_ = prevPose_;
    prevSteer_ = 0.0;
    currSteer_ = 0.0;
    braking_ = false;
    reversing_ = false;
    hitFlashSeconds_.reset();
    sparks_.clear();
}

void Play::handleInput(const FrameInput& input) {
    lastMouseCanvasPos_ = input.mouseCanvasPos;

    if (input.quitRequested) {
        pendingRequest_ = ScreenRequest::ShowMenu;
        return;
    }

    const bool resetClicked = input.mouseLeftClicked && input.mouseCanvasPos.has_value() &&
                               render::hud::isOverResetButton(*input.mouseCanvasPos);
    if (input.resetRequested || resetClicked) {
        resetToStart();
    }
}

void Play::step(const DriveInput& input, double dt) {
    prevPose_ = currPose_;
    prevSteer_ = currSteer_;
    const std::vector<CollisionEvent> events = session_.step(input, dt);
    currPose_ = session_.vehicle().pose;
    currSteer_ = session_.vehicle().steer;
    braking_ = isBraking(session_.vehicle().speed, input);
    reversing_ = isReversing(session_.vehicle().speed, input);
    animTime_ += dt;

    if (hitFlashSeconds_.has_value()) {
        *hitFlashSeconds_ += dt;
        if (*hitFlashSeconds_ >= render::hud::kHitFlashDuration) {
            hitFlashSeconds_.reset();
        }
    }
    if (!events.empty()) {
        hitFlashSeconds_ = 0.0;
    }
    for (const CollisionEvent& event : events) {
        // Several obstacles can share one id (the four boundary walls, see
        // core/collision.hpp); pick whichever is actually closest to the car right now.
        const Obb carBox{currPose_.pos, Vec2{dimensionsOf(VehicleType::Sedan).length / 2.0,
                                              dimensionsOf(VehicleType::Sedan).width / 2.0},
                          currPose_.angle};
        std::optional<Vec2> contact;
        double bestDist = 0.0;
        for (const Obstacle& obstacle : obstacles_) {
            if (obstacle.id != event.obstacleId) continue;
            const Vec2 point = nearestPointOnObb(obstacle.box, carBox.center);
            const double dist = (point - carBox.center).length();
            if (!contact.has_value() || dist < bestDist) {
                contact = point;
                bestDist = dist;
            }
        }
        sparks_.spawn(contact.value_or(carBox.center), event.obstacleId);
    }
    sparks_.update(dt);

    if (session_.phase() == Phase::Finished && pendingRequest_ == ScreenRequest::None) {
        pendingRequest_ = ScreenRequest::ShowResult;
    }
}

void Play::draw(double alpha) const {
    const Vec2 pos{
        prevPose_.pos.x + (currPose_.pos.x - prevPose_.pos.x) * alpha,
        prevPose_.pos.y + (currPose_.pos.y - prevPose_.pos.y) * alpha,
    };
    const double angle = lerpAngle(prevPose_.angle, currPose_.angle, alpha);
    const double steer = prevSteer_ + (currSteer_ - prevSteer_) * alpha;

    render::CarVisual visual;
    visual.pose = Pose{pos, angle};
    visual.steer = steer;
    visual.braking = braking_;
    visual.reversing = reversing_;
    visual.waiting = session_.phase() == Phase::Ready;
    world_.draw(animTime_, visual, sparks_);

    render::hud::HudState hud;
    hud.levelNumber = levelNumber_;
    hud.score = session_.score();
    hud.hits = session_.hits();
    hud.timeSeconds = session_.timeSeconds();
    hud.parTime = level_.parTime;
    hud.hitFlashSeconds = hitFlashSeconds_;
    hud.mouseCanvasPos = lastMouseCanvasPos_;
    render::hud::draw(hud);

    if (hitFlashSeconds_.has_value()) {
        const Vec2 centre = pos * kPixelsPerUnit + render::fieldOffset(level_);
        // Clear of the car at any angle; below it when there is no room under the HUD.
        const bool roomAbove = centre.y - 56.0 >= render::hud::kHeight;
        const Vec2 textPos{centre.x, roomAbove ? centre.y - 48.0 : centre.y + 36.0};
        char text[16];
        std::snprintf(text, sizeof text, "-%d", level_.scoring.hitPenalty);
        render::hud::drawFloatingPenalty(textPos, text, *hitFlashSeconds_);
    }
}

ScreenRequest Play::consumeRequest() {
    const ScreenRequest request = pendingRequest_;
    pendingRequest_ = ScreenRequest::None;
    return request;
}

}  // namespace gridlock
