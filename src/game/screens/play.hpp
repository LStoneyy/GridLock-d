#pragma once

#include <optional>
#include <vector>

#include "core/collision.hpp"
#include "core/level.hpp"
#include "core/session.hpp"
#include "core/simulation.hpp"
#include "game/render/effects.hpp"
#include "game/render/sprites.hpp"
#include "game/render/world.hpp"
#include "game/screens/screen.hpp"

namespace gridlock {

// Drives one Session end to end (Ready through Finished). R (key or a click on the HUD's
// [R] RESET) restarts immediately: no interpolation from the pose before it, no
// confirmation, effects cleared (see specs/04-spielablauf-scoring-hud.md). Reaching Finished
// requests ShowResult exactly once (see ScreenRequest), so App can hand off to a Result
// screen built from session().
class Play : public Screen {
public:
    // levelNumber/totalLevels are both 1-based, shown in the HUD (see render/hud.hpp).
    Play(const Level& level, int levelNumber, int totalLevels);

    void handleInput(const FrameInput& input) override;
    void step(const DriveInput& input, double dt) override;
    void draw(double alpha) const override;
    ScreenRequest consumeRequest() override;

    const Session& session() const { return session_; }
    int levelNumber() const { return levelNumber_; }
    int totalLevels() const { return totalLevels_; }

private:
    void resetToStart();

    Level level_;
    int levelNumber_;
    int totalLevels_;
    Session session_;

    Pose prevPose_;
    Pose currPose_;
    double prevSteer_ = 0.0;
    double currSteer_ = 0.0;
    bool braking_ = false;
    bool reversing_ = false;

    // Seconds since the most recent hit (see render/hud.hpp's kHitFlashDuration);
    // std::nullopt once it has fully decayed.
    std::optional<double> hitFlashSeconds_;

    std::optional<Vec2> lastMouseCanvasPos_;
    ScreenRequest pendingRequest_ = ScreenRequest::None;

    // Built once from level_ (see core/level.hpp's levelObstacles) so a hit's obstacle box
    // can be looked up to derive a spark contact point without rebuilding it every step.
    std::vector<Obstacle> obstacles_;
    // draw() is const (see Screen); the renderer's per-frame texture upload is a cache, not
    // observable state, so it is mutable.
    mutable render::WorldRenderer world_;
    render::SparkSystem sparks_;
    // Seconds advanced every step() regardless of phase, driving the exit arrow's animation
    // (see render::WorldRenderer::draw); deliberately not reset by resetToStart.
    double animTime_ = 0.0;
};

}  // namespace gridlock
