#pragma once

#include <string>
#include <vector>
#include <optional>
#include <random>
#include <cstdint>
#include <algorithm>

namespace dangadle {

// ─── Character data ────────────────────────────────────────────────
struct Character {
    int         number       = 0;
    std::string name;            // Postać
    std::string initial;         // Inicjał
    std::string gender;          // Płeć
    std::string game;            // Gra
    std::string secondGame;      // Druga Gra
    std::string fate;            // Los
    std::string secondFate;      // Drugi Los
    std::string role;            // Rola
    std::string talentType;      // Typ Talentu
    std::string countryOfOrigin; // Kraj Pochodzenia
    std::string hairColor;       // Kolor Włosów
    std::string ship;            // Statek
    std::string player;          // Gracz
    std::string player2;         // Gracze2
    int         seasonNumber = 0; // Nr Sezonu

    /// All names that count as valid guesses for this character.
    /// Includes the primary name and any extra aliases.
    std::vector<std::string> acceptedNames;
};

// ─── Match result for a single field ───────────────────────────────
enum class MatchResult {
    Exact,    // Green  — perfect match
    Partial,  // Yellow — target value contains guessed value (or vice versa)
    Wrong     // Red    — no relation
};

// ─── Result of comparing a guessed character against the target ────
struct GuessResult {
    const Character* guessed     = nullptr;
    MatchResult genderMatch      = MatchResult::Wrong;
    MatchResult countryMatch     = MatchResult::Wrong;
    MatchResult gameMatch        = MatchResult::Wrong;
    MatchResult fateMatch        = MatchResult::Wrong;
    MatchResult roleMatch        = MatchResult::Wrong;
    MatchResult talentMatch      = MatchResult::Wrong;
    MatchResult hairMatch        = MatchResult::Wrong;
    int         seasonDelta      = 0;     // >0 means target season is higher
    bool        isCorrect        = false;
};

// ─── Character database ────────────────────────────────────────────
class CharacterDB {
public:
    /// Load characters from an xlsx file.  Returns true on success.
    bool loadFromXlsx(const std::string& filepath);

    /// Load characters from a vector (used by JSON loader).
    void loadFromVector(std::vector<Character> chars) { characters_ = std::move(chars); }

    /// Get all loaded characters.
    [[nodiscard]] const std::vector<Character>& characters() const { return characters_; }

    /// Return up to maxResults characters whose accepted name starts with the query.
    [[nodiscard]] std::vector<const Character*> getAutocomplete(
        const std::string& query, int maxResults = 10) const;

    /// Find a character by an exact accepted-name match (case-insensitive).
    [[nodiscard]] const Character* findByName(const std::string& name) const;

    /// Pick a random character using the supplied RNG.
    [[nodiscard]] const Character* getRandomCharacter(std::mt19937& rng) const;

    /// Pick a deterministic "daily" character based on today's date.
    [[nodiscard]] const Character* getDailyCharacter() const;

    /// Compare a guessed character against a target character.
    [[nodiscard]] static GuessResult compareCharacters(
        const Character& guessed, const Character& target);

    [[nodiscard]] bool empty() const { return characters_.empty(); }

private:
    std::vector<Character> characters_;

    // Helpers
    static MatchResult  compareField(const std::string& guessed, const std::string& target);
    static std::vector<std::string> splitAcceptedNames(const std::string& raw);
    static std::string  toLowerUTF8(const std::string& str);
    static std::string  getCellString(auto& worksheet, uint32_t row, uint16_t col);
    static int          getCellInt(auto& worksheet, uint32_t row, uint16_t col);
};

} // namespace dangadle
