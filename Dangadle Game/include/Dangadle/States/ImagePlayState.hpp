#pragma once

#include "Dangadle/Core/Types.hpp"
#include "Dangadle/Data/CharacterDB.hpp"
#include "Dangadle/States/IGameState.hpp"

#include <imgui.h>

#include <SDL3/SDL.h>

#include <random>
#include <string>
#include <vector>

namespace dangadle {

struct ImageGuessEntry {
    std::string guessedName;
    bool isCorrect = false;
    const Character* guessedCharacter = nullptr;
};

/// Image-based gameplay state with simplified guess history.
class ImagePlayState final : public IGameState {
public:
    ImagePlayState(Application& app, GameMode mode);
    ~ImagePlayState() override = default;

    void onEnter() override;
    void onExit() override;
    void handleEvent(const SDL_Event& event) override;
    void update(float dt) override;
    void render() override;

private:
    GameMode mode_;
    std::mt19937 rng_;

    std::vector<const Character*> imageCandidates_;
    const Character* targetCharacter_ = nullptr;
    SDL_Texture* targetTexture_ = nullptr;

    std::vector<ImageGuessEntry> guesses_;

    char inputBuffer_[256] = {};
    std::vector<const Character*> autocompleteResults_;
    int selectedAutocompleteIndex_ = -1;
    bool showAutocomplete_ = false;
    bool focusInput_ = true;
    bool textInputActive_ = false;

    bool hasWon_ = false;
    bool roundFailed_ = false;
    std::string errorMessage_;
    float errorTimer_ = 0.0f;
    std::string shareMessage_;
    float shareMessageTimer_ = 0.0f;

    bool showForgorHelper_ = false;
    bool showCharactersWindow_ = false;

    enum class CharacterHelperFilterMode {
        Player,
        Season,
    };
    CharacterHelperFilterMode helperFilterMode_ = CharacterHelperFilterMode::Player;
    int selectedHelperPlayerIndex_ = 0;
    int selectedHelperSeasonIndex_ = 0;

    void clearRoundState();
    void clearTexture();

    void buildImageCandidatePool();
    [[nodiscard]] std::string imagePathForCharacter(const Character& character) const;
    [[nodiscard]] SDL_Texture* tryLoadCharacterTexture(const Character& character) const;
    [[nodiscard]] bool chooseDailyTarget();
    [[nodiscard]] bool chooseEndlessTarget();
    [[nodiscard]] bool setupTargetForRound();

    void updateAutocomplete();
    void submitGuess();

    void renderImageClue();
    void renderInputSection();
    void renderAutocomplete();
    void renderCharactersHelperWindow();
    void renderGuessHistory();
    void renderResultSection();

    void copyShareResultToClipboard();
    [[nodiscard]] std::string buildShareText() const;
    [[nodiscard]] std::string modeContextLabel() const;

    [[nodiscard]] uint64_t utcDateSeed() const;
};

} // namespace dangadle
