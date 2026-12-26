#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "core/level.hpp"
#include "core/math.hpp"
#include "core/progress.hpp"
#include "game/render/world.hpp"
#include "game/screens/screen.hpp"

namespace gridlock {

// The level-select screen: title, a paged 5x4 grid of levels (see core/level_grid.hpp) with
// each cell's best stars (see core/progress.hpp), the selected level's name, a page
// indicator with clickable prev/next arrows, a SETTINGS button, and a key hint line. Esc
// requests Quit; Enter/Space or a click on a cell requests StartLevel (see selectedIndex());
// Enter/Space/O/a click on SETTINGS requests ShowSettings.
class Menu : public Screen {
public:
    // progress is read once here; levels must outlive the Menu (it is App's own list). initialIndex is the preselected level (see App).
    Menu(const std::vector<Level>& levels, const Progress& progress, std::size_t initialIndex);

    void handleInput(const FrameInput& input) override;
    void step(const DriveInput& input, double dt) override;
    void draw(double alpha) const override;
    ScreenRequest consumeRequest() override;

    // The level to start, valid once consumeRequest() has returned StartLevel.
    std::size_t selectedIndex() const { return selected_; }

private:
    struct Entry {
        std::string name;
        int stars = 0;
        bool done = false;
    };

    void select(std::size_t index);

    // App's own list, which outlives every screen.
    const std::vector<Level>& levels_;
    // The selected level, shown dimmed behind the grid; rebuilt when the selection changes.
    mutable std::optional<render::WorldRenderer> backdrop_;
    mutable std::size_t backdropIndex_ = 0;
    double animTime_ = 0.0;
    std::vector<Entry> entries_;
    std::size_t selected_ = 0;
    std::size_t page_ = 0;
    // Cursor is on the SETTINGS button below the grid rather than on a grid cell; selected_
    // still holds the last grid cell (restored when Up leaves the button, see handleInput).
    bool settingsSelected_ = false;
    ScreenRequest pendingRequest_ = ScreenRequest::None;
    std::optional<Vec2> lastMouseCanvasPos_;
};

}  // namespace gridlock
