#pragma once

#include "core/vehicle.hpp"
#include "game/input.hpp"

namespace gridlock {

// What the active Screen asks the App to do after one frame (see App::run); None means
// "stay on this screen". What Esc/Enter/R mean is
// entirely up to each screen's own handleInput.
enum class ScreenRequest {
    None,
    Quit,
    ShowResult,
    NextLevel,
    RetryLevel,
    // Esc from Play or Result, or Enter on the Result screen of the last level: back to the
    // level-select Menu.
    ShowMenu,
    // Enter/Space/a click on a cell in the Menu: start the selected level (see Menu's own
    // selectedIndex()).
    StartLevel,
    // The Menu's own SETTINGS button/O key: switch to the SettingsScreen. Back/Esc from
    // there requests ShowMenu again (see App, which remembers the Menu's selection across
    // the round trip).
    ShowSettings,
};

// One full-screen mode of the game: Menu, Play or Result. Draws into the shared Canvas (see game/canvas.hpp, game/app.hpp), which wraps
// each draw() call in its own begin()/end().
class Screen {
public:
    virtual ~Screen() = default;

    // This frame's edge-triggered actions (see FrameInput); called once per rendered frame,
    // before any step() calls for that frame.
    virtual void handleInput(const FrameInput& input) = 0;

    // Advances by one fixed simulation step of dt seconds; a no-op on screens with nothing
    // to simulate (e.g. Result).
    virtual void step(const DriveInput& input, double dt) = 0;

    // Draws this screen's frame. alpha is this frame's interpolation factor into the next
    // fixed step (see App::run), 1.0 meaning "render exactly at the current state".
    virtual void draw(double alpha) const = 0;

    // What the App should do after this frame; resets to None once read (see App::run).
    virtual ScreenRequest consumeRequest() = 0;
};

}  // namespace gridlock
