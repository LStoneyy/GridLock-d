#include "game/screens/play.hpp"

#include <cstdio>

#include "game/render/hud.hpp"
#include "game/render/world.hpp"

namespace gridlock {

Play::Play(const Level& level, int levelNumber, int totalLevels)
    : level_(level), levelNumber_(levelNumber), totalLevels_(totalLevels), session_(level) {
    prevPose_ = session_.vehicle().pose;
    currPose_ = prevPose_;
}

void Play::resetToStart() {
    session_.reset();
    prevPose_ = session_.vehicle().pose;
    currPose_ = prevPose_;
    hitFlashSeconds_.reset();
}

void Play::handleInput(const FrameInput& input) {
    lastMouseCanvasPos_ = input.mouseCanvasPos;

    if (input.quitRequested) {
        pendingRequest_ = ScreenRequest::Quit;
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
    const std::vector<CollisionEvent> events = session_.step(input, dt);
    currPose_ = session_.vehicle().pose;

    if (hitFlashSeconds_.has_value()) {
        *hitFlashSeconds_ += dt;
        if (*hitFlashSeconds_ >= render::hud::kHitFlashDuration) {
            hitFlashSeconds_.reset();
        }
    }
    if (!events.empty()) {
        hitFlashSeconds_ = 0.0;
    }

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
    const VehicleDimensions dims = dimensionsOf(VehicleType::Sedan);  // the player always drives a Sedan
    const Obb carBox{pos, Vec2{dims.length / 2.0, dims.width / 2.0}, angle};

    render::drawWorld(level_, carBox);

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
        const Vec2 offset = render::fieldOffset(level_);
        // Clear of the car at any angle; below it when there is no room under the HUD.
        const double centerY = pos.y + offset.y;
        const bool roomAbove = centerY - 28.0 >= render::hud::kHeight;
        const Vec2 textPos{pos.x + offset.x, roomAbove ? centerY - 24.0 : centerY + 18.0};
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
