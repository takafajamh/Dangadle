// ─────────────────────────────────────────────────────────────────────
// PlayState.cpp — The core gameplay: input, autocomplete, guess rows
// ─────────────────────────────────────────────────────────────────────
#include "Dangadle/States/PlayState.hpp"
#include "Dangadle/Core/Application.hpp"

#include <imgui.h>
// #include <SDL3_mixer/SDL_mixer.h>  // Uncomment when adding game sounds

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <sstream>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

namespace dangadle {

// ════════════════════════════════════════════════════════════════════
// Construction
// ════════════════════════════════════════════════════════════════════
PlayState::PlayState(Application& app, GameMode mode)
    : IGameState(app)
    , mode_(mode)
    , rng_(std::random_device{}())
{
}

// ════════════════════════════════════════════════════════════════════
// Lifecycle
// ════════════════════════════════════════════════════════════════════
void PlayState::onEnter()
{
    SDL_Log("PlayState::onEnter (mode=%s)",
            mode_ == GameMode::Daily ? "Daily" : "Endless");

#ifdef __EMSCRIPTEN__
    EM_ASM({
        if (window.dangadleHideShareOverlay) {
            window.dangadleHideShareOverlay();
        }
    });
#endif

    std::memset(inputBuffer_, 0, sizeof(inputBuffer_));
    guesses_.clear();
    autocompleteResults_.clear();
    selectedAutocompleteIndex_ = -1;
    showAutocomplete_ = false;
    hasWon_ = false;
    hasSurrendered_ = false;
    errorMessage_.clear();
    errorTimer_ = 0.0f;
    shareMessage_.clear();
    shareMessageTimer_ = 0.0f;
    focusInput_ = true;
    textInputActive_ = false;
    showForgorHelper_ = false;
    showCharactersWindow_ = false;
    helperFilterMode_ = CharacterHelperFilterMode::Player;
    selectedHelperPlayerIndex_ = 0;
    selectedHelperSeasonIndex_ = 0;

    selectTarget();

    // ── Play game music (commented-out scaffold) ──
    // Mix_Music* bgm = Mix_LoadMUS("assets/Music/game.ogg");
    // if (bgm) Mix_PlayMusic(bgm, -1);
}

void PlayState::onExit()
{
    if (textInputActive_) {
        SDL_StopTextInput(app_.window());
        textInputActive_ = false;
    }

#ifdef __EMSCRIPTEN__
    EM_ASM({
        if (window.dangadleHideShareOverlay) {
            window.dangadleHideShareOverlay();
        }
    });
#endif

    SDL_Log("PlayState::onExit");
    // Mix_HaltMusic();
}

void PlayState::handleEvent(const SDL_Event& event)
{
    (void)event;
    // ImGui handles keyboard/mouse via its own backend
}

void PlayState::update(float dt)
{
    if (errorTimer_ > 0.0f) {
        errorTimer_ -= dt;
        if (errorTimer_ <= 0.0f)
            errorMessage_.clear();
    }

    if (shareMessageTimer_ > 0.0f) {
        shareMessageTimer_ -= dt;
        if (shareMessageTimer_ <= 0.0f)
            shareMessage_.clear();
    }
}

// ════════════════════════════════════════════════════════════════════
// selectTarget
// ════════════════════════════════════════════════════════════════════
void PlayState::selectTarget()
{
    auto& db = app_.characterDB();

    if (mode_ == GameMode::Daily) {
        targetCharacter_ = db.getDailyCharacter();
    } else {
        targetCharacter_ = db.getRandomCharacter(rng_);
    }

    if (targetCharacter_) {
        SDL_Log("Target character: %s (season %d)",
                targetCharacter_->name.c_str(),
                targetCharacter_->seasonNumber);
    }
}

// ════════════════════════════════════════════════════════════════════
// submitGuess
// ════════════════════════════════════════════════════════════════════
void PlayState::submitGuess()
{
    if (hasWon_ || hasSurrendered_ || !targetCharacter_) return;

    std::string input(inputBuffer_);

    // Trim
    auto s = input.find_first_not_of(" \t");
    auto e = input.find_last_not_of(" \t");
    if (s == std::string::npos) {
        // Empty input → pick topmost autocomplete if available
        if (!autocompleteResults_.empty()) {
            input = autocompleteResults_[0]->name;
        } else {
            return;
        }
    } else {
        input = input.substr(s, e - s + 1);
    }

    auto& db = app_.characterDB();

    // First try exact match
    const Character* found = db.findByName(input);

    // If no exact match, pick the topmost autocomplete result
    if (!found && !autocompleteResults_.empty()) {
        int idx = (selectedAutocompleteIndex_ >= 0)
                  ? selectedAutocompleteIndex_
                  : 0;
        found = autocompleteResults_[static_cast<size_t>(idx)];
    }

    if (!found) {
        errorMessage_ = "Character not found!";
        errorTimer_ = 2.5f;
        return;
    }

    // Check if already guessed
    for (const auto& prev : guesses_) {
        if (prev.guessed == found) {
            errorMessage_ = "Already guessed!";
            errorTimer_ = 2.0f;
            return;
        }
    }

    GuessResult result = CharacterDB::compareCharacters(*found, *targetCharacter_);
    guesses_.push_back(result);

    // Clear input
    std::memset(inputBuffer_, 0, sizeof(inputBuffer_));
    autocompleteResults_.clear();
    selectedAutocompleteIndex_ = -1;
    showAutocomplete_ = false;
    focusInput_ = true;

    if (result.isCorrect) {
        hasWon_ = true;
        SDL_Log("Correct! Guessed in %zu tries", guesses_.size());

#ifdef __EMSCRIPTEN__
        copyShareResultToClipboard();
#endif

        // ── Play win sound (commented-out scaffold) ──
        // Mix_Chunk* sfx = Mix_LoadWAV("assets/Sounds/win.wav");
        // if (sfx) Mix_PlayChannel(-1, sfx, 0);
    }
}

// ════════════════════════════════════════════════════════════════════
// updateAutocomplete
// ════════════════════════════════════════════════════════════════════
void PlayState::updateAutocomplete()
{
    std::string query(inputBuffer_);
    if (query.empty()) {
        autocompleteResults_.clear();
        showAutocomplete_ = false;
        selectedAutocompleteIndex_ = -1;
        return;
    }

    // Fetch a wider candidate set and filter out already-guessed characters.
    const int maxCandidates = static_cast<int>(app_.characterDB().characters().size());
    auto rawResults = app_.characterDB().getAutocomplete(query, maxCandidates);

    autocompleteResults_.clear();
    autocompleteResults_.reserve(rawResults.size());

    for (const Character* candidate : rawResults) {
        bool alreadyGuessed = false;
        for (const auto& prev : guesses_) {
            if (prev.guessed == candidate) {
                alreadyGuessed = true;
                break;
            }
        }

        if (!alreadyGuessed) {
            autocompleteResults_.push_back(candidate);
        }
    }

    showAutocomplete_ = !autocompleteResults_.empty();
    // Clamp selection
    if (selectedAutocompleteIndex_ >= static_cast<int>(autocompleteResults_.size()))
        selectedAutocompleteIndex_ = static_cast<int>(autocompleteResults_.size()) - 1;
}

// ════════════════════════════════════════════════════════════════════
// render  — main entry point for this state's UI
// ════════════════════════════════════════════════════════════════════
void PlayState::render()
{
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::Begin("##PlayState", nullptr,
        ImGuiWindowFlags_NoDecoration |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoBringToFrontOnFocus);

    const float winW = ImGui::GetWindowWidth();

    // ── Header ──
    {
        const char* modeLabel = (mode_ == GameMode::Daily) ? "Daily Challenge" : "Endless Mode";
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.70f, 0.55f, 0.90f, 1.0f));
        ImGui::SetWindowFontScale(1.4f);
        ImVec2 sz = ImGui::CalcTextSize(modeLabel);
        ImGui::SetCursorPosX((winW - sz.x) * 0.5f);
        ImGui::Text("%s", modeLabel);
        ImGui::SetWindowFontScale(1.0f);
        ImGui::PopStyleColor();
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
    }

    // ── Input section ──
    if (!hasWon_ && !hasSurrendered_) {
        renderInputSection();
        renderAutocomplete();
    }

    renderCharactersHelperWindow();

    // ── Error message ──
    if (!errorMessage_.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.3f, 0.3f, 1.0f));
        ImVec2 errSz = ImGui::CalcTextSize(errorMessage_.c_str());
        ImGui::SetCursorPosX((winW - errSz.x) * 0.5f);
        ImGui::Text("%s", errorMessage_.c_str());
        ImGui::PopStyleColor();
    }

    ImGui::Spacing();

    // ── Guess table ──
    renderGuessTable();

    // ── Win / surrender overlay ──
    renderResultOverlay();

    ImGui::End();
}

void PlayState::renderCharactersHelperWindow()
{
    if (!showForgorHelper_ || !showCharactersWindow_) {
        return;
    }

    const auto& allCharacters = app_.characterDB().characters();

    std::vector<std::string> players;
    std::vector<std::string> seasons;
    players.reserve(allCharacters.size());
    seasons.reserve(allCharacters.size());

    for (const auto& ch : allCharacters) {
        if (!ch.player.empty()) {
            players.push_back(ch.player);
        }
        if (!ch.game.empty()) {
            seasons.push_back(ch.game);
        }
    }

    std::sort(players.begin(), players.end());
    players.erase(std::unique(players.begin(), players.end()), players.end());
    std::sort(seasons.begin(), seasons.end());
    seasons.erase(std::unique(seasons.begin(), seasons.end()), seasons.end());

    if (selectedHelperPlayerIndex_ >= static_cast<int>(players.size())) {
        selectedHelperPlayerIndex_ = players.empty() ? 0 : static_cast<int>(players.size()) - 1;
    }
    if (selectedHelperSeasonIndex_ >= static_cast<int>(seasons.size())) {
        selectedHelperSeasonIndex_ = seasons.empty() ? 0 : static_cast<int>(seasons.size()) - 1;
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(
        ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
               viewport->WorkPos.y + 30.0f),
        ImGuiCond_Appearing,
        ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(560.0f, 360.0f), ImGuiCond_Appearing);

    bool isOpen = showCharactersWindow_;
    if (!ImGui::Begin("Characters", &isOpen,
                      ImGuiWindowFlags_NoCollapse |
                      ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::End();
        showCharactersWindow_ = isOpen;
        return;
    }
    showCharactersWindow_ = isOpen;

    ImGui::TextUnformatted("Pomoc: wybierz filtr Gracz albo Sezon.");
    ImGui::Spacing();

    int filterMode = (helperFilterMode_ == CharacterHelperFilterMode::Player) ? 0 : 1;
    if (ImGui::RadioButton("Gracz", &filterMode, 0)) {
        helperFilterMode_ = CharacterHelperFilterMode::Player;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("Sezon", &filterMode, 1)) {
        helperFilterMode_ = CharacterHelperFilterMode::Season;
    }

    ImGui::Spacing();

    bool hasFilterValue = false;
    if (helperFilterMode_ == CharacterHelperFilterMode::Player) {
        if (players.empty()) {
            ImGui::TextUnformatted("Brak danych graczy.");
        } else {
            const std::string& preview = players[static_cast<size_t>(selectedHelperPlayerIndex_)];
            if (ImGui::BeginCombo("Select gracz", preview.c_str())) {
                for (int i = 0; i < static_cast<int>(players.size()); ++i) {
                    const bool selected = (i == selectedHelperPlayerIndex_);
                    if (ImGui::Selectable(players[static_cast<size_t>(i)].c_str(), selected)) {
                        selectedHelperPlayerIndex_ = i;
                    }
                    if (selected) {
                        ImGui::SetItemDefaultFocus();
                    }
                }
                ImGui::EndCombo();
            }
            hasFilterValue = true;
        }
    } else {
        if (seasons.empty()) {
            ImGui::TextUnformatted("Brak danych sezonow.");
        } else {
            const std::string& preview = seasons[static_cast<size_t>(selectedHelperSeasonIndex_)];
            if (ImGui::BeginCombo("Select sezon", preview.c_str())) {
                for (int i = 0; i < static_cast<int>(seasons.size()); ++i) {
                    const bool selected = (i == selectedHelperSeasonIndex_);
                    const std::string& label = seasons[static_cast<size_t>(i)];
                    if (ImGui::Selectable(label.c_str(), selected)) {
                        selectedHelperSeasonIndex_ = i;
                    }
                    if (selected) {
                        ImGui::SetItemDefaultFocus();
                    }
                }
                ImGui::EndCombo();
            }
            hasFilterValue = true;
        }
    }

    ImGui::Spacing();

    if (ImGui::BeginTable("##CharactersHelperTable", 3,
                          ImGuiTableFlags_Borders |
                          ImGuiTableFlags_RowBg |
                          ImGuiTableFlags_SizingStretchProp |
                          ImGuiTableFlags_ScrollY,
                          ImVec2(0.0f, 220.0f))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Season", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Player", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();

        if (hasFilterValue) {
            const std::string selectedPlayer =
                (helperFilterMode_ == CharacterHelperFilterMode::Player && !players.empty())
                    ? players[static_cast<size_t>(selectedHelperPlayerIndex_)]
                    : std::string();
            const std::string selectedSeason =
                (helperFilterMode_ == CharacterHelperFilterMode::Season && !seasons.empty())
                    ? seasons[static_cast<size_t>(selectedHelperSeasonIndex_)]
                    : std::string();

            for (const auto& ch : allCharacters) {
                bool include = false;
                if (helperFilterMode_ == CharacterHelperFilterMode::Player) {
                    include = (ch.player == selectedPlayer);
                } else {
                    include = (ch.game == selectedSeason);
                }

                if (!include) {
                    continue;
                }

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(ch.name.c_str());
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(ch.game.c_str());
                ImGui::TableSetColumnIndex(2);
                ImGui::TextUnformatted(ch.player.c_str());
            }
        }

        ImGui::EndTable();
    }

    ImGui::Spacing();
    if (ImGui::Button("Back")) {
        showCharactersWindow_ = false;
    }

    ImGui::End();
}

// ════════════════════════════════════════════════════════════════════
// renderInputSection
// ════════════════════════════════════════════════════════════════════
void PlayState::renderInputSection()
{
    const float winW = ImGui::GetWindowWidth();
    const float inputW = std::min(winW * 0.6f, 500.0f);
    const float buttonW = 100.0f;
    const float totalW  = inputW + 10.0f + buttonW;

    ImGui::SetCursorPosX((winW - totalW) * 0.5f);

    ImGui::PushItemWidth(inputW);

    if (focusInput_) {
        ImGui::SetKeyboardFocusHere();
        focusInput_ = false;
    }

    // Detect text changes and Enter key
    bool textChanged = false;
    bool enterPressed = false;

    ImGuiInputTextFlags flags = ImGuiInputTextFlags_EnterReturnsTrue;
    if (ImGui::InputText("##guess_input", inputBuffer_, sizeof(inputBuffer_), flags)) {
        enterPressed = true;
    }

    // On web/mobile, explicitly toggling SDL text input improves virtual
    // keyboard behavior when the ImGui text field gains/loses focus.
    const bool inputIsActive = ImGui::IsItemActive();
    if (inputIsActive && !textInputActive_) {
        SDL_StartTextInput(app_.window());
        textInputActive_ = true;
    } else if (!inputIsActive && textInputActive_) {
        SDL_StopTextInput(app_.window());
        textInputActive_ = false;
    }

    if (ImGui::IsItemEdited()) {
        textChanged = true;
    }

    ImGui::PopItemWidth();

    ImGui::SameLine();

    // Submit button
    ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.25f, 0.55f, 0.30f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,  ImVec4(0.30f, 0.65f, 0.35f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,   ImVec4(0.35f, 0.70f, 0.40f, 1.0f));
    if (ImGui::Button("Submit", ImVec2(buttonW, 0)) || enterPressed) {
        submitGuess();
    }
    ImGui::PopStyleColor(3);

    ImGui::SameLine();
    if (ImGui::Checkbox("I forgor", &showForgorHelper_)) {
        if (!showForgorHelper_) {
            showCharactersWindow_ = false;
        }
    }

    if (showForgorHelper_) {
        ImGui::SameLine();
        if (ImGui::Button("Characters")) {
            showCharactersWindow_ = true;
        }
    }

    // Surrender button (endless only)
    if (mode_ == GameMode::Endless) {
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.55f, 0.20f, 0.20f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,  ImVec4(0.65f, 0.25f, 0.25f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,   ImVec4(0.70f, 0.30f, 0.30f, 1.0f));
        if (ImGui::Button("Surrender")) {
            hasSurrendered_ = true;
            // Mix_Chunk* sfx = Mix_LoadWAV("assets/Sounds/surrender.wav");
            // if (sfx) Mix_PlayChannel(-1, sfx, 0);
        }
        ImGui::PopStyleColor(3);
    }

    // Update autocomplete on text change
    if (textChanged) {
        updateAutocomplete();
    }

    // Handle keyboard navigation in autocomplete while input is active
    if (showAutocomplete_ && ImGui::IsItemActive()) {
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) {
            selectedAutocompleteIndex_++;
            if (selectedAutocompleteIndex_ >= static_cast<int>(autocompleteResults_.size()))
                selectedAutocompleteIndex_ = 0;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) {
            selectedAutocompleteIndex_--;
            if (selectedAutocompleteIndex_ < 0)
                selectedAutocompleteIndex_ = static_cast<int>(autocompleteResults_.size()) - 1;
        }
    }
}

// ════════════════════════════════════════════════════════════════════
// renderAutocomplete
// ════════════════════════════════════════════════════════════════════
void PlayState::renderAutocomplete()
{
    if (!showAutocomplete_ || autocompleteResults_.empty()) return;

    const float winW = ImGui::GetWindowWidth();
    const float listW = std::min(winW * 0.6f, 500.0f);
    const float listMaxH = 220.0f;

    ImGui::SetCursorPosX((winW - listW) * 0.5f);

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.12f, 0.12f, 0.18f, 0.98f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);

    float itemH = ImGui::GetTextLineHeightWithSpacing();
    float listH = std::min(listMaxH,
                           itemH * static_cast<float>(autocompleteResults_.size()) + 8.0f);

    if (ImGui::BeginChild("##autocomplete", ImVec2(listW, listH), ImGuiChildFlags_Borders)) {
        for (int i = 0; i < static_cast<int>(autocompleteResults_.size()); ++i) {
            bool isSelected = (i == selectedAutocompleteIndex_);

            if (isSelected) {
                ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.30f, 0.30f, 0.50f, 1.0f));
            }

            if (ImGui::Selectable(autocompleteResults_[i]->name.c_str(), isSelected)) {
                // Copy selected name to input
                std::strncpy(inputBuffer_,
                             autocompleteResults_[i]->name.c_str(),
                             sizeof(inputBuffer_) - 1);
                inputBuffer_[sizeof(inputBuffer_) - 1] = '\0';
                showAutocomplete_ = false;
                focusInput_ = true;
            }

            if (isSelected) {
                ImGui::PopStyleColor();
                ImGui::SetItemDefaultFocus();
            }
        }
    }
    ImGui::EndChild();

    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

// ════════════════════════════════════════════════════════════════════
// renderGuessTable
// ════════════════════════════════════════════════════════════════════
void PlayState::renderGuessTable()
{
    // Column headers from the requirements
    const int numCols = 9;
    ImGuiTableFlags tableFlags =
        ImGuiTableFlags_Borders |
        ImGuiTableFlags_RowBg |
        ImGuiTableFlags_SizingStretchProp |
        ImGuiTableFlags_ScrollY;

    float availH = ImGui::GetContentRegionAvail().y;
    float tableH = std::clamp(availH * 0.45f, 180.0f, 300.0f);

    if (ImGui::BeginTable("##GuessTable", numCols, tableFlags, ImVec2(0, tableH))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("#",            ImGuiTableColumnFlags_WidthFixed, 40.0f);
        ImGui::TableSetupColumn("Postac",       ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Plec",         ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Kraj pochodzenia", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Gra",          ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Los",          ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Rola",         ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Typ Talentu",  ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Kolor Wlosow", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();

        if (guesses_.empty()) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::Text("-");
            ImGui::TableSetColumnIndex(1);
            ImGui::Text("No guesses yet");
            ImGui::EndTable();
            return;
        }

        // Display guesses newest-first (latest at top)
        for (int i = static_cast<int>(guesses_.size()) - 1; i >= 0; --i) {
            const auto& g = guesses_[static_cast<size_t>(i)];
            if (!g.guessed) continue;

            ImGui::TableNextRow();

            // ── # ──
            ImGui::TableNextColumn();
            if (g.isCorrect) {
                ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg,
                    ImGui::GetColorU32(ImVec4(0.15f, 0.60f, 0.15f, 0.5f)));
            }
            ImGui::Text("%d", i + 1);

            // ── Name ──
            ImGui::TableNextColumn();
            if (g.isCorrect) {
                ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg,
                    ImGui::GetColorU32(ImVec4(0.15f, 0.60f, 0.15f, 0.5f)));
            }
            ImGui::Text("%s", g.guessed->name.c_str());

            // ── Plec (Gender) ──
            ImGui::TableNextColumn();
            ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg,
                ImGui::GetColorU32(getMatchColor(g.genderMatch)));
            ImGui::Text("%s", g.guessed->gender.c_str());

            // ── Kraj pochodzenia (Country) ──
            ImGui::TableNextColumn();
            ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg,
                ImGui::GetColorU32(getMatchColor(g.countryMatch)));
            ImGui::Text("%s", g.guessed->countryOfOrigin.c_str());

            // ── Gra (Game) + Season Arrow ──
            ImGui::TableNextColumn();
            ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg,
                ImGui::GetColorU32(getMatchColor(g.gameMatch)));
            ImGui::Text("%s %s", g.guessed->game.c_str(), getSeasonArrow(g.seasonDelta));

            // ── Los (Fate) ──
            ImGui::TableNextColumn();
            ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg,
                ImGui::GetColorU32(getMatchColor(g.fateMatch)));
            ImGui::Text("%s", g.guessed->fate.c_str());

            // ── Rola (Role) ──
            ImGui::TableNextColumn();
            ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg,
                ImGui::GetColorU32(getMatchColor(g.roleMatch)));
            ImGui::Text("%s", g.guessed->role.c_str());

            // ── Typ Talentu (Talent Type) ──
            ImGui::TableNextColumn();
            ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg,
                ImGui::GetColorU32(getMatchColor(g.talentMatch)));
            ImGui::Text("%s", g.guessed->talentType.c_str());

            // ── Kolor Włosów (Hair Color) ──
            ImGui::TableNextColumn();
            ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg,
                ImGui::GetColorU32(getMatchColor(g.hairMatch)));
            ImGui::Text("%s", g.guessed->hairColor.c_str());
        }

        ImGui::EndTable();
    }
}

// ════════════════════════════════════════════════════════════════════
// renderResultOverlay — win / surrender / next game
// ════════════════════════════════════════════════════════════════════
void PlayState::renderResultOverlay()
{
    if (!hasWon_ && !hasSurrendered_) return;

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    const float winW = ImGui::GetWindowWidth();

    if (hasWon_) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.20f, 0.90f, 0.30f, 1.0f));
        ImGui::SetWindowFontScale(1.6f);
        const char* msg = "Correct!";
        ImVec2 sz = ImGui::CalcTextSize(msg);
        ImGui::SetCursorPosX((winW - sz.x) * 0.5f);
        ImGui::Text("%s", msg);
        ImGui::SetWindowFontScale(1.0f);
        ImGui::PopStyleColor();

        // Show how many guesses it took
        char buf[64];
        std::snprintf(buf, sizeof(buf), "You got it in %zu guess%s!",
                      guesses_.size(), guesses_.size() == 1 ? "" : "es");
        ImVec2 gSz = ImGui::CalcTextSize(buf);
        ImGui::SetCursorPosX((winW - gSz.x) * 0.5f);
        ImGui::Text("%s", buf);
    }

    if (hasSurrendered_ && targetCharacter_) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.6f, 0.2f, 1.0f));
        ImGui::SetWindowFontScale(1.3f);
        char reveal[256];
        std::snprintf(reveal, sizeof(reveal), "The character was: %s",
                      targetCharacter_->name.c_str());
        ImVec2 sz = ImGui::CalcTextSize(reveal);
        ImGui::SetCursorPosX((winW - sz.x) * 0.5f);
        ImGui::Text("%s", reveal);
        ImGui::SetWindowFontScale(1.0f);
        ImGui::PopStyleColor();
    }

    ImGui::Spacing();

    // Buttons
    const float buttonW = 170.0f;
    const float buttonH = 40.0f;
    const float spacing = 10.0f;

    const bool showShare = hasWon_;
    const bool showShareButton = showShare;
    const int buttonCount =
        ((mode_ == GameMode::Endless) ? 1 : 0) +
        (showShareButton ? 1 : 0) +
        1; // Main Menu
    float bx = (winW - buttonCount * buttonW - (buttonCount - 1) * spacing) * 0.5f;
    ImGui::SetCursorPosX(bx);

    if (mode_ == GameMode::Endless) {
        // Next game
        ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.10f, 0.45f, 0.50f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,  ImVec4(0.15f, 0.55f, 0.60f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,   ImVec4(0.20f, 0.60f, 0.65f, 1.0f));
        if (ImGui::Button("Next Game", ImVec2(buttonW, buttonH))) {
            onEnter(); // Reset and pick new character
        }
        ImGui::PopStyleColor(3);
        ImGui::SameLine(0.0f, spacing);
    }

    if (showShareButton) {
        ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.20f, 0.35f, 0.75f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,  ImVec4(0.25f, 0.45f, 0.85f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,   ImVec4(0.30f, 0.50f, 0.90f, 1.0f));
        if (ImGui::Button("Share", ImVec2(buttonW, buttonH))) {
            copyShareResultToClipboard();
        }
        ImGui::PopStyleColor(3);
        ImGui::SameLine(0.0f, spacing);
    }

    // Back to menu
    ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.35f, 0.20f, 0.55f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,  ImVec4(0.45f, 0.30f, 0.65f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,   ImVec4(0.50f, 0.35f, 0.70f, 1.0f));
    if (ImGui::Button("Main Menu", ImVec2(buttonW, buttonH))) {
        app_.changeState(StateType::MainMenu);
    }
    ImGui::PopStyleColor(3);

    if (!shareMessage_.empty()) {
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.85f, 1.0f, 1.0f));
        ImVec2 msgSz = ImGui::CalcTextSize(shareMessage_.c_str());
        ImGui::SetCursorPosX((winW - msgSz.x) * 0.5f);
        ImGui::TextUnformatted(shareMessage_.c_str());
        ImGui::PopStyleColor();
    }
}

void PlayState::copyShareResultToClipboard()
{
    const std::string shareText = buildShareText();
#ifdef __EMSCRIPTEN__
    EM_ASM({
        if (window.dangadleShowShareOverlay) {
            window.dangadleShowShareOverlay(UTF8ToString($0));
        }
    }, shareText.c_str());
    shareMessage_ = "Share text opened. Copy it from the box.";
#else
    if (SDL_SetClipboardText(shareText.c_str())) {
        shareMessage_ = "Copied! Paste it on Discord.";
    } else {
        shareMessage_ = "Failed to copy result.";
    }
#endif
    shareMessageTimer_ = 3.0f;
}

std::string PlayState::buildShareText() const
{
    std::string modeLabel;
    if (mode_ == GameMode::Daily) {
        std::time_t now = std::time(nullptr);
        std::tm utcTm{};
#if defined(_WIN32)
        gmtime_s(&utcTm, &now);
#else
        gmtime_r(&now, &utcTm);
#endif
        char dateBuffer[16] = {};
        std::strftime(dateBuffer, sizeof(dateBuffer), "%Y-%m-%d", &utcTm);
        modeLabel = dateBuffer;
    } else {
        modeLabel = "endless";
    }

    std::ostringstream out;
    out << "Dangadle " << modeLabel 
        << ", \nnumber of tries " << guesses_.size()
        << ", \nlink: https://shadow-kitsune.itch.io/dangadle-v2\n";

    // Emoji rows are ordered oldest-to-newest, matching play order.
    for (const auto& guess : guesses_) {
        out << matchToEmoji(guess.genderMatch)
            << matchToEmoji(guess.countryMatch)
            << matchToEmoji(guess.gameMatch)
            << matchToEmoji(guess.fateMatch)
            << matchToEmoji(guess.roleMatch)
            << matchToEmoji(guess.talentMatch)
            << matchToEmoji(guess.hairMatch)
            << '\n';
    }

    return out.str();
}

// ════════════════════════════════════════════════════════════════════
// Helpers
// ════════════════════════════════════════════════════════════════════
ImVec4 PlayState::getMatchColor(MatchResult result)
{
    switch (result) {
        case MatchResult::Exact:   return ImVec4(0.15f, 0.55f, 0.15f, 0.70f); // Green
        case MatchResult::Partial: return ImVec4(0.70f, 0.60f, 0.10f, 0.70f); // Yellow
        case MatchResult::Wrong:   return ImVec4(0.60f, 0.15f, 0.15f, 0.70f); // Red
    }
    return ImVec4(0.3f, 0.3f, 0.3f, 0.7f);
}

const char* PlayState::matchToEmoji(MatchResult result)
{
    switch (result) {
        case MatchResult::Exact:   return "🟩";
        case MatchResult::Partial: return "🟨";
        case MatchResult::Wrong:   return "🟥";
    }
    return "⬛";
}

const char* PlayState::getSeasonArrow(int delta)
{
    if (delta > 0) return "^";   // Target season is higher
    if (delta < 0) return "v";   // Target season is lower
    return "";                        // Same season
}

} // namespace dangadle
