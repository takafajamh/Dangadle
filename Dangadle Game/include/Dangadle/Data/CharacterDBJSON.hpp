#pragma once

#include <string>

namespace dangadle {

class CharacterDB;

/// Load characters from a JSON file (web-safe alternative to xlsx parsing).
/// Returns true on success, false otherwise.
bool loadCharactersFromJSON(CharacterDB& db, const std::string& filepath);

/// Save characters to a JSON file.
/// Returns true on success, false otherwise.
bool saveCharactersToJSON(const CharacterDB& db, const std::string& filepath);

} // namespace dangadle
