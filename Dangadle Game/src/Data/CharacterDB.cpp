// ─────────────────────────────────────────────────────────────────────
// CharacterDB.cpp — xlsx parsing via OpenXLSX + autocomplete / matching
// ─────────────────────────────────────────────────────────────────────
#include "Dangadle/Data/CharacterDB.hpp"

#ifndef __EMSCRIPTEN__
#include <OpenXLSX.hpp>
#endif
#include <SDL3/SDL_log.h>

#include <algorithm>
#include <chrono>
#include <cctype>
#include <ctime>
#include <sstream>

namespace dangadle {

#ifndef __EMSCRIPTEN__
// ════════════════════════════════════════════════════════════════════
// Helpers — cell access
// ════════════════════════════════════════════════════════════════════

/// Read a cell as a string, handling empty / numeric cells gracefully.
static std::string readCellAsString(OpenXLSX::XLWorksheet& ws, uint32_t row, uint16_t col)
{
    try {
        auto cell = ws.cell(row, col);
        auto& val  = cell.value();

        switch (val.type()) {
            case OpenXLSX::XLValueType::String:
                return val.get<std::string>();
            case OpenXLSX::XLValueType::Integer:
                return std::to_string(val.get<int64_t>());
            case OpenXLSX::XLValueType::Float:
                return std::to_string(val.get<double>());
            case OpenXLSX::XLValueType::Boolean:
                return val.get<bool>() ? "true" : "false";
            default:
                return "";
        }
    } catch (...) {
        return "";
    }
}

/// Read a cell as an integer, defaulting to 0.
static int readCellAsInt(OpenXLSX::XLWorksheet& ws, uint32_t row, uint16_t col)
{
    try {
        auto cell = ws.cell(row, col);
        auto& val  = cell.value();

        switch (val.type()) {
            case OpenXLSX::XLValueType::Integer:
                return static_cast<int>(val.get<int64_t>());
            case OpenXLSX::XLValueType::Float:
                return static_cast<int>(val.get<double>());
            case OpenXLSX::XLValueType::String: {
                const auto s = val.get<std::string>();
                try { return std::stoi(s); } catch (...) { return 0; }
            }
            default:
                return 0;
        }
    } catch (...) {
        return 0;
    }
}

// ════════════════════════════════════════════════════════════════════
// loadFromXlsx
// ════════════════════════════════════════════════════════════════════
bool CharacterDB::loadFromXlsx(const std::string& filepath)
{
    try {
        OpenXLSX::XLDocument doc;
        doc.open(filepath);

        // Use the first worksheet (Arkusz1)
        auto sheetNames = doc.workbook().sheetNames();
        if (sheetNames.empty()) {
            SDL_Log("CharacterDB: no sheets found in %s", filepath.c_str());
            doc.close();
            return false;
        }

        auto ws = doc.workbook().worksheet(sheetNames[0]);
        auto rowCount = ws.rowCount();

        SDL_Log("CharacterDB: parsing sheet '%s' — %u rows", sheetNames[0].c_str(), rowCount);

        characters_.clear();
        characters_.reserve(rowCount);

        // Workbook layout (1-indexed) as provided by the user:
        //  B(2)=Numer  C(3)=Postać  D(4)=Inicjał  E(5)=Płeć  F(6)=Gra  G(7)=Druga Gra
        //  H(8)=Los  I(9)=Drugi Los  J(10)=Rola  K(11)=Typ Talentu  L(12)=Kraj Pochodzenia
        //  M(13)=Kolor Włosów  N(14)=Statek  O(15)=Gracz  P(16)=Gracze2
        //  Q(17)=Akceptowane Imiona  R(18)=Nr Sezonu

        for (uint32_t r = 4; r <= rowCount; ++r) {
            Character ch;
            ch.number          = readCellAsInt(ws, r, 2);
            ch.name            = readCellAsString(ws, r, 3);
            ch.initial         = readCellAsString(ws, r, 4);
            ch.gender          = readCellAsString(ws, r, 5);
            ch.game            = readCellAsString(ws, r, 6);
            ch.secondGame      = readCellAsString(ws, r, 7);
            ch.fate            = readCellAsString(ws, r, 8);
            ch.secondFate      = readCellAsString(ws, r, 9);
            ch.role            = readCellAsString(ws, r, 10);
            ch.talentType      = readCellAsString(ws, r, 11);
            ch.countryOfOrigin = readCellAsString(ws, r, 12);
            ch.hairColor       = readCellAsString(ws, r, 13);
            ch.ship            = readCellAsString(ws, r, 14);
            ch.player          = readCellAsString(ws, r, 15);
            ch.player2         = readCellAsString(ws, r, 16);
            ch.seasonNumber    = readCellAsInt(ws, r, 18);

            // Parse accepted names (comma-separated), always include the primary name
            std::string rawAccepted = readCellAsString(ws, r, 17);
            ch.acceptedNames = splitAcceptedNames(rawAccepted);

            // Ensure the primary name is always in accepted names
            bool primaryFound = false;
            for (const auto& n : ch.acceptedNames) {
                if (toLowerUTF8(n) == toLowerUTF8(ch.name)) {
                    primaryFound = true;
                    break;
                }
            }
            if (!primaryFound && !ch.name.empty()) {
                ch.acceptedNames.insert(ch.acceptedNames.begin(), ch.name);
            }

            if (r == 4) {
                SDL_Log(
                    "CharacterDB validation row %u: number=%d name=%s accepted_aliases=%zu",
                    r,
                    ch.number,
                    ch.name.c_str(),
                    ch.acceptedNames.size());
            }

            // Skip empty rows
            if (ch.name.empty()) continue;

            characters_.push_back(std::move(ch));
        }

        doc.close();
        SDL_Log("CharacterDB: loaded %zu characters", characters_.size());
        return !characters_.empty();

    } catch (const std::exception& e) {
        SDL_Log("CharacterDB: exception while loading %s — %s", filepath.c_str(), e.what());
        return false;
    }
}

#else

bool CharacterDB::loadFromXlsx(const std::string& filepath)
{
    SDL_Log("CharacterDB: xlsx loading is not available on web build (%s)", filepath.c_str());
    return false;
}

#endif

// ════════════════════════════════════════════════════════════════════
// getAutocomplete
// ════════════════════════════════════════════════════════════════════
std::vector<const Character*> CharacterDB::getAutocomplete(
    const std::string& query, int maxResults) const
{
    if (query.empty()) return {};

    std::string lowerQuery = toLowerUTF8(query);
    struct RankedMatch {
        const Character* character = nullptr;
        bool startsWithQuery = false;
        size_t firstMatchPos = std::string::npos;
    };

    std::vector<RankedMatch> ranked;
    ranked.reserve(characters_.size());

    for (const auto& ch : characters_) {
        bool foundAny = false;
        bool foundPrefix = false;
        size_t bestPos = std::string::npos;

        for (const auto& accepted : ch.acceptedNames) {
            std::string lowerName = toLowerUTF8(accepted);
            const size_t pos = lowerName.find(lowerQuery);
            if (pos != std::string::npos) {
                foundAny = true;
                if (pos == 0)
                    foundPrefix = true;
                if (pos < bestPos)
                    bestPos = pos;
            }
        }

        if (foundAny) {
            ranked.push_back(RankedMatch{&ch, foundPrefix, bestPos});
        }
    }

    std::sort(ranked.begin(), ranked.end(), [](const RankedMatch& a, const RankedMatch& b) {
        if (a.startsWithQuery != b.startsWithQuery)
            return a.startsWithQuery > b.startsWithQuery;
        if (a.firstMatchPos != b.firstMatchPos)
            return a.firstMatchPos < b.firstMatchPos;
        return toLowerUTF8(a.character->name) < toLowerUTF8(b.character->name);
    });

    std::vector<const Character*> results;
    const size_t limit = (maxResults <= 0)
        ? ranked.size()
        : std::min(ranked.size(), static_cast<size_t>(maxResults));
    results.reserve(limit);
    for (size_t i = 0; i < limit; ++i) {
        results.push_back(ranked[i].character);
    }

    return results;
}

// ════════════════════════════════════════════════════════════════════
// findByName
// ════════════════════════════════════════════════════════════════════
const Character* CharacterDB::findByName(const std::string& name) const
{
    std::string lowerName = toLowerUTF8(name);

    for (const auto& ch : characters_) {
        for (const auto& accepted : ch.acceptedNames) {
            if (toLowerUTF8(accepted) == lowerName)
                return &ch;
        }
    }
    return nullptr;
}

// ════════════════════════════════════════════════════════════════════
// getRandomCharacter
// ════════════════════════════════════════════════════════════════════
const Character* CharacterDB::getRandomCharacter(std::mt19937& rng) const
{
    if (characters_.empty()) return nullptr;
    std::uniform_int_distribution<size_t> dist(0, characters_.size() - 1);
    return &characters_[dist(rng)];
}

// ════════════════════════════════════════════════════════════════════
// getDailyCharacter — deterministic index from UTC YYYYMMDD
// ════════════════════════════════════════════════════════════════════
const Character* CharacterDB::getDailyCharacter() const
{
    if (characters_.empty()) return nullptr;

    // Build a seed from the UTC calendar date: YYYYMMDD.
    // This keeps every client on the same daily, regardless of timezone.
    const std::time_t now = std::time(nullptr);
    std::tm utcTm{};
#if defined(_WIN32)
    gmtime_s(&utcTm, &now);
#else
    gmtime_r(&now, &utcTm);
#endif

    const uint64_t seed = static_cast<uint64_t>((utcTm.tm_year + 1900) * 10000
                                              + (utcTm.tm_mon + 1) * 100
                                              + utcTm.tm_mday);

    // Use a fixed 64-bit mixing function so web/native toolchains produce
    // identical daily indices for the same UTC date and data ordering.
    uint64_t x = seed + 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    x = x ^ (x >> 31);

    const size_t index = static_cast<size_t>(x % characters_.size());
    return &characters_[index];
}

// ════════════════════════════════════════════════════════════════════
// compareCharacters
// ════════════════════════════════════════════════════════════════════
GuessResult CharacterDB::compareCharacters(
    const Character& guessed, const Character& target)
{
    GuessResult result;
    result.guessed    = &guessed;
    result.genderMatch = compareField(guessed.gender,    target.gender);
    result.countryMatch = compareField(guessed.countryOfOrigin, target.countryOfOrigin);
    result.gameMatch  = compareField(guessed.game,       target.game);
    result.fateMatch  = compareField(guessed.fate,       target.fate);
    result.roleMatch  = compareField(guessed.role,       target.role);
    result.talentMatch = compareField(guessed.talentType, target.talentType);
    result.hairMatch  = compareField(guessed.hairColor,  target.hairColor);

    result.seasonDelta = target.seasonNumber - guessed.seasonNumber;

    result.isCorrect = (toLowerUTF8(guessed.name) == toLowerUTF8(target.name));

    return result;
}

// ════════════════════════════════════════════════════════════════════
// compareField — exact / partial / wrong
// ════════════════════════════════════════════════════════════════════
MatchResult CharacterDB::compareField(const std::string& guessed, const std::string& target)
{
    if (guessed.empty() || target.empty()) {
        // Both empty = match; one empty = wrong
        return (guessed.empty() && target.empty()) ? MatchResult::Exact : MatchResult::Wrong;
    }

    std::string lGuessed = toLowerUTF8(guessed);
    std::string lTarget  = toLowerUTF8(target);

    // Treat "x" as "none"
    if (lGuessed == "x") lGuessed.clear();
    if (lTarget  == "x") lTarget.clear();
    if (lGuessed.empty() && lTarget.empty()) return MatchResult::Exact;
    if (lGuessed.empty() || lTarget.empty()) return MatchResult::Wrong;

    if (lGuessed == lTarget)
        return MatchResult::Exact;

    // Partial: one contains the other (e.g. "Morderca" in "Morderca i ofiara")
    if (lTarget.find(lGuessed) != std::string::npos ||
        lGuessed.find(lTarget) != std::string::npos)
        return MatchResult::Partial;

    return MatchResult::Wrong;
}

// ════════════════════════════════════════════════════════════════════
// splitAcceptedNames — "Name1, Name2, Name3" → vector
// ════════════════════════════════════════════════════════════════════
std::vector<std::string> CharacterDB::splitAcceptedNames(const std::string& raw)
{
    std::vector<std::string> names;
    if (raw.empty()) return names;

    std::istringstream ss(raw);
    std::string token;
    while (std::getline(ss, token, ',')) {
        // Trim whitespace
        auto start = token.find_first_not_of(" \t\r\n");
        auto end   = token.find_last_not_of(" \t\r\n");
        if (start != std::string::npos)
            names.push_back(token.substr(start, end - start + 1));
    }
    return names;
}

// ════════════════════════════════════════════════════════════════════
// toLowerUTF8 — basic ASCII lower-casing (sufficient for Polish
// letters since we compare raw UTF-8 bytes; Polish diacritics are
// multi-byte and won't collide with ASCII upper/lower).
// ════════════════════════════════════════════════════════════════════
std::string CharacterDB::toLowerUTF8(const std::string& str)
{
    std::string out = str;
    for (auto& c : out) {
        if (static_cast<unsigned char>(c) < 128)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

} // namespace dangadle
