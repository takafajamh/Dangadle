// ─────────────────────────────────────────────────────────────────────
// MainMenuState.cpp — Title screen with Daily / Endless buttons
// ─────────────────────────────────────────────────────────────────────
#include "Dangadle/States/MainMenuState.hpp"
#include "Dangadle/Core/Application.hpp"

#include <imgui.h>

#include <filesystem>
#include <string>
#include <vector>

namespace dangadle {

namespace {

SDL_Texture* loadTextureFromPath(SDL_Renderer* renderer, const std::filesystem::path& path)
{
    SDL_Surface* surface = nullptr;

    const auto extension = path.extension().string();
    if (extension == ".png" || extension == ".PNG") {
        surface = SDL_LoadPNG(path.string().c_str());
    } else if (extension == ".bmp" || extension == ".BMP") {
        surface = SDL_LoadBMP(path.string().c_str());
    }

    if (!surface) {
        return nullptr;
    }

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_DestroySurface(surface);

    if (texture) {
        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);
    }

    return texture;
}

SDL_Texture* loadBackgroundTexture(SDL_Renderer* renderer)
{
    const std::vector<std::filesystem::path> candidates = {
        "assets/GPX/background.png",
        "assets/GPX/background.bmp",
        "../assets/GPX/background.png",
        "../assets/GPX/background.bmp",
    };

    for (const auto& candidate : candidates) {
        if (!std::filesystem::exists(candidate)) {
            continue;
        }

        if (SDL_Texture* texture = loadTextureFromPath(renderer, candidate)) {
            SDL_Log("Loaded main menu background: %s", candidate.string().c_str());
            return texture;
        }
    }

    return nullptr;
}

} // namespace

MainMenuState::MainMenuState(Application& app)
    : IGameState(app)
{
}

void MainMenuState::onEnter()
{
    SDL_Log("MainMenuState::onEnter");

    if (backgroundTexture_) {
        SDL_DestroyTexture(backgroundTexture_);
        backgroundTexture_ = nullptr;
    }

    backgroundTexture_ = loadBackgroundTexture(app_.renderer());

    // ── Play menu music (commented-out scaffold) ──
    // Mix_Music* bgm = Mix_LoadMUS("assets/Music/menu.ogg");
    // if (bgm) Mix_PlayMusic(bgm, -1);

    titlePulse_ = 0.0f;
}

void MainMenuState::onExit()
{
    SDL_Log("MainMenuState::onExit");

    if (backgroundTexture_) {
        SDL_DestroyTexture(backgroundTexture_);
        backgroundTexture_ = nullptr;
    }

    // Mix_HaltMusic();
}

void MainMenuState::handleEvent(const SDL_Event& event)
{
    (void)event;
}

void MainMenuState::update(float dt)
{
    titlePulse_ += dt;
}

void MainMenuState::render()
{
    // ── Draw background texture (if loaded) ──
    if (backgroundTexture_) {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImVec2 pos = viewport->Pos;
        ImVec2 size = viewport->Size;
        ImGui::GetBackgroundDrawList()->AddImage(
            reinterpret_cast<ImTextureID>(backgroundTexture_),
            pos,
            ImVec2(pos.x + size.x, pos.y + size.y));
    }

    // ── Full-screen ImGui window ──
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::Begin("##MainMenu", nullptr,
        ImGuiWindowFlags_NoDecoration |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoBringToFrontOnFocus);

    const float winW = ImGui::GetWindowWidth();
    const float winH = ImGui::GetWindowHeight();

    // ── Title ──
    {
        // Pulsing scale effect
        float scale = 1.0f + 0.03f * std::sin(titlePulse_ * 2.0f);
        float baseFontSize = 60.0f * scale;

        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.85f, 0.60f, 1.0f, 1.0f));

        // Calculate centered position
        const char* title = "DANGADLE";
        ImGui::SetWindowFontScale(baseFontSize / ImGui::GetFontSize());
        ImVec2 titleSize = ImGui::CalcTextSize(title);
        ImGui::SetCursorPosX((winW - titleSize.x) * 0.5f);
        ImGui::SetCursorPosY(winH * 0.20f);
        ImGui::Text("%s", title);
        ImGui::SetWindowFontScale(1.0f);

        ImGui::PopStyleColor();
    }

    // ── Subtitle ──
    {
        const char* subtitle = "Guess the character!";
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.65f, 0.65f, 0.75f, 1.0f));
        ImVec2 subSize = ImGui::CalcTextSize(subtitle);
        ImGui::SetCursorPosX((winW - subSize.x) * 0.5f);
        ImGui::SetCursorPosY(winH * 0.35f);
        ImGui::Text("%s", subtitle);
        ImGui::PopStyleColor();
    }

    // ── Buttons ──
    {
        const ImVec2 buttonSize(240.0f, 56.0f);
        const float spacing = 20.0f;
        const float totalW  = buttonSize.x * 2 + spacing;
        const float startX  = (winW - totalW) * 0.5f;
        const float firstRowY = winH * 0.50f;
        const float secondRowY = firstRowY + buttonSize.y + 14.0f;

        // Daily button — purple accent
        ImGui::SetCursorPos(ImVec2(startX, firstRowY));
        ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.45f, 0.20f, 0.70f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,  ImVec4(0.55f, 0.30f, 0.80f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,   ImVec4(0.60f, 0.35f, 0.85f, 1.0f));
        if (ImGui::Button("Daily", buttonSize)) {
            app_.changeState(StateType::Playing, GameMode::Daily);
        }
        ImGui::PopStyleColor(3);

        // Endless button — teal accent
        ImGui::SetCursorPos(ImVec2(startX + buttonSize.x + spacing, firstRowY));
        ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.10f, 0.45f, 0.50f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,  ImVec4(0.15f, 0.55f, 0.60f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,   ImVec4(0.20f, 0.60f, 0.65f, 1.0f));
        if (ImGui::Button("Endless", buttonSize)) {
            app_.changeState(StateType::Playing, GameMode::Endless);
        }
        ImGui::PopStyleColor(3);

        // Daily Image button
        ImGui::SetCursorPos(ImVec2(startX, secondRowY));
        ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.62f, 0.42f, 0.18f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,  ImVec4(0.70f, 0.50f, 0.24f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,   ImVec4(0.75f, 0.56f, 0.28f, 1.0f));
        if (ImGui::Button("Daily Image", buttonSize)) {
            app_.changeState(StateType::Playing, GameMode::Daily, GameVariant::Image);
        }
        ImGui::PopStyleColor(3);

        // Endless Image button
        ImGui::SetCursorPos(ImVec2(startX + buttonSize.x + spacing, secondRowY));
        ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.20f, 0.44f, 0.22f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,  ImVec4(0.26f, 0.52f, 0.28f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,   ImVec4(0.30f, 0.58f, 0.33f, 1.0f));
        if (ImGui::Button("Endless Image", buttonSize)) {
            app_.changeState(StateType::Playing, GameMode::Endless, GameVariant::Image);
        }
        ImGui::PopStyleColor(3);
    }

    // ── Footer ──
    {
        const char* footer = "v1.0";
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.40f, 0.40f, 0.48f, 1.0f));
        ImVec2 footSize = ImGui::CalcTextSize(footer);
        ImGui::SetCursorPosX((winW - footSize.x) * 0.5f);
        ImGui::SetCursorPosY(winH - footSize.y - 20.0f);
        ImGui::Text("%s", footer);
        ImGui::PopStyleColor();
    }

    ImGui::End();
}

} // namespace dangadle
