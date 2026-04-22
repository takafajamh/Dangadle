#pragma once

#include "Dangadle/States/IGameState.hpp"
#include "Dangadle/Data/CharacterDB.hpp"
#include "Dangadle/Core/Types.hpp"

#include <imgui.h>
#include <vector>
#include <string>
#include <random>
#include <cstring>

namespace dangadle {

/// The main gameplay state — input, autocomplete, guess rows, win/surrender.
class PlayState final : public IGameState {
public:
    PlayState(Application& app, GameMode mode);
    ~PlayState() override = default;

    void onEnter() override;
    void onExit()  override;
    void handleEvent(const SDL_Event& event) override;
    void update(float dt) override;
    void render() override;

private:
    // ── Game data ──
    GameMode         mode_;
    const Character* targetCharacter_ = nullptr;
    std::vector<GuessResult> guesses_;

    // ── Input state ──
    char inputBuffer_[256] = {};
    std::vector<const Character*> autocompleteResults_;
    int  selectedAutocompleteIndex_ = -1;
    bool showAutocomplete_          = false;
    bool focusInput_                = true;
    bool textInputActive_           = false;

    // ── Game flow ──
    bool  hasWon_        = false;
    bool  hasSurrendered_ = false;
    std::string errorMessage_;
    float errorTimer_    = 0.0f;
    std::string shareMessage_;
    float shareMessageTimer_ = 0.0f;

    // ── Optional helper UI ("I forgor") ──
    enum class CharacterHelperFilterMode {
        Player,
        Season,
    };
    bool showForgorHelper_ = false;
    bool showCharactersWindow_ = false;
    CharacterHelperFilterMode helperFilterMode_ = CharacterHelperFilterMode::Player;
    int selectedHelperPlayerIndex_ = 0;
    int selectedHelperSeasonIndex_ = 0;

    // ── RNG (for endless mode) ──
    std::mt19937 rng_;

    // ── Rendering helpers ──
    void selectTarget();
    void submitGuess();
    void updateAutocomplete();

    void renderInputSection();
    void renderAutocomplete();
    void renderCharactersHelperWindow();
    void renderGuessTable();
    void renderResultOverlay();
    void copyShareResultToClipboard();
    [[nodiscard]] std::string buildShareText() const;

    [[nodiscard]] static ImVec4 getMatchColor(MatchResult result);
    [[nodiscard]] static const char* matchToEmoji(MatchResult result);
    [[nodiscard]] static const char* getSeasonArrow(int delta);
};

} // namespace dangadle
