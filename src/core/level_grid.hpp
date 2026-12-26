#pragma once

#include <cstddef>
#include <optional>

namespace gridlock {

// The menu's level grid: fixed 5 columns x 4 rows per page (see src/game/screens/menu.*).
// Raylib-free so the paging/movement logic is unit-testable headlessly.
inline constexpr int kGridCols = 5;
inline constexpr int kGridRows = 4;
inline constexpr int kGridPageSize = kGridCols * kGridRows;  // 20

// Number of pages for n levels; always at least 1 (so a page indicator has something to show
// even for n == 0).
std::size_t gridPageCount(std::size_t n);

// 0-based page containing level index.
std::size_t gridPageOf(std::size_t index, std::size_t n);

// The level index at (page, row, col), or std::nullopt if that cell is past the end (only
// the last page can have empty trailing cells).
std::optional<std::size_t> gridIndexAt(std::size_t page, int row, int col, std::size_t n);

// Arrow-key moves from index among n levels, clamped at the grid's own ends. Left/right wrap
// to the same row on the previous/next page (clamped to the last level if that row's cell is
// empty there); up/down never leave the current page.
std::size_t gridMoveLeft(std::size_t index, std::size_t n);
std::size_t gridMoveRight(std::size_t index, std::size_t n);
std::size_t gridMoveUp(std::size_t index, std::size_t n);
std::size_t gridMoveDown(std::size_t index, std::size_t n);

// PageUp/PageDown: same row/column cell on the previous/next page, clamped to the last level
// if that cell is empty there; a no-op at the first/last page.
std::size_t gridPreviousPage(std::size_t index, std::size_t n);
std::size_t gridNextPage(std::size_t index, std::size_t n);

}  // namespace gridlock
