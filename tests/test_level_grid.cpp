#include <doctest/doctest.h>

#include "core/level_grid.hpp"

using namespace gridlock;

TEST_CASE("gridPageCount for 0, 1, 20, 21, 300 levels") {
    CHECK(gridPageCount(0) == 1);
    CHECK(gridPageCount(1) == 1);
    CHECK(gridPageCount(20) == 1);
    CHECK(gridPageCount(21) == 2);
    CHECK(gridPageCount(300) == 15);
}

TEST_CASE("gridPageOf") {
    CHECK(gridPageOf(0, 300) == 0);
    CHECK(gridPageOf(19, 300) == 0);
    CHECK(gridPageOf(20, 300) == 1);
    CHECK(gridPageOf(299, 300) == 14);
}

TEST_CASE("gridIndexAt returns the right index or nullopt past the end") {
    CHECK(gridIndexAt(0, 0, 0, 21) == 0);
    CHECK(gridIndexAt(0, 3, 4, 21) == 19);
    CHECK(gridIndexAt(1, 0, 0, 21) == 20);
    CHECK_FALSE(gridIndexAt(1, 0, 1, 21).has_value());
    CHECK_FALSE(gridIndexAt(0, 0, 0, 0).has_value());
}

TEST_CASE("gridMoveLeft/Right within a row") {
    CHECK(gridMoveRight(0, 21) == 1);
    CHECK(gridMoveLeft(1, 21) == 0);
}

TEST_CASE("gridMoveRight wraps to the next page, same row, clamped if that cell is empty") {
    // 21 levels: page 0 full (0..19), page 1 has only index 20 (row 0, col 0).
    CHECK(gridMoveRight(4, 21) == 20);   // row 0 col 4 -> next page row 0 col 0
    CHECK(gridMoveRight(9, 21) == 20);   // row 1 col 4 -> next page row 1 col 0 is empty, clamp to last level
    CHECK(gridMoveRight(20, 21) == 20);  // last level, last page: no-op
}

TEST_CASE("gridMoveLeft wraps to the previous page, same row, mirrors moveRight") {
    CHECK(gridMoveLeft(20, 21) == 4);   // page 1 row 0 col 0 -> page 0 row 0 col 4
    CHECK(gridMoveLeft(0, 21) == 0);    // first level: no-op
    CHECK(gridMoveLeft(5, 21) == 5);    // row 1 col 0, page 0: no previous page, clamp
}

TEST_CASE("gridMoveUp/Down stay on the page, clamp at the first/last row") {
    CHECK(gridMoveDown(0, 21) == 5);
    CHECK(gridMoveUp(5, 21) == 0);
    CHECK(gridMoveUp(0, 21) == 0);                 // clamp: top row already
    CHECK(gridMoveDown(15, 21) == 15);              // bottom row already, no page-crossing
    CHECK(gridMoveDown(20, 21) == 20);              // only cell on page 1, clamp
}

TEST_CASE("gridPreviousPage/NextPage move a page, same row/col, clamped") {
    CHECK(gridNextPage(0, 300) == 20);
    CHECK(gridPreviousPage(20, 300) == 0);
    CHECK(gridNextPage(299, 300) == 299);  // already last page
    CHECK(gridPreviousPage(0, 300) == 0);  // already first page

    // 21 levels: page 1 only has index 20 (row0 col0); moving to page1 from a non-(0,0)
    // cell on page 0 lands past the end and clamps to the last level.
    CHECK(gridNextPage(19, 21) == 20);
}
