#include "Dangadle/States/ImagePlayState.hpp"

#include "Dangadle/Core/Application.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <numeric>
#include <sstream>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

namespace dangadle {

namespace {

std::string toLowerAscii(std::string value)
{
    for (char& ch : value) {
        if (static_cast<unsigned char>(ch) < 128) {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
    }
    return value;
}

} // namespace

ImagePlayState::ImagePlayState(Application& app, GameMode mode)
    : IGameState(app)
    , mode_(mode)
    , rng_(std::random_device{}())
{
}

void ImagePlayState::onEnter()
{
    SDL_Log("ImagePlayState::onEnter (mode=%s)", mode_ == GameMode::Daily ? "Daily" : "Endless");

#ifdef __EMSCRIPTEN__
    EM_ASM({
        if (window.dangadleHideShareOverlay) {
            window.dangadleHideShareOverlay();
        }
    });
#endif

    clearRoundState();
    buildImageCandidatePool();

    if (imageCandidates_.empty()) {
        roundFailed_ = true;
        errorMessage_ = "No image candidates found in assets/GPX/chars.";
        return;
    }

    if (!setupTargetForRound()) {
        roundFailed_ = true;
    }
}

void ImagePlayState::onExit()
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

    clearTexture();
    SDL_Log("ImagePlayState::onExit");
}

void ImagePlayState::handleEvent(const SDL_Event& event)
{
    (void)event;
}

void ImagePlayState::update(float dt)
{
    if (errorTimer_ > 0.0f) {
        errorTimer_ -= dt;
        if (errorTimer_ <= 0.0f) {
            errorMessage_.clear();
        }
    }

    if (shareMessageTimer_ > 0.0f) {
        shareMessageTimer_ -= dt;
        if (shareMessageTimer_ <= 0.0f) {
            shareMessage_.clear();
        }
    }
}

void ImagePlayState::render()
{
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::Begin("##ImagePlayState", nullptr,
                 ImGuiWindowFlags_NoDecoration |
                     ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);

    const float winW = ImGui::GetWindowWidth();

    const char* modeLabel = (mode_ == GameMode::Daily) ? "Daily Image" : "Endless Image";
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.85f, 0.76f, 0.45f, 1.0f));
    ImGui::SetWindowFontScale(1.35f);
    ImVec2 modeSize = ImGui::CalcTextSize(modeLabel);
    ImGui::SetCursorPosX((winW - modeSize.x) * 0.5f);
    ImGui::TextUnformatted(modeLabel);
    ImGui::SetWindowFontScale(1.0f);
    ImGui::PopStyleColor();

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    renderImageClue();
    ImGui::Spacing();

    if (!hasWon_ && !roundFailed_) {
        renderInputSection();
        renderAutocomplete();
    }

    renderCharactersHelperWindow();

    if (!errorMessage_.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.35f, 0.35f, 1.0f));
        ImVec2 errSz = ImGui::CalcTextSize(errorMessage_.c_str());
        ImGui::SetCursorPosX((winW - errSz.x) * 0.5f);
        ImGui::TextUnformatted(errorMessage_.c_str());
        ImGui::PopStyleColor();
    }

    ImGui::Spacing();
    renderGuessHistory();
    renderResultSection();

    ImGui::End();
}

void ImagePlayState::clearRoundState()
{
    clearTexture();

    targetCharacter_ = nullptr;
    guesses_.clear();
    autocompleteResults_.clear();
    selectedAutocompleteIndex_ = -1;
    showAutocomplete_ = false;
    std::memset(inputBuffer_, 0, sizeof(inputBuffer_));
    focusInput_ = true;
    hasWon_ = false;
    roundFailed_ = false;
    errorMessage_.clear();
    errorTimer_ = 0.0f;
    shareMessage_.clear();
    shareMessageTimer_ = 0.0f;
    showForgorHelper_ = false;
    showCharactersWindow_ = false;
    helperFilterMode_ = CharacterHelperFilterMode::Player;
    selectedHelperPlayerIndex_ = 0;
    selectedHelperSeasonIndex_ = 0;

    if (textInputActive_) {
        SDL_StopTextInput(app_.window());
        textInputActive_ = false;
    }
}

void ImagePlayState::clearTexture()
{
    if (targetTexture_) {
        SDL_DestroyTexture(targetTexture_);
        targetTexture_ = nullptr;
    }
}

void ImagePlayState::buildImageCandidatePool()
{
    imageCandidates_.clear();

    const auto& characters = app_.characterDB().characters();
    imageCandidates_.reserve(characters.size());

    for (const auto& character : characters) {
        const std::string path = imagePathForCharacter(character);
        if (!path.empty() && std::filesystem::exists(path)) {
            imageCandidates_.push_back(&character);
        }
    }

    SDL_Log("Image mode candidates: %zu", imageCandidates_.size());
}

std::string ImagePlayState::imagePathForCharacter(const Character& character) const
{
    if (character.number <= 0) {
        return {};
    }

    const std::array<std::string, 4> candidates = {
        "assets/GPX/chars/" + std::to_string(character.number) + ".png",
        "assets/GPX/chars/" + std::to_string(character.number) + ".PNG",
        "../assets/GPX/chars/" + std::to_string(character.number) + ".png",
        "../assets/GPX/chars/" + std::to_string(character.number) + ".PNG",
    };

    for (const auto& candidate : candidates) {
        if (std::filesystem::exists(candidate)) {
            return candidate;
        }
    }

    return {};
}

SDL_Texture* ImagePlayState::tryLoadCharacterTexture(const Character& character) const
{
    const std::string imagePath = imagePathForCharacter(character);
    if (imagePath.empty()) {
        return nullptr;
    }

    SDL_Surface* surface = SDL_LoadPNG(imagePath.c_str());
    if (!surface) {
        SDL_Log("Failed to load image surface: %s", imagePath.c_str());
        return nullptr;
    }

    SDL_Texture* texture = SDL_CreateTextureFromSurface(app_.renderer(), surface);
    SDL_DestroySurface(surface);

    if (!texture) {
        SDL_Log("Failed to create texture for image: %s", imagePath.c_str());
        return nullptr;
    }

    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);
    return texture;
}

bool ImagePlayState::chooseDailyTarget()
{
    if (imageCandidates_.empty()) {
        return false;
    }

    const uint64_t seed = utcDateSeed();

    uint64_t x = seed + 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    x = x ^ (x >> 31);

    const size_t index = static_cast<size_t>(x % imageCandidates_.size());
    targetCharacter_ = imageCandidates_[index];

    targetTexture_ = tryLoadCharacterTexture(*targetCharacter_);
    if (!targetTexture_) {
        targetCharacter_ = nullptr;
        errorMessage_ = "Daily Image failed to load target image.";
        return false;
    }

    return true;
}

bool ImagePlayState::chooseEndlessTarget()
{
    if (imageCandidates_.empty()) {
        return false;
    }

    std::vector<size_t> indices(imageCandidates_.size());
    std::iota(indices.begin(), indices.end(), 0);
    std::shuffle(indices.begin(), indices.end(), rng_);

    for (const size_t idx : indices) {
        const Character* candidate = imageCandidates_[idx];
        if (!candidate) {
            continue;
        }

        SDL_Texture* texture = tryLoadCharacterTexture(*candidate);
        if (!texture) {
            continue;
        }

        targetCharacter_ = candidate;
        targetTexture_ = texture;
        return true;
    }

    errorMessage_ = "Endless Image failed to load any candidate image.";
    targetCharacter_ = nullptr;
    return false;
}

bool ImagePlayState::setupTargetForRound()
{
    clearTexture();
    targetCharacter_ = nullptr;

    if (mode_ == GameMode::Daily) {
        return chooseDailyTarget();
    }

    return chooseEndlessTarget();
}

void ImagePlayState::updateAutocomplete()
{
    std::string query(inputBuffer_);
    if (query.empty()) {
        autocompleteResults_.clear();
        showAutocomplete_ = false;
        selectedAutocompleteIndex_ = -1;
        return;
    }

    const int maxCandidates = static_cast<int>(app_.characterDB().characters().size());
    auto rawResults = app_.characterDB().getAutocomplete(query, maxCandidates);

    autocompleteResults_.clear();
    autocompleteResults_.reserve(rawResults.size());

    for (const Character* candidate : rawResults) {
        bool alreadyGuessed = false;
        for (const auto& guess : guesses_) {
            if (guess.guessedCharacter == candidate) {
                alreadyGuessed = true;
                break;
            }
        }

        if (!alreadyGuessed) {
            autocompleteResults_.push_back(candidate);
        }
    }

    showAutocomplete_ = !autocompleteResults_.empty();
    if (selectedAutocompleteIndex_ >= static_cast<int>(autocompleteResults_.size())) {
        selectedAutocompleteIndex_ = static_cast<int>(autocompleteResults_.size()) - 1;
    }
}

void ImagePlayState::submitGuess()
{
    if (hasWon_ || roundFailed_ || !targetCharacter_) {
        return;
    }

    std::string input(inputBuffer_);
    const auto start = input.find_first_not_of(" \t");
    const auto end = input.find_last_not_of(" \t");

    if (start == std::string::npos) {
        if (!autocompleteResults_.empty()) {
            input = autocompleteResults_[0]->name;
        } else {
            return;
        }
    } else {
        input = input.substr(start, end - start + 1);
    }

    const Character* found = app_.characterDB().findByName(input);
    if (!found && !autocompleteResults_.empty()) {
        const int idx = (selectedAutocompleteIndex_ >= 0) ? selectedAutocompleteIndex_ : 0;
        found = autocompleteResults_[static_cast<size_t>(idx)];
    }

    if (!found) {
        errorMessage_ = "Character not found!";
        errorTimer_ = 2.5f;
        return;
    }

    for (const auto& guess : guesses_) {
        if (guess.guessedCharacter == found) {
            errorMessage_ = "Already guessed!";
            errorTimer_ = 2.0f;
            return;
        }
    }

    const bool isCorrect = toLowerAscii(found->name) == toLowerAscii(targetCharacter_->name);
    guesses_.push_back(ImageGuessEntry{found->name, isCorrect, found});

    std::memset(inputBuffer_, 0, sizeof(inputBuffer_));
    autocompleteResults_.clear();
    selectedAutocompleteIndex_ = -1;
    showAutocomplete_ = false;
    focusInput_ = true;

    if (isCorrect) {
        hasWon_ = true;
#ifdef __EMSCRIPTEN__
        copyShareResultToClipboard();
#endif
    }
}

void ImagePlayState::renderImageClue()
{
    const float contentW = ImGui::GetWindowWidth();
    const float maxW = std::min(contentW * 0.80f, 520.0f);
    const float maxH = 300.0f;

    if (!targetTexture_) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.85f, 0.35f, 0.35f, 1.0f));
        ImVec2 txtSz = ImGui::CalcTextSize("Image unavailable");
        ImGui::SetCursorPosX((contentW - txtSz.x) * 0.5f);
        ImGui::TextUnformatted("Image unavailable");
        ImGui::PopStyleColor();
        return;
    }

    float texW = 1.0f;
    float texH = 1.0f;
    if (!SDL_GetTextureSize(targetTexture_, &texW, &texH) || texW <= 0.0f || texH <= 0.0f) {
        texW = maxW;
        texH = maxH;
    }

    const float scale = std::min(maxW / texW, maxH / texH);
    const ImVec2 drawSize(texW * scale, texH * scale);

    ImGui::SetCursorPosX((contentW - drawSize.x) * 0.5f);
    ImGui::Image(reinterpret_cast<ImTextureID>(targetTexture_), drawSize);
}

void ImagePlayState::renderInputSection()
{
    const float winW = ImGui::GetWindowWidth();
    const float inputW = std::min(winW * 0.60f, 500.0f);
    const float buttonW = 100.0f;
    const float totalW = inputW + 10.0f + buttonW;

    ImGui::SetCursorPosX((winW - totalW) * 0.5f);
    ImGui::PushItemWidth(inputW);

    if (focusInput_) {
        ImGui::SetKeyboardFocusHere();
        focusInput_ = false;
    }

    bool textChanged = false;
    bool enterPressed = false;

    if (ImGui::InputText("##image_guess_input", inputBuffer_, sizeof(inputBuffer_), ImGuiInputTextFlags_EnterReturnsTrue)) {
        enterPressed = true;
    }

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
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.25f, 0.55f, 0.30f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.30f, 0.65f, 0.35f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.35f, 0.70f, 0.40f, 1.0f));
    if (ImGui::Button("Submit", ImVec2(buttonW, 0.0f)) || enterPressed) {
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

    if (textChanged) {
        updateAutocomplete();
    }

    if (showAutocomplete_ && ImGui::IsItemActive()) {
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) {
            selectedAutocompleteIndex_++;
            if (selectedAutocompleteIndex_ >= static_cast<int>(autocompleteResults_.size())) {
                selectedAutocompleteIndex_ = 0;
            }
        }
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) {
            selectedAutocompleteIndex_--;
            if (selectedAutocompleteIndex_ < 0) {
                selectedAutocompleteIndex_ = static_cast<int>(autocompleteResults_.size()) - 1;
            }
        }
    }
}

void ImagePlayState::renderCharactersHelperWindow()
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

void ImagePlayState::renderAutocomplete()
{
    if (!showAutocomplete_ || autocompleteResults_.empty()) {
        return;
    }

    const float winW = ImGui::GetWindowWidth();
    const float listW = std::min(winW * 0.60f, 500.0f);
    const float listMaxH = 220.0f;

    ImGui::SetCursorPosX((winW - listW) * 0.5f);

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.12f, 0.12f, 0.18f, 0.98f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);

    const float itemH = ImGui::GetTextLineHeightWithSpacing();
    const float listH = std::min(listMaxH, itemH * static_cast<float>(autocompleteResults_.size()) + 8.0f);

    if (ImGui::BeginChild("##image_autocomplete", ImVec2(listW, listH), ImGuiChildFlags_Borders)) {
        for (int i = 0; i < static_cast<int>(autocompleteResults_.size()); ++i) {
            const bool isSelected = (i == selectedAutocompleteIndex_);
            if (isSelected) {
                ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.30f, 0.30f, 0.50f, 1.0f));
            }

            if (ImGui::Selectable(autocompleteResults_[i]->name.c_str(), isSelected)) {
                std::strncpy(inputBuffer_, autocompleteResults_[i]->name.c_str(), sizeof(inputBuffer_) - 1);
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

void ImagePlayState::renderGuessHistory()
{
    ImGuiTableFlags tableFlags =
        ImGuiTableFlags_Borders |
        ImGuiTableFlags_RowBg |
        ImGuiTableFlags_SizingStretchProp |
        ImGuiTableFlags_ScrollY;

    const float availH = ImGui::GetContentRegionAvail().y;
    const float tableH = std::clamp(availH * 0.45f, 160.0f, 320.0f);

    if (!ImGui::BeginTable("##ImageGuessTable", 2, tableFlags, ImVec2(0.0f, tableH))) {
        return;
    }

    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed, 50.0f);
    ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableHeadersRow();

    if (guesses_.empty()) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::TextUnformatted("-");
        ImGui::TableSetColumnIndex(1);
        ImGui::TextUnformatted("No guesses yet");
        ImGui::EndTable();
        return;
    }

    for (int i = static_cast<int>(guesses_.size()) - 1; i >= 0; --i) {
        const auto& guess = guesses_[static_cast<size_t>(i)];
        const ImU32 rowColor = guess.isCorrect
                                   ? ImGui::GetColorU32(ImVec4(0.15f, 0.60f, 0.15f, 0.60f))
                                   : ImGui::GetColorU32(ImVec4(0.60f, 0.15f, 0.15f, 0.60f));

        ImGui::TableNextRow();

        ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, rowColor);
        ImGui::TableSetColumnIndex(0);
        ImGui::Text("%d", i + 1);

        ImGui::TableSetColumnIndex(1);
        ImGui::TextUnformatted(guess.guessedName.c_str());
    }

    ImGui::EndTable();
}

void ImagePlayState::renderResultSection()
{
    if (!hasWon_ && !roundFailed_) {
        return;
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    const float winW = ImGui::GetWindowWidth();

    if (hasWon_) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.20f, 0.90f, 0.30f, 1.0f));
        ImGui::SetWindowFontScale(1.5f);
        const char* msg = "Correct!";
        ImVec2 msgSize = ImGui::CalcTextSize(msg);
        ImGui::SetCursorPosX((winW - msgSize.x) * 0.5f);
        ImGui::TextUnformatted(msg);
        ImGui::SetWindowFontScale(1.0f);
        ImGui::PopStyleColor();
    }

    const float buttonW = 170.0f;
    const float buttonH = 40.0f;
    const float spacing = 10.0f;

    const bool showShareButton = hasWon_;
    const bool showNextGame = hasWon_ && mode_ == GameMode::Endless;

    int buttonCount = 1;
    if (showShareButton) {
        ++buttonCount;
    }
    if (showNextGame) {
        ++buttonCount;
    }

    float startX = (winW - buttonCount * buttonW - (buttonCount - 1) * spacing) * 0.5f;
    ImGui::SetCursorPosX(startX);

    if (showNextGame) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.10f, 0.45f, 0.50f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.15f, 0.55f, 0.60f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.20f, 0.60f, 0.65f, 1.0f));
        if (ImGui::Button("Next Game", ImVec2(buttonW, buttonH))) {
            clearRoundState();
            if (!setupTargetForRound()) {
                roundFailed_ = true;
            }
        }
        ImGui::PopStyleColor(3);
        ImGui::SameLine(0.0f, spacing);
    }

    if (showShareButton) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.35f, 0.75f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.25f, 0.45f, 0.85f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.30f, 0.50f, 0.90f, 1.0f));
        if (ImGui::Button("Share", ImVec2(buttonW, buttonH))) {
            copyShareResultToClipboard();
        }
        ImGui::PopStyleColor(3);
        ImGui::SameLine(0.0f, spacing);
    }

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.35f, 0.20f, 0.55f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.45f, 0.30f, 0.65f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.50f, 0.35f, 0.70f, 1.0f));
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

void ImagePlayState::copyShareResultToClipboard()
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

std::string ImagePlayState::buildShareText() const
{
    std::ostringstream out;
    out << "Dangadle " << modeContextLabel() << " image,\n"
        << "Guessed character in " << guesses_.size() << " tries!\n"
        << "link: https://shadow-kitsune.itch.io/dangadle-v2\n";
    return out.str();
}

std::string ImagePlayState::modeContextLabel() const
{
    if (mode_ == GameMode::Endless) {
        return "endless";
    }

    std::time_t now = std::time(nullptr);
    std::tm utcTm{};
#if defined(_WIN32)
    gmtime_s(&utcTm, &now);
#else
    gmtime_r(&now, &utcTm);
#endif

    char dateBuffer[16] = {};
    std::strftime(dateBuffer, sizeof(dateBuffer), "%Y-%m-%d", &utcTm);
    return dateBuffer;
}

uint64_t ImagePlayState::utcDateSeed() const
{
    const std::time_t now = std::time(nullptr);
    std::tm utcTm{};
#if defined(_WIN32)
    gmtime_s(&utcTm, &now);
#else
    gmtime_r(&now, &utcTm);
#endif

    return static_cast<uint64_t>((utcTm.tm_year + 1900) * 10000
                                 + (utcTm.tm_mon + 1) * 100
                                 + utcTm.tm_mday);
}

} // namespace dangadle
