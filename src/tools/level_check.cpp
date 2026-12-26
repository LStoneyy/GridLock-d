// gridlock-check: validates levels, runs the solver (see core/solver.hpp) and, unless
// --no-bot is given, drives the found path through a real Session via the bot (see
// core/bot.hpp). See specs/05-level-pruefer.md.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/bot.hpp"
#include "core/level.hpp"
#include "core/level_repo.hpp"
#include "core/solver.hpp"

namespace {

using gridlock::BotResult;
using gridlock::Level;
using gridlock::LevelLoadResult;
using gridlock::LevelRepo;
using gridlock::loadLevels;
using gridlock::parseLevel;
using gridlock::runBot;
using gridlock::solve;
using gridlock::SolverOptions;
using gridlock::SolveResult;
using gridlock::SolveStatus;

// One line of the report: either a level that was actually checked (isLevel), or a load
// error for a file/directory that never became a Level at all.
struct LevelCheckResult {
    std::string id;
    bool isLevel = false;
    bool ok = false;

    double length = 0.0;
    int directionChanges = 0;
    double estimatedTime = 0.0;
    long expanded = 0;
    double solverMs = 0.0;
    double parTime = 0.0;
    double recommendedPar = 0.0;

    bool botRun = false;
    bool botSuccess = false;
    double botTime = 0.0;

    std::vector<std::string> warnings;
    std::vector<std::string> errors;
};

std::string statusName(SolveStatus status) {
    switch (status) {
        case SolveStatus::Found: return "Found";
        case SolveStatus::NotFound: return "no path found";
        case SolveStatus::LimitReached: return "node limit reached";
        case SolveStatus::StartTooTight: return "start position has less than the required margin";
    }
    return "unknown";
}

// Rounds up to the next multiple of 5, at least 15 (see specs/06-level-inhalte.md's parTime
// recommendation; the checker only reports it as the "par" column, never warns about it).
double recommendedParTime(double estimatedTime) {
    const double rounded = std::ceil((estimatedTime * 2.5) / 5.0) * 5.0;
    return std::max(15.0, rounded);
}

LevelCheckResult checkLevel(const Level& level, bool runBotCheck) {
    LevelCheckResult r;
    r.id = level.id;
    r.isLevel = true;
    r.parTime = level.parTime;

    SolverOptions options;
    const auto t0 = std::chrono::steady_clock::now();
    SolveResult solveResult = solve(level, level.start, 0, options);
    const auto t1 = std::chrono::steady_clock::now();
    r.solverMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
    r.expanded = solveResult.expanded;

    if (solveResult.status != SolveStatus::Found) {
        r.ok = false;
        r.errors.push_back("solver: " + statusName(solveResult.status));
        return r;
    }

    r.length = solveResult.length;
    r.directionChanges = solveResult.directionChanges;
    r.estimatedTime = r.length / 35.0 + 0.8 * r.directionChanges;
    r.recommendedPar = recommendedParTime(r.estimatedTime);
    if (r.parTime < 1.5 * r.estimatedTime) {
        r.warnings.push_back("parTime is below 1.5x the estimated time");
    }

    bool ok = true;
    if (runBotCheck) {
        r.botRun = true;
        const BotResult bot = runBot(level);
        r.botSuccess = bot.success;
        r.botTime = bot.timeSeconds;
        if (!bot.success) {
            ok = false;
            r.errors.push_back("bot: " + (bot.reason.empty() ? std::string("failed") : bot.reason));
        }
    }
    r.ok = ok;
    return r;
}

LevelCheckResult errorResult(const std::string& id, const std::string& message) {
    LevelCheckResult r;
    r.id = id;
    r.isLevel = false;
    r.ok = false;
    r.errors.push_back(message);
    return r;
}

std::vector<LevelCheckResult> collectResults(const std::vector<std::string>& paths, bool runBotCheck) {
    std::vector<LevelCheckResult> results;
    for (const std::string& pathStr : paths) {
        std::error_code ec;
        const std::filesystem::path p(pathStr);

        if (std::filesystem::is_directory(p, ec)) {
            const LevelRepo repo = loadLevels(p);
            for (const Level& level : repo.levels) {
                results.push_back(checkLevel(level, runBotCheck));
            }
            for (const std::string& err : repo.errors) {
                results.push_back(errorResult(err, err));
            }
            if (repo.levels.empty() && repo.errors.empty()) {
                results.push_back(errorResult(pathStr, pathStr + ": directory contains no levels"));
            }
            continue;
        }

        if (std::filesystem::is_regular_file(p, ec)) {
            std::ifstream in(p, std::ios::binary);
            if (!in) {
                results.push_back(errorResult(pathStr, pathStr + ": cannot be opened"));
                continue;
            }
            std::ostringstream contents;
            contents << in.rdbuf();
            const LevelLoadResult loaded = parseLevel(contents.str(), p.filename().string());
            if (!loaded.level.has_value()) {
                LevelCheckResult r = errorResult(pathStr, loaded.errors.empty() ? (pathStr + ": invalid level") : loaded.errors.front());
                for (std::size_t i = 1; i < loaded.errors.size(); ++i) r.errors.push_back(loaded.errors[i]);
                results.push_back(std::move(r));
            } else {
                results.push_back(checkLevel(*loaded.level, runBotCheck));
            }
            continue;
        }

        results.push_back(errorResult(pathStr, pathStr + ": not found"));
    }
    return results;
}

void printUsage(std::FILE* out) {
    std::fprintf(out,
        "Usage: gridlock-check [--json] [--no-bot] <file or directory>...\n"
        "\n"
        "Checks that each given level file (or every *.json file directly inside each given\n"
        "directory) is valid, has a solver path with reserve, and can be driven by a bot with\n"
        "0 collisions.\n"
        "\n"
        "Options:\n"
        "  --json      print one JSON document instead of the text report\n"
        "  --no-bot    skip the bot drive-through check (solver check only)\n"
        "  --help      print this message and exit\n");
}

void printText(const std::vector<LevelCheckResult>& results) {
    for (const LevelCheckResult& r : results) {
        if (!r.isLevel) {
            std::printf("FAIL %s\n", r.id.c_str());
            for (const std::string& e : r.errors) std::printf("       error: %s\n", e.c_str());
            continue;
        }

        char botField[32];
        if (r.botRun) {
            std::snprintf(botField, sizeof(botField), "%6.1fs", r.botTime);
        } else {
            std::snprintf(botField, sizeof(botField), "   -  ");
        }

        std::printf(
            "%-4s %-24s len=%7.1f  dir=%2d  est=%6.1fs  bot=%s  exp=%8ld  solver=%7.1fms  par=%.0f/%.0f\n",
            r.ok ? "OK" : "FAIL", r.id.c_str(), r.length, r.directionChanges, r.estimatedTime, botField, r.expanded,
            r.solverMs, r.parTime, r.recommendedPar);
        for (const std::string& w : r.warnings) std::printf("       warning: %s\n", w.c_str());
        for (const std::string& e : r.errors) std::printf("       error: %s\n", e.c_str());
    }
}

void printJson(const std::vector<LevelCheckResult>& results, bool allOk) {
    nlohmann::json levels = nlohmann::json::array();
    for (const LevelCheckResult& r : results) {
        nlohmann::json j;
        j["id"] = r.id;
        j["isLevel"] = r.isLevel;
        j["ok"] = r.ok;
        if (r.isLevel) {
            j["length"] = r.length;
            j["directionChanges"] = r.directionChanges;
            j["estimatedTime"] = r.estimatedTime;
            j["expanded"] = r.expanded;
            j["solverMs"] = r.solverMs;
            j["parTime"] = r.parTime;
            j["recommendedPar"] = r.recommendedPar;
            if (r.botRun) {
                j["botTime"] = r.botTime;
                j["botSuccess"] = r.botSuccess;
            }
        }
        j["warnings"] = r.warnings;
        j["errors"] = r.errors;
        levels.push_back(std::move(j));
    }
    nlohmann::json doc;
    doc["ok"] = allOk;
    doc["levels"] = std::move(levels);
    std::printf("%s\n", doc.dump(2, ' ', false, nlohmann::json::error_handler_t::replace).c_str());
}

}  // namespace

int main(int argc, char** argv) {
    bool jsonOutput = false;
    bool noBot = false;
    std::vector<std::string> paths;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help") {
            printUsage(stdout);
            return 0;
        }
        if (arg == "--json") {
            jsonOutput = true;
        } else if (arg == "--no-bot") {
            noBot = true;
        } else if (arg.rfind("--", 0) == 0) {
            std::fprintf(stderr, "error: unknown option '%s'\n", arg.c_str());
            printUsage(stderr);
            return 2;
        } else {
            paths.push_back(arg);
        }
    }

    if (paths.empty()) {
        std::fprintf(stderr, "error: expected at least one file or directory\n");
        printUsage(stderr);
        return 2;
    }

    const std::vector<LevelCheckResult> results = collectResults(paths, !noBot);
    bool allOk = true;
    for (const LevelCheckResult& r : results) {
        if (!r.ok) allOk = false;
    }

    if (jsonOutput) {
        printJson(results, allOk);
    } else {
        printText(results);
    }

    return allOk ? 0 : 1;
}
