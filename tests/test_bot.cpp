#include <string>

#include <doctest/doctest.h>

#include "core/bot.hpp"
#include "core/level.hpp"

using gridlock::BotResult;
using gridlock::Level;
using gridlock::LevelLoadResult;
using gridlock::parseLevel;
using gridlock::runBot;

namespace {

// Same content as data/levels/001-first-exit.json (see also tests/test_level.cpp).
const std::string kLevel001Json = R"({
  "formatVersion": 1,
  "name": "First Exit",
  "size": [320, 166],
  "parTime": 20,
  "start": { "pos": [40, 83], "angle": 0 },
  "exit": { "pos": [300, 83], "size": [36, 28], "angle": 0 },
  "cars": [
    { "type": "sedan", "pos": [160, 40], "angle": 90 },
    { "type": "sedan", "pos": [160, 126], "angle": 90 }
  ],
  "walls": []
})";

Level loadLevel001() {
    const LevelLoadResult result = parseLevel(kLevel001Json, "001-first-exit.json");
    REQUIRE(result.level.has_value());
    return *result.level;
}

}  // namespace

TEST_CASE("runBot: level 001 is driven to completion with 0 collisions") {
    const Level level = loadLevel001();
    const BotResult result = runBot(level);
    CAPTURE(result.reason);
    CHECK(result.success);
    CHECK(result.hits == 0);
    CHECK(result.segments <= 100);
    CHECK(result.timeSeconds > 0.0);
}

// Several short segments with turns and a direction change: a tiny overshoot at a segment's end
// must not send the bot past its target for good.
TEST_CASE("runBot: backs out of a diagonal bay and turns into the aisle without a hit") {
    const LevelLoadResult loaded = parseLevel(R"({
  "formatVersion": 1,
  "name": "Back Out",
  "size": [320, 166],
  "parTime": 15,
  "start": { "pos": [150, 56], "angle": 315 },
  "exit": { "pos": [300, 95], "size": [32, 32] },
  "cars": [
    { "type": "sedan", "pos": [54, 56], "angle": 315 },
    { "type": "sedan", "pos": [86, 56], "angle": 315 },
    { "type": "sedan", "pos": [118, 56], "angle": 315 },
    { "type": "sedan", "pos": [182, 56], "angle": 315 },
    { "type": "sedan", "pos": [214, 56], "angle": 315 },
    { "type": "sedan", "pos": [246, 56], "angle": 315 },
    { "type": "sedan", "pos": [40, 136], "angle": 270 },
    { "type": "compact", "pos": [64, 136], "angle": 270 },
    { "type": "sedan", "pos": [88, 136], "angle": 270 },
    { "type": "van", "pos": [112, 136], "angle": 270 },
    { "type": "sedan", "pos": [136, 136], "angle": 270 },
    { "type": "compact", "pos": [160, 136], "angle": 270 },
    { "type": "sedan", "pos": [184, 136], "angle": 270 },
    { "type": "sedan", "pos": [208, 136], "angle": 270 },
    { "type": "compact", "pos": [232, 136], "angle": 270 },
    { "type": "sedan", "pos": [256, 136], "angle": 270 }
  ],
  "walls": [
    { "pos": [155, 31], "size": [250, 6] }
  ]
}
)", "003-back-out.json");
    REQUIRE(loaded.level.has_value());
    const BotResult result = runBot(*loaded.level);
    CAPTURE(result.reason);
    CHECK(result.success);
    CHECK(result.hits == 0);
    CHECK(result.segments > 2);
}

TEST_CASE("runBot: two runs of the same level give the same result") {
    const Level level = loadLevel001();
    const BotResult a = runBot(level);
    const BotResult b = runBot(level);
    CHECK(a.success == b.success);
    CHECK(a.hits == b.hits);
    CHECK(a.segments == b.segments);
    CHECK(a.timeSeconds == b.timeSeconds);
}
