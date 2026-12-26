#include "core/level_grid.hpp"

namespace gridlock {

namespace {
int rowOf(std::size_t index) { return static_cast<int>((index / kGridCols) % kGridRows); }
int colOf(std::size_t index) { return static_cast<int>(index % kGridCols); }
std::size_t pageOfIndex(std::size_t index) { return index / kGridPageSize; }
}  // namespace

std::size_t gridPageCount(std::size_t n) {
    if (n == 0) return 1;
    return (n + kGridPageSize - 1) / kGridPageSize;
}

std::size_t gridPageOf(std::size_t index, std::size_t) { return pageOfIndex(index); }

std::optional<std::size_t> gridIndexAt(std::size_t page, int row, int col, std::size_t n) {
    const std::size_t index = page * kGridPageSize + static_cast<std::size_t>(row) * kGridCols +
                               static_cast<std::size_t>(col);
    if (index >= n) return std::nullopt;
    return index;
}

std::size_t gridMoveLeft(std::size_t index, std::size_t n) {
    if (n == 0) return index;
    const int col = colOf(index);
    if (col > 0) return index - 1;
    const std::size_t page = pageOfIndex(index);
    if (page == 0) return index;  // clamp: already the first column of the first page
    const std::size_t target = (page - 1) * kGridPageSize + static_cast<std::size_t>(rowOf(index)) * kGridCols +
                                (kGridCols - 1);
    return target < n ? target : index;
}

std::size_t gridMoveRight(std::size_t index, std::size_t n) {
    if (n == 0) return index;
    const int col = colOf(index);
    if (col < kGridCols - 1 && index + 1 < n) return index + 1;
    const std::size_t page = pageOfIndex(index);
    const std::size_t target = (page + 1) * kGridPageSize + static_cast<std::size_t>(rowOf(index)) * kGridCols;
    return target < n ? target : n - 1;
}

std::size_t gridMoveUp(std::size_t index, std::size_t n) {
    if (n == 0) return index;
    if (rowOf(index) == 0) return index;  // up/down never leave the current page
    return index - kGridCols;
}

std::size_t gridMoveDown(std::size_t index, std::size_t n) {
    if (n == 0) return index;
    if (rowOf(index) == kGridRows - 1) return index;  // up/down never leave the current page
    const std::size_t target = index + kGridCols;
    return target < n ? target : index;
}

std::size_t gridPreviousPage(std::size_t index, std::size_t n) {
    if (n == 0) return index;
    const std::size_t page = pageOfIndex(index);
    if (page == 0) return index;
    const std::size_t target = (page - 1) * kGridPageSize + static_cast<std::size_t>(rowOf(index)) * kGridCols +
                                static_cast<std::size_t>(colOf(index));
    return target < n ? target : n - 1;
}

std::size_t gridNextPage(std::size_t index, std::size_t n) {
    if (n == 0) return index;
    const std::size_t page = pageOfIndex(index);
    if (page + 1 >= gridPageCount(n)) return index;
    const std::size_t target = (page + 1) * kGridPageSize + static_cast<std::size_t>(rowOf(index)) * kGridCols +
                                static_cast<std::size_t>(colOf(index));
    return target < n ? target : n - 1;
}

}  // namespace gridlock
