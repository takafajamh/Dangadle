// ─────────────────────────────────────────────────────────────────────
// CharacterJsonGenerator.cpp — convert the XLSX character source into JSON
// ─────────────────────────────────────────────────────────────────────
#include "Dangadle/Data/CharacterDB.hpp"
#include "Dangadle/Data/CharacterDBJSON.hpp"

#include <iostream>

int main(int argc, char* argv[])
{
    const std::string inputPath = (argc > 1) ? argv[1] : "assets/data.xlsx";
    const std::string outputPath = (argc > 2) ? argv[2] : "assets/characters.json";

    dangadle::CharacterDB characterDB;
    if (!characterDB.loadFromXlsx(inputPath)) {
        std::cerr << "Failed to load XLSX data from " << inputPath << '\n';
        return 1;
    }

    if (!dangadle::saveCharactersToJSON(characterDB, outputPath)) {
        std::cerr << "Failed to write JSON data to " << outputPath << '\n';
        return 2;
    }

    return 0;
}
