#pragma once

#include <optional>

#include "core/level.hpp"
#include "core/math.hpp"
#include "game/screens/screen.hpp"

namespace gridlock {

// Everything Result needs to draw a finished level's outcome and decide what Enter/R mean;
// handed over by App once Play requests ShowResult (see ScreenRequest).
struct ResultSummary {
    Level level;
    Obb carBox;  // frozen player car box, level-local coordinates, at the moment of Finished
    int levelNumber = 1;  // 1-based position in the loaded level list
    int totalLevels = 1;
    int score = 0;
    int stars = 0;
    int hits = 0;
    double timeSeconds = 0.0;
    double parTime = 0.0;
    // Sum of the best score reached so far on every level this run (see App); only shown
    // when isLastLevel below is true.
    long long totalScore = 0;
    bool isLastLevel = false;
};

// A panel shown over the finished level: level name, stars, score/hits/time, and either
// "ENTER NEXT" / "R RETRY", or, after the last level, a closing summary where Enter restarts
// the whole run from level 1 (see ScreenRequest::RestartRun). R always retries the level
// just finished, on either variant; clicking the HUD's [R] RESET does the same.
class Result : public Screen {
public:
    explicit Result(ResultSummary summary);

    void handleInput(const FrameInput& input) override;
    void step(const DriveInput& input, double dt) override;
    void draw(double alpha) const override;
    ScreenRequest consumeRequest() override;

private:
    ResultSummary summary_;
    std::optional<Vec2> lastMouseCanvasPos_;
    ScreenRequest pendingRequest_ = ScreenRequest::None;
};

}  // namespace gridlock
