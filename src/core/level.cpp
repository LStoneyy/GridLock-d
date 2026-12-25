#include "core/level.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <limits>
#include <regex>

#include <nlohmann/json.hpp>

namespace gridlock {

namespace {

using Json = nlohmann::json;

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = kPi / 180.0;
constexpr double kFieldMaxWidth = 320.0;
constexpr double kFieldMaxHeight = 166.0;
// Generic sanity bound for any one number parsed from a level file, well below where
// subsequent geometry math (sums, squares) could overflow a double.
constexpr double kMaxMagnitude = 1.0e7;

std::string joinPath(const std::string& base, const char* key) {
    return base.empty() ? std::string(key) : base + "." + key;
}

// Checks obj for keys not in allowed; obj must already be known to be an object.
void checkUnknownFields(const Json& obj, const std::vector<std::string>& allowed, const std::string& path,
                         std::vector<std::string>& errors) {
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        if (std::find(allowed.begin(), allowed.end(), it.key()) == allowed.end()) {
            errors.push_back(joinPath(path, it.key().c_str()) + ": unknown field");
        }
    }
}

// Required number field (any finite, in-range JSON number). Returns true and sets out on
// success; otherwise pushes one error and returns false.
bool getRequiredNumber(const Json& obj, const char* key, const std::string& path, std::vector<std::string>& errors,
                        double& out) {
    const std::string fieldPath = joinPath(path, key);
    if (!obj.contains(key)) {
        errors.push_back(fieldPath + ": missing");
        return false;
    }
    const Json& value = obj.at(key);
    if (!value.is_number()) {
        errors.push_back(fieldPath + ": must be a number");
        return false;
    }
    const double d = value.get<double>();
    if (!std::isfinite(d)) {
        errors.push_back(fieldPath + ": must be finite");
        return false;
    }
    if (std::fabs(d) > kMaxMagnitude) {
        errors.push_back(fieldPath + ": magnitude too large");
        return false;
    }
    out = d;
    return true;
}

// Optional number field with a default. Returns true (out set to def or the parsed value)
// unless the field is present but malformed, in which case it pushes an error and returns
// false.
bool getOptionalNumber(const Json& obj, const char* key, const std::string& path, std::vector<std::string>& errors,
                        double def, double& out) {
    if (!obj.contains(key)) {
        out = def;
        return true;
    }
    return getRequiredNumber(obj, key, path, errors, out);
}

// Required integer field (JSON integer type, not bool/float), in [lo, hi] inclusive.
bool getRequiredInteger(const Json& obj, const char* key, const std::string& path, std::vector<std::string>& errors,
                         long long lo, long long hi, long long& out) {
    const std::string fieldPath = joinPath(path, key);
    if (!obj.contains(key)) {
        errors.push_back(fieldPath + ": missing");
        return false;
    }
    const Json& value = obj.at(key);
    if (!(value.is_number_integer() || value.is_number_unsigned())) {
        errors.push_back(fieldPath + ": must be an integer");
        return false;
    }
    long long parsed = 0;
    if (value.is_number_unsigned()) {
        const std::uint64_t u = value.get<std::uint64_t>();
        if (u > static_cast<std::uint64_t>(std::numeric_limits<long long>::max())) {
            errors.push_back(fieldPath + ": out of range");
            return false;
        }
        parsed = static_cast<long long>(u);
    } else {
        parsed = value.get<long long>();
    }
    if (parsed < lo || parsed > hi) {
        errors.push_back(fieldPath + ": out of range");
        return false;
    }
    out = parsed;
    return true;
}

// Required 2-element finite-number array field, e.g. "pos" or "size". Pushes one error per
// problem (missing/wrong type/wrong length/bad element) and returns std::nullopt if anything
// was wrong.
std::optional<Vec2> parseVec2Field(const Json& obj, const char* key, const std::string& path,
                                    std::vector<std::string>& errors) {
    const std::string fieldPath = joinPath(path, key);
    if (!obj.contains(key)) {
        errors.push_back(fieldPath + ": missing");
        return std::nullopt;
    }
    const Json& value = obj.at(key);
    if (!value.is_array() || value.size() != 2) {
        errors.push_back(fieldPath + ": must be an array of 2 numbers");
        return std::nullopt;
    }
    bool ok = true;
    double components[2] = {0.0, 0.0};
    for (std::size_t i = 0; i < 2; ++i) {
        const Json& element = value[i];
        const std::string elementPath = fieldPath + "[" + std::to_string(i) + "]";
        if (!element.is_number()) {
            errors.push_back(elementPath + ": must be a number");
            ok = false;
            continue;
        }
        const double d = element.get<double>();
        if (!std::isfinite(d)) {
            errors.push_back(elementPath + ": must be finite");
            ok = false;
            continue;
        }
        if (std::fabs(d) > kMaxMagnitude) {
            errors.push_back(elementPath + ": magnitude too large");
            ok = false;
            continue;
        }
        components[i] = d;
    }
    if (!ok) return std::nullopt;
    return Vec2{components[0], components[1]};
}

std::optional<VehicleType> vehicleTypeFromString(const std::string& text) {
    if (text == "compact") return VehicleType::Compact;
    if (text == "sedan") return VehicleType::Sedan;
    if (text == "van") return VehicleType::Van;
    if (text == "truck") return VehicleType::Truck;
    return std::nullopt;
}

// Validates the file name pattern (^[0-9]{3,}-[a-z0-9-]+\\.json$), and on success extracts
// the id (file name without ".json") and the leading number. Pushes a whole-file error and
// returns false on any problem, including a digit run too long to fit an int.
bool validateFileName(const std::string& fileName, std::string& idOut, int& numberOut,
                       std::vector<std::string>& errors) {
    static const std::regex kPattern(R"(^[0-9]{3,}-[a-z0-9-]+\.json$)");
    if (!std::regex_match(fileName, kPattern)) {
        errors.push_back("invalid file name (expected NNN-slug.json)");
        return false;
    }
    const std::size_t dash = fileName.find('-');
    const std::string digits = fileName.substr(0, dash);
    long long value = 0;
    const auto result = std::from_chars(digits.data(), digits.data() + digits.size(), value);
    if (result.ec != std::errc{} || value > static_cast<long long>(std::numeric_limits<int>::max())) {
        errors.push_back("file name number is too large");
        return false;
    }
    idOut = fileName.substr(0, fileName.size() - 5);  // strip ".json"
    numberOut = static_cast<int>(value);
    return true;
}

struct CarsParseResult {
    std::vector<ParkedCar> cars;
    bool fieldOk = false;
};

CarsParseResult parseCars(const Json& root, std::vector<std::string>& errors) {
    CarsParseResult out;
    if (!root.contains("cars")) {
        errors.push_back("cars: missing");
        return out;
    }
    const Json& array = root.at("cars");
    if (!array.is_array()) {
        errors.push_back("cars: must be an array");
        return out;
    }
    out.fieldOk = true;

    for (std::size_t i = 0; i < array.size(); ++i) {
        const std::string path = "cars[" + std::to_string(i) + "]";
        const Json& item = array[i];
        if (!item.is_object()) {
            errors.push_back(path + ": must be an object");
            continue;
        }
        checkUnknownFields(item, {"type", "pos", "angle", "color"}, path, errors);

        bool itemOk = true;
        VehicleType type = VehicleType::Sedan;
        if (!item.contains("type")) {
            errors.push_back(path + ".type: missing");
            itemOk = false;
        } else if (!item.at("type").is_string()) {
            errors.push_back(path + ".type: must be a string");
            itemOk = false;
        } else {
            const std::string text = item.at("type").get<std::string>();
            const auto mapped = vehicleTypeFromString(text);
            if (!mapped.has_value()) {
                errors.push_back(path + ".type: unknown vehicle type \"" + text + "\"");
                itemOk = false;
            } else {
                type = *mapped;
            }
        }

        const auto pos = parseVec2Field(item, "pos", path, errors);
        if (!pos.has_value()) itemOk = false;

        double angleDeg = 0.0;
        if (!getRequiredNumber(item, "angle", path, errors, angleDeg)) itemOk = false;

        const bool hasColor = item.contains("color");
        long long color = 0;
        if (hasColor && !getRequiredInteger(item, "color", path, errors, 0, 5, color)) itemOk = false;

        if (!itemOk) continue;

        ParkedCar car;
        car.type = type;
        car.pose = Pose{*pos, angleDeg * kDeg};
        // Default color is deterministic from the index and differs between adjacent cars
        // (consecutive indices always differ mod 6).
        car.color = hasColor ? static_cast<int>(color) : static_cast<int>(i % 6);
        out.cars.push_back(car);
    }
    return out;
}

struct WallsParseResult {
    std::vector<Obb> walls;
    bool fieldOk = false;
};

WallsParseResult parseWalls(const Json& root, std::vector<std::string>& errors) {
    WallsParseResult out;
    if (!root.contains("walls")) {
        errors.push_back("walls: missing");
        return out;
    }
    const Json& array = root.at("walls");
    if (!array.is_array()) {
        errors.push_back("walls: must be an array");
        return out;
    }
    out.fieldOk = true;

    for (std::size_t i = 0; i < array.size(); ++i) {
        const std::string path = "walls[" + std::to_string(i) + "]";
        const Json& item = array[i];
        if (!item.is_object()) {
            errors.push_back(path + ": must be an object");
            continue;
        }
        checkUnknownFields(item, {"pos", "size", "angle"}, path, errors);

        bool itemOk = true;
        const auto pos = parseVec2Field(item, "pos", path, errors);
        if (!pos.has_value()) itemOk = false;
        const auto size = parseVec2Field(item, "size", path, errors);
        if (!size.has_value()) itemOk = false;
        double angleDeg = 0.0;
        if (!getOptionalNumber(item, "angle", path, errors, 0.0, angleDeg)) itemOk = false;
        if (!itemOk) continue;

        if (size->x < 4.0 || size->y < 4.0) {
            errors.push_back(path + ".size: each side must be at least 4px");
            continue;
        }

        out.walls.push_back(Obb{*pos, Vec2{size->x / 2.0, size->y / 2.0}, angleDeg * kDeg});
    }
    return out;
}

Obb fieldBox(Vec2 size) {
    return Obb{Vec2{size.x / 2.0, size.y / 2.0}, Vec2{size.x / 2.0, size.y / 2.0}, 0.0};
}

Obb carBox(const Pose& pose, VehicleType type) {
    const VehicleDimensions dims = dimensionsOf(type);
    return Obb{pose.pos, Vec2{dims.length / 2.0, dims.width / 2.0}, pose.angle};
}

}  // namespace

LevelLoadResult parseLevel(std::string_view json, std::string_view fileName) {
    LevelLoadResult result;
    std::vector<std::string> errors;
    const std::string file(fileName);

    std::string id;
    int number = 0;
    validateFileName(file, id, number, errors);

    Json root;
    try {
        root = Json::parse(json.begin(), json.end());
    } catch (const Json::exception& e) {
        errors.push_back(std::string("invalid JSON: ") + e.what());
        for (std::string& e2 : errors) e2 = file + ": " + e2;
        result.errors = std::move(errors);
        return result;
    }

    if (!root.is_object()) {
        errors.push_back("root must be a JSON object");
        for (std::string& e : errors) e = file + ": " + e;
        result.errors = std::move(errors);
        return result;
    }

    checkUnknownFields(root, {"formatVersion", "name", "size", "parTime", "start", "exit", "cars", "walls", "scoring"},
                        "", errors);

    long long formatVersion = 0;
    if (getRequiredInteger(root, "formatVersion", "", errors, std::numeric_limits<long long>::min(),
                            std::numeric_limits<long long>::max(), formatVersion)) {
        if (formatVersion != 1) {
            errors.push_back("formatVersion: unsupported format version " + std::to_string(formatVersion));
        }
    }

    std::string name;
    if (!root.contains("name")) {
        errors.push_back("name: missing");
    } else if (!root.at("name").is_string()) {
        errors.push_back("name: must be a string");
    } else {
        name = root.at("name").get<std::string>();
        if (name.empty() || name.size() > 24) {
            errors.push_back("name: must be 1-24 characters");
        } else if (!std::all_of(name.begin(), name.end(),
                                 [](unsigned char c) { return c >= 0x20 && c <= 0x7e; })) {
            errors.push_back("name: must be printable ASCII");
        }
    }

    bool sizeOk = false;
    Vec2 size{};
    if (const auto sizeOpt = parseVec2Field(root, "size", "", errors); sizeOpt.has_value()) {
        size = *sizeOpt;
        if (size.x <= 0.0 || size.y <= 0.0) {
            errors.push_back("size: must be positive");
        } else if (size.x > kFieldMaxWidth || size.y > kFieldMaxHeight) {
            errors.push_back("size: must be at most 320x166");
        } else {
            sizeOk = true;
        }
    }

    double parTime = 0.0;
    bool parTimeOk = getRequiredNumber(root, "parTime", "", errors, parTime);
    if (parTimeOk && parTime <= 0.0) {
        errors.push_back("parTime: must be greater than 0");
        parTimeOk = false;
    }

    bool startOk = false;
    Pose start{};
    if (!root.contains("start")) {
        errors.push_back("start: missing");
    } else if (!root.at("start").is_object()) {
        errors.push_back("start: must be an object");
    } else {
        const Json& s = root.at("start");
        checkUnknownFields(s, {"pos", "angle"}, "start", errors);
        const auto pos = parseVec2Field(s, "pos", "start", errors);
        double angleDeg = 0.0;
        const bool angleOk = getRequiredNumber(s, "angle", "start", errors, angleDeg);
        if (pos.has_value() && angleOk) {
            start = Pose{*pos, angleDeg * kDeg};
            startOk = true;
        }
    }

    bool exitOk = false;
    Obb exit{};
    if (!root.contains("exit")) {
        errors.push_back("exit: missing");
    } else if (!root.at("exit").is_object()) {
        errors.push_back("exit: must be an object");
    } else {
        const Json& e = root.at("exit");
        checkUnknownFields(e, {"pos", "size", "angle"}, "exit", errors);
        const auto pos = parseVec2Field(e, "pos", "exit", errors);
        const auto exitSize = parseVec2Field(e, "size", "exit", errors);
        double angleDeg = 0.0;
        const bool angleOk = getOptionalNumber(e, "angle", "exit", errors, 0.0, angleDeg);
        if (pos.has_value() && exitSize.has_value() && angleOk) {
            const double shortSide = std::min(exitSize->x, exitSize->y);
            const double longSide = std::max(exitSize->x, exitSize->y);
            if (shortSide < 16.0 || longSide < 28.0) {
                errors.push_back("exit.size: short side must be >= 16px and long side >= 28px");
            } else {
                exit = Obb{*pos, Vec2{exitSize->x / 2.0, exitSize->y / 2.0}, angleDeg * kDeg};
                exitOk = true;
            }
        }
    }

    const CarsParseResult carsResult = parseCars(root, errors);
    const WallsParseResult wallsResult = parseWalls(root, errors);

    ScoringRules scoring{};
    if (root.contains("scoring")) {
        const Json& sc = root.at("scoring");
        if (!sc.is_object()) {
            errors.push_back("scoring: must be an object");
        } else {
            checkUnknownFields(sc, {"startScore", "hitPenalty", "secondPenalty"}, "scoring", errors);
            long long startScore = scoring.startScore;
            if (sc.contains("startScore") &&
                getRequiredInteger(sc, "startScore", "scoring", errors, 1, 1000000000LL, startScore)) {
                scoring.startScore = static_cast<int>(startScore);
            }
            long long hitPenalty = scoring.hitPenalty;
            if (sc.contains("hitPenalty") &&
                getRequiredInteger(sc, "hitPenalty", "scoring", errors, 0, 1000000000LL, hitPenalty)) {
                scoring.hitPenalty = static_cast<int>(hitPenalty);
            }
            long long secondPenalty = scoring.secondPenalty;
            if (sc.contains("secondPenalty") &&
                getRequiredInteger(sc, "secondPenalty", "scoring", errors, 0, 1000000000LL, secondPenalty)) {
                scoring.secondPenalty = static_cast<int>(secondPenalty);
            }
        }
    }

    // Geometry checks, only for the parts that parsed correctly (see parseVec2Field etc.
    // above): a field that already has a type/range error is simply skipped here rather than
    // checked against garbage.
    if (sizeOk && startOk) {
        const Obb box = carBox(start, VehicleType::Sedan);
        if (!containsObb(fieldBox(size), box)) {
            errors.push_back("start: must lie fully inside the field");
        }
    }
    if (sizeOk && exitOk) {
        if (!containsObb(fieldBox(size), exit)) {
            errors.push_back("exit: must lie fully inside the field");
        }
    }
    if (startOk && exitOk) {
        const Obb box = carBox(start, VehicleType::Sedan);
        if (containsObb(exit, box)) {
            errors.push_back("start: must not already be inside the exit");
        }
    }
    if (startOk) {
        const Obb box = carBox(start, VehicleType::Sedan);
        bool overlapsCar = false;
        for (const ParkedCar& car : carsResult.cars) {
            if (intersect(box, carBox(car.pose, car.type)).overlap) {
                overlapsCar = true;
                break;
            }
        }
        if (overlapsCar) errors.push_back("start: overlaps a parked car");

        bool overlapsWall = false;
        for (const Obb& wall : wallsResult.walls) {
            if (intersect(box, wall).overlap) {
                overlapsWall = true;
                break;
            }
        }
        if (overlapsWall) errors.push_back("start: overlaps a wall");
    }
    if (exitOk) {
        bool overlapsCar = false;
        for (const ParkedCar& car : carsResult.cars) {
            if (intersect(exit, carBox(car.pose, car.type)).overlap) {
                overlapsCar = true;
                break;
            }
        }
        if (overlapsCar) errors.push_back("exit: overlapped by a parked car");

        bool overlapsWall = false;
        for (const Obb& wall : wallsResult.walls) {
            if (intersect(exit, wall).overlap) {
                overlapsWall = true;
                break;
            }
        }
        if (overlapsWall) errors.push_back("exit: overlapped by a wall");
    }
    for (std::size_t i = 0; i < carsResult.cars.size(); ++i) {
        const Obb a = carBox(carsResult.cars[i].pose, carsResult.cars[i].type);
        for (std::size_t j = i + 1; j < carsResult.cars.size(); ++j) {
            const Obb b = carBox(carsResult.cars[j].pose, carsResult.cars[j].type);
            if (intersect(a, b).overlap) {
                errors.push_back("cars[" + std::to_string(j) + "]: overlaps cars[" + std::to_string(i) + "]");
            }
        }
        for (std::size_t j = 0; j < wallsResult.walls.size(); ++j) {
            if (intersect(a, wallsResult.walls[j]).overlap) {
                errors.push_back("cars[" + std::to_string(i) + "]: overlaps walls[" + std::to_string(j) + "]");
            }
        }
    }

    if (errors.empty()) {
        Level level;
        level.id = id;
        level.number = number;
        level.name = name;
        level.size = size;
        level.parTime = parTime;
        level.start = start;
        level.exit = exit;
        level.cars = carsResult.cars;
        level.walls = wallsResult.walls;
        level.scoring = scoring;
        result.level = std::move(level);
    }

    for (std::string& e : errors) e = file + ": " + e;
    result.errors = std::move(errors);
    return result;
}

std::vector<Obstacle> levelObstacles(const Level& level) {
    std::vector<Obstacle> obstacles = boundaryWalls(level.size.x, level.size.y, kBoundaryObstacleId);

    int nextId = 1;
    for (const ParkedCar& car : level.cars) {
        obstacles.push_back(Obstacle{nextId++, carBox(car.pose, car.type)});
    }
    for (const Obb& wall : level.walls) {
        obstacles.push_back(Obstacle{nextId++, wall});
    }
    return obstacles;
}

Simulation makeSimulation(const Level& level) {
    return Simulation(VehicleParams{}, levelObstacles(level), level.start);
}

}  // namespace gridlock
