// ─────────────────────────────────────────────────────────────────────
// CharacterDBJSON.cpp — JSON parsing for web builds (Emscripten)
// ─────────────────────────────────────────────────────────────────────
#include "Dangadle/Data/CharacterDB.hpp"
#include "Dangadle/Data/CharacterDBJSON.hpp"

#include <SDL3/SDL_log.h>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <map>

namespace dangadle {

// ════════════════════════════════════════════════════════════════════
// JSON Parser — minimal but sufficient for character data
// ════════════════════════════════════════════════════════════════════

namespace {

/// Minimal JSON value type for parsing
enum class JSONValueType {
    Null,
    Boolean,
    Number,
    String,
    Array,
    Object
};

/// Simple JSON value representation
struct JSONValue {
    JSONValueType type;
    std::string stringValue;
    double numberValue = 0.0;
    std::vector<JSONValue> arrayValue;
    std::map<std::string, JSONValue> objectValue;
};

/// Skip whitespace in a string at position pos. Returns updated pos.
size_t skipWhitespace(const std::string& json, size_t pos)
{
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos])))
        ++pos;
    return pos;
}

/// Parse a JSON string (assumes we're at the opening quote)
std::pair<bool, std::string> parseJSONString(const std::string& json, size_t& pos)
{
    if (pos >= json.size() || json[pos] != '"')
        return {false, ""};
    
    ++pos; // skip opening quote
    std::string result;
    while (pos < json.size()) {
        if (json[pos] == '"') {
            ++pos; // skip closing quote
            return {true, result};
        } else if (json[pos] == '\\' && pos + 1 < json.size()) {
            ++pos;
            switch (json[pos]) {
                case '"': result += '"'; break;
                case '\\': result += '\\'; break;
                case '/': result += '/'; break;
                case 'b': result += '\b'; break;
                case 'f': result += '\f'; break;
                case 'n': result += '\n'; break;
                case 'r': result += '\r'; break;
                case 't': result += '\t'; break;
                default: result += json[pos];
            }
            ++pos;
        } else {
            result += json[pos];
            ++pos;
        }
    }
    return {false, ""}; // Unterminated string
}

/// Parse a JSON number
std::pair<bool, double> parseJSONNumber(const std::string& json, size_t& pos)
{
    size_t start = pos;
    if (pos < json.size() && (json[pos] == '-' || json[pos] == '+'))
        ++pos;
    
    while (pos < json.size() && std::isdigit(static_cast<unsigned char>(json[pos])))
        ++pos;
    
    if (pos < json.size() && json[pos] == '.') {
        ++pos;
        while (pos < json.size() && std::isdigit(static_cast<unsigned char>(json[pos])))
            ++pos;
    }
    
    if (pos < json.size() && (json[pos] == 'e' || json[pos] == 'E')) {
        ++pos;
        if (pos < json.size() && (json[pos] == '-' || json[pos] == '+'))
            ++pos;
        while (pos < json.size() && std::isdigit(static_cast<unsigned char>(json[pos])))
            ++pos;
    }
    
    if (start == pos)
        return {false, 0.0};
    
    try {
        return {true, std::stod(json.substr(start, pos - start))};
    } catch (...) {
        return {false, 0.0};
    }
}

/// Forward declaration
std::pair<bool, JSONValue> parseJSONValue(const std::string& json, size_t& pos);

/// Parse JSON array [...]
std::pair<bool, JSONValue> parseJSONArray(const std::string& json, size_t& pos)
{
    JSONValue result;
    result.type = JSONValueType::Array;
    
    if (pos >= json.size() || json[pos] != '[')
        return {false, result};
    
    ++pos;
    pos = skipWhitespace(json, pos);
    
    // Empty array
    if (pos < json.size() && json[pos] == ']') {
        ++pos;
        return {true, result};
    }
    
    while (pos < json.size()) {
        auto [ok, val] = parseJSONValue(json, pos);
        if (!ok) return {false, result};
        result.arrayValue.push_back(val);
        
        pos = skipWhitespace(json, pos);
        if (pos >= json.size())
            return {false, result};
        
        if (json[pos] == ']') {
            ++pos;
            return {true, result};
        }
        if (json[pos] != ',')
            return {false, result};
        ++pos;
        pos = skipWhitespace(json, pos);
    }
    return {false, result};
}

/// Parse JSON object {...}
std::pair<bool, JSONValue> parseJSONObject(const std::string& json, size_t& pos)
{
    JSONValue result;
    result.type = JSONValueType::Object;
    
    if (pos >= json.size() || json[pos] != '{')
        return {false, result};
    
    ++pos;
    pos = skipWhitespace(json, pos);
    
    // Empty object
    if (pos < json.size() && json[pos] == '}') {
        ++pos;
        return {true, result};
    }
    
    while (pos < json.size()) {
        pos = skipWhitespace(json, pos);
        
        // Parse key
        if (pos >= json.size() || json[pos] != '"')
            return {false, result};
        
        auto [keyOk, key] = parseJSONString(json, pos);
        if (!keyOk) return {false, result};
        
        pos = skipWhitespace(json, pos);
        if (pos >= json.size() || json[pos] != ':')
            return {false, result};
        ++pos;
        
        // Parse value
        auto [valOk, val] = parseJSONValue(json, pos);
        if (!valOk) return {false, result};
        result.objectValue[key] = val;
        
        pos = skipWhitespace(json, pos);
        if (pos >= json.size())
            return {false, result};
        
        if (json[pos] == '}') {
            ++pos;
            return {true, result};
        }
        if (json[pos] != ',')
            return {false, result};
        ++pos;
    }
    return {false, result};
}

/// Parse any JSON value
std::pair<bool, JSONValue> parseJSONValue(const std::string& json, size_t& pos)
{
    pos = skipWhitespace(json, pos);
    
    if (pos >= json.size())
        return {false, JSONValue{JSONValueType::Null}};
    
    if (json[pos] == '"') {
        auto [ok, str] = parseJSONString(json, pos);
        JSONValue result;
        result.type = JSONValueType::String;
        result.stringValue = str;
        return {ok, result};
    }
    
    if (json[pos] == '{')
        return parseJSONObject(json, pos);
    
    if (json[pos] == '[')
        return parseJSONArray(json, pos);
    
    if (pos + 4 <= json.size() && json.substr(pos, 4) == "null") {
        pos += 4;
        return {true, JSONValue{JSONValueType::Null}};
    }
    
    if (pos + 4 <= json.size() && json.substr(pos, 4) == "true") {
        pos += 4;
        JSONValue result;
        result.type = JSONValueType::Boolean;
        result.numberValue = 1.0;
        return {true, result};
    }
    
    if (pos + 5 <= json.size() && json.substr(pos, 5) == "false") {
        pos += 5;
        JSONValue result;
        result.type = JSONValueType::Boolean;
        result.numberValue = 0.0;
        return {true, result};
    }
    
    auto [ok, num] = parseJSONNumber(json, pos);
    if (ok) {
        JSONValue result;
        result.type = JSONValueType::Number;
        result.numberValue = num;
        return {true, result};
    }
    
    return {false, JSONValue{JSONValueType::Null}};
}

/// Helper: get string from JSON value
std::string getStringValue(const JSONValue& val)
{
    if (val.type == JSONValueType::String)
        return val.stringValue;
    if (val.type == JSONValueType::Number)
        return std::to_string(static_cast<int>(val.numberValue));
    return "";
}

/// Helper: get int from JSON value
int getIntValue(const JSONValue& val)
{
    if (val.type == JSONValueType::Number)
        return static_cast<int>(val.numberValue);
    return 0;
}

/// Helper: get array from JSON value
const std::vector<JSONValue>& getArrayValue(const JSONValue& val)
{
    static const std::vector<JSONValue> empty;
    if (val.type == JSONValueType::Array)
        return val.arrayValue;
    return empty;
}

} // namespace

// ════════════════════════════════════════════════════════════════════
// loadCharactersFromJSON
// ════════════════════════════════════════════════════════════════════
bool loadCharactersFromJSON(CharacterDB& db, const std::string& filepath)
{
    // Read file
    std::ifstream file(filepath, std::ios::binary);
    if (!file) {
        SDL_Log("CharacterDB: failed to open JSON file %s", filepath.c_str());
        return false;
    }
    
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string jsonContent = buffer.str();
    file.close();
    
    // Parse JSON
    size_t pos = 0;
    auto [ok, root] = parseJSONValue(jsonContent, pos);
    if (!ok || root.type != JSONValueType::Array) {
        SDL_Log("CharacterDB: JSON root is not an array");
        return false;
    }
    
    // Load characters from array
    const auto& characters = getArrayValue(root);
    std::vector<Character> loaded;
    loaded.reserve(characters.size());
    
    for (size_t i = 0; i < characters.size(); ++i) {
        if (characters[i].type != JSONValueType::Object) {
            SDL_Log("CharacterDB: character %zu is not an object", i);
            continue;
        }
        
        const auto& obj = characters[i].objectValue;
        Character ch;
        
        // Helper to safely get value from object
        auto getValue = [&obj](const std::string& key) -> JSONValue {
            auto it = obj.find(key);
            if (it != obj.end())
                return it->second;
            return JSONValue{JSONValueType::Null};
        };
        
        ch.number = getIntValue(getValue("number"));
        ch.name = getStringValue(getValue("name"));
        ch.initial = getStringValue(getValue("initial"));
        ch.gender = getStringValue(getValue("gender"));
        ch.game = getStringValue(getValue("game"));
        ch.secondGame = getStringValue(getValue("secondGame"));
        ch.fate = getStringValue(getValue("fate"));
        ch.secondFate = getStringValue(getValue("secondFate"));
        ch.role = getStringValue(getValue("role"));
        ch.talentType = getStringValue(getValue("talentType"));
        ch.countryOfOrigin = getStringValue(getValue("countryOfOrigin"));
        ch.hairColor = getStringValue(getValue("hairColor"));
        ch.ship = getStringValue(getValue("ship"));
        ch.player = getStringValue(getValue("player"));
        ch.player2 = getStringValue(getValue("player2"));
        ch.seasonNumber = getIntValue(getValue("seasonNumber"));
        
        // Parse acceptedNames array
        const JSONValue acceptedNamesValue = getValue("acceptedNames");
        const auto& namesArray = getArrayValue(acceptedNamesValue);
        for (const auto& nameVal : namesArray) {
            ch.acceptedNames.push_back(getStringValue(nameVal));
        }

        // Ensure the primary name is always accepted, matching the XLSX loader.
        bool primaryFound = false;
        for (const auto& n : ch.acceptedNames) {
            if (n == ch.name) {
                primaryFound = true;
                break;
            }
        }
        if (!primaryFound && !ch.name.empty()) {
            ch.acceptedNames.insert(ch.acceptedNames.begin(), ch.name);
        }
        
        // Skip empty characters
        if (ch.name.empty()) continue;
        
        loaded.push_back(std::move(ch));
    }
    
    if (loaded.empty()) {
        SDL_Log("CharacterDB: no valid characters loaded from JSON");
        return false;
    }
    
    // Load the characters into the database
    db.loadFromVector(std::move(loaded));
    
    SDL_Log("CharacterDB: successfully loaded %zu characters from JSON", db.characters().size());
    return true;
}

bool saveCharactersToJSON(const CharacterDB& db, const std::string& filepath)
{
    std::ofstream file(filepath, std::ios::binary | std::ios::trunc);
    if (!file) {
        SDL_Log("CharacterDB: failed to open JSON output file %s", filepath.c_str());
        return false;
    }

    auto writeJSONString = [&file](const std::string& value) {
        file << '"';
        for (unsigned char ch : value) {
            switch (ch) {
                case '\\': file << "\\\\"; break;
                case '"': file << "\\\""; break;
                case '\b': file << "\\b"; break;
                case '\f': file << "\\f"; break;
                case '\n': file << "\\n"; break;
                case '\r': file << "\\r"; break;
                case '\t': file << "\\t"; break;
                default:
                    if (ch < 0x20) {
                        static constexpr char hex[] = "0123456789ABCDEF";
                        file << "\\u00"
                             << hex[(ch >> 4) & 0x0F]
                             << hex[ch & 0x0F];
                    } else {
                        file << static_cast<char>(ch);
                    }
                    break;
            }
        }
        file << '"';
    };

    auto writeField = [&](const char* key, const auto& value, bool comma = true) {
        file << "    ";
        writeJSONString(key);
        file << ": ";
        value();
        if (comma) {
            file << ',';
        }
        file << '\n';
    };

    const auto& characters = db.characters();
    file << "[\n";

    for (size_t i = 0; i < characters.size(); ++i) {
        const auto& ch = characters[i];
        file << "  {\n";

        writeField("number", [&] { file << ch.number; });
        writeField("name", [&] { writeJSONString(ch.name); });
        writeField("initial", [&] { writeJSONString(ch.initial); });
        writeField("gender", [&] { writeJSONString(ch.gender); });
        writeField("game", [&] { writeJSONString(ch.game); });
        writeField("secondGame", [&] { writeJSONString(ch.secondGame); });
        writeField("fate", [&] { writeJSONString(ch.fate); });
        writeField("secondFate", [&] { writeJSONString(ch.secondFate); });
        writeField("role", [&] { writeJSONString(ch.role); });
        writeField("talentType", [&] { writeJSONString(ch.talentType); });
        writeField("countryOfOrigin", [&] { writeJSONString(ch.countryOfOrigin); });
        writeField("hairColor", [&] { writeJSONString(ch.hairColor); });
        writeField("ship", [&] { writeJSONString(ch.ship); });
        writeField("player", [&] { writeJSONString(ch.player); });
        writeField("player2", [&] { writeJSONString(ch.player2); });
        writeField("seasonNumber", [&] { file << ch.seasonNumber; });

        writeField("acceptedNames", [&] {
            file << "[";
            for (size_t nameIndex = 0; nameIndex < ch.acceptedNames.size(); ++nameIndex) {
                if (nameIndex > 0) {
                    file << ", ";
                }
                writeJSONString(ch.acceptedNames[nameIndex]);
            }
            file << "]";
        }, false);

        file << "  }";
        if (i + 1 < characters.size()) {
            file << ',';
        }
        file << '\n';
    }

    file << "]\n";

    if (!file) {
        SDL_Log("CharacterDB: failed while writing JSON output %s", filepath.c_str());
        return false;
    }

    SDL_Log("CharacterDB: wrote %zu characters to %s", characters.size(), filepath.c_str());
    return true;
}

} // namespace dangadle
