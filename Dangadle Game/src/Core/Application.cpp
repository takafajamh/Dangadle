// ─────────────────────────────────────────────────────────────────────
// Application.cpp — SDL3 + ImGui + SDL_mixer initialisation & frame loop
// ─────────────────────────────────────────────────────────────────────
#include "Dangadle/Core/Application.hpp"
#include "Dangadle/States/MainMenuState.hpp"
#include "Dangadle/States/PlayState.hpp"

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <SDL3_mixer/SDL_mixer.h>

#include <filesystem>

#include "Dangadle/Data/CharacterDBJSON.hpp"

namespace dangadle {

Application::Application()
    : stateManager_(*this)
{
}

// ════════════════════════════════════════════════════════════════════
// init
// ════════════════════════════════════════════════════════════════════
bool Application::init()
{
    if (!initSDL())  return false;
    if (!initImGui()) return false;
    if (!loadData())  return false;

    lastTick_ = SDL_GetTicksNS();

    // Start on the main menu
    changeState(StateType::MainMenu);
    return true;
}

// ════════════════════════════════════════════════════════════════════
// initSDL
// ════════════════════════════════════════════════════════════════════
bool Application::initSDL()
{
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return false;
    }

    window_ = SDL_CreateWindow("Dangadle", 1280, 720, SDL_WINDOW_RESIZABLE);
    if (!window_) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        return false;
    }

    renderer_ = SDL_CreateRenderer(window_, nullptr);
    if (!renderer_) {
        SDL_Log("SDL_CreateRenderer failed: %s", SDL_GetError());
        return false;
    }

    SDL_SetRenderVSync(renderer_, 1);

    // ── SDL_mixer ──
    // Initialize the mixer library so audio assets can be added later.
    if (!MIX_Init()) {
        SDL_Log("MIX_Init failed: %s", SDL_GetError());
        // Non-fatal — the game can run without audio.
    }

    return true;
}

// ════════════════════════════════════════════════════════════════════
// initImGui
// ════════════════════════════════════════════════════════════════════
bool Application::initImGui()
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr; // Don't save layout

    // ── Load a font with Polish character support ──
    // Glyph ranges: Basic Latin + Latin‑1 Supplement + Latin Extended‑A + Arrows
    static const ImWchar ranges[] = {
        0x0020, 0x00FF, // Basic Latin + Latin Supplement
        0x0100, 0x017F, // Latin Extended-A  (ą, ć, ę, ł, ń, ó, ś, ź, ż …)
        0x2190, 0x21FF, // Arrows (▲ ▼ etc.)
        0x25A0, 0x25FF, // Geometric shapes (■ □ ▲ ▼ …)
        0,
    };

#if defined(_WIN32)
    const std::vector<std::string> fontCandidates = {
        "assets/Fonts/nyala.ttf",
        "assets/Fonts/Lato-Regular.ttf",
        "assets/Fonts/Roboto-Regular.ttf",
    };
#else
    const std::vector<std::string> fontCandidates = {
        "assets/Fonts/Lato-Regular.ttf",
        "assets/Fonts/nyala.ttf",
        "assets/Fonts/Roboto-Regular.ttf",
    };
#endif
    bool fontLoaded = false;
    for (const auto& fontPath : fontCandidates) {
        if (std::filesystem::exists(fontPath)) {
            if (io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 20.0f, nullptr, ranges) != nullptr) {
                SDL_Log("Loaded font: %s", fontPath.c_str());
                fontLoaded = true;
                break;
            }
        }
    }
    if (!fontLoaded) {
        SDL_Log("No custom font found in assets/Fonts — using ImGui default font");
        // Default font only covers Basic Latin; Polish chars may render as '?'.
    }

    setupImGuiStyle();

    ImGui_ImplSDL3_InitForSDLRenderer(window_, renderer_);
    ImGui_ImplSDLRenderer3_Init(renderer_);

    return true;
}

// ════════════════════════════════════════════════════════════════════
// setupImGuiStyle — polished dark theme
// ════════════════════════════════════════════════════════════════════
void Application::setupImGuiStyle()
{
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();

    style.WindowRounding    = 8.0f;
    style.FrameRounding     = 6.0f;
    style.PopupRounding     = 6.0f;
    style.ScrollbarRounding = 6.0f;
    style.GrabRounding      = 4.0f;
    style.FramePadding      = ImVec2(10, 6);
    style.ItemSpacing       = ImVec2(10, 8);
    style.WindowPadding     = ImVec2(14, 14);

    auto& c = style.Colors;
    c[ImGuiCol_WindowBg]        = ImVec4(0.08f, 0.08f, 0.12f, 0.96f);
    c[ImGuiCol_ChildBg]         = ImVec4(0.10f, 0.10f, 0.15f, 0.90f);
    c[ImGuiCol_PopupBg]         = ImVec4(0.10f, 0.10f, 0.14f, 0.96f);
    c[ImGuiCol_Border]          = ImVec4(0.30f, 0.30f, 0.40f, 0.50f);
    c[ImGuiCol_FrameBg]         = ImVec4(0.14f, 0.14f, 0.20f, 1.00f);
    c[ImGuiCol_FrameBgHovered]  = ImVec4(0.22f, 0.22f, 0.30f, 1.00f);
    c[ImGuiCol_FrameBgActive]   = ImVec4(0.28f, 0.28f, 0.38f, 1.00f);
    c[ImGuiCol_TitleBg]         = ImVec4(0.06f, 0.06f, 0.10f, 1.00f);
    c[ImGuiCol_TitleBgActive]   = ImVec4(0.12f, 0.12f, 0.18f, 1.00f);
    c[ImGuiCol_Button]          = ImVec4(0.20f, 0.22f, 0.35f, 1.00f);
    c[ImGuiCol_ButtonHovered]   = ImVec4(0.30f, 0.32f, 0.50f, 1.00f);
    c[ImGuiCol_ButtonActive]    = ImVec4(0.36f, 0.38f, 0.58f, 1.00f);
    c[ImGuiCol_Header]          = ImVec4(0.20f, 0.22f, 0.35f, 0.80f);
    c[ImGuiCol_HeaderHovered]   = ImVec4(0.28f, 0.30f, 0.45f, 0.80f);
    c[ImGuiCol_HeaderActive]    = ImVec4(0.34f, 0.36f, 0.52f, 1.00f);
    c[ImGuiCol_TableHeaderBg]   = ImVec4(0.14f, 0.14f, 0.22f, 1.00f);
    c[ImGuiCol_TableBorderStrong] = ImVec4(0.25f, 0.25f, 0.35f, 1.00f);
    c[ImGuiCol_TableBorderLight]  = ImVec4(0.20f, 0.20f, 0.28f, 1.00f);
    c[ImGuiCol_Text]            = ImVec4(0.92f, 0.92f, 0.96f, 1.00f);
    c[ImGuiCol_TextDisabled]    = ImVec4(0.50f, 0.50f, 0.56f, 1.00f);
}

// ════════════════════════════════════════════════════════════════════
// loadData — find and parse the data file (xlsx for native, JSON for web)
// ════════════════════════════════════════════════════════════════════
bool Application::loadData()
{
#ifdef __EMSCRIPTEN__
    // Web build: use JSON format
    const std::vector<std::string> candidates = {
        "assets/characters.json",
        "/assets/characters.json",
    };
    
    for (const auto& path : candidates) {
        if (std::filesystem::exists(path)) {
            SDL_Log("Found JSON data file: %s", path.c_str());
            if (loadCharactersFromJSON(characterDB_, path)) {
                SDL_Log("Loaded %zu characters from JSON", characterDB_.characters().size());
                return true;
            }
            SDL_Log("Failed to parse JSON: %s", path.c_str());
        }
    }
    
    SDL_Log("ERROR: No JSON data file found!  Place your file as assets/characters.json");
    return false;
#else
    // Native build: prefer JSON for parity with web builds, fallback to xlsx.
    const std::vector<std::string> jsonCandidates = {
        "assets/characters.json",
        "characters.json",
        "../assets/characters.json",
    };

    for (const auto& path : jsonCandidates) {
        if (std::filesystem::exists(path)) {
            SDL_Log("Found JSON data file: %s", path.c_str());
            if (loadCharactersFromJSON(characterDB_, path)) {
                SDL_Log("Loaded %zu characters from JSON", characterDB_.characters().size());
                return true;
            }
            SDL_Log("Failed to parse JSON: %s", path.c_str());
        }
    }

    // Fallback: xlsx format.
    // Search order for the xlsx file
    const std::vector<std::string> candidates = {
        "assets/data.xlsx",
        "Dangadle  (1).xlsx",            // Original name from project root
        "../assets/data.xlsx",           // In case CWD is build/
        "../Dangadle  (1).xlsx",
    };

    for (const auto& path : candidates) {
        if (std::filesystem::exists(path)) {
            SDL_Log("Found data file: %s", path.c_str());
            if (characterDB_.loadFromXlsx(path)) {
                SDL_Log("Loaded %zu characters", characterDB_.characters().size());
                return true;
            }
            SDL_Log("Failed to parse: %s", path.c_str());
        }
    }

    SDL_Log("ERROR: No xlsx data file found!  Place your file as assets/data.xlsx");
    return false;
#endif
}

// ════════════════════════════════════════════════════════════════════
// handleEvent
// ════════════════════════════════════════════════════════════════════
SDL_AppResult Application::handleEvent(SDL_Event* event)
{
    ImGui_ImplSDL3_ProcessEvent(event);

    if (event->type == SDL_EVENT_QUIT)
        return SDL_APP_SUCCESS;

    if (currentState_)
        currentState_->handleEvent(*event);

    return SDL_APP_CONTINUE;
}

// ════════════════════════════════════════════════════════════════════
// iterate — one frame
// ════════════════════════════════════════════════════════════════════
SDL_AppResult Application::iterate()
{
    // Delta time
    Uint64 now = SDL_GetTicksNS();
    float dt   = static_cast<float>(now - lastTick_) / 1'000'000'000.0f;
    lastTick_  = now;

    // ── ImGui new frame ──
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();

    // ── State update & render ──
    if (currentState_) {
        currentState_->update(dt);
        currentState_->render();
    }

    // ── ImGui render ──
    ImGui::Render();

    SDL_SetRenderDrawColor(renderer_, 18, 18, 28, 255);
    SDL_RenderClear(renderer_);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer_);
    SDL_RenderPresent(renderer_);

    return SDL_APP_CONTINUE;
}

// ════════════════════════════════════════════════════════════════════
// quit
// ════════════════════════════════════════════════════════════════════
void Application::quit()
{
    if (currentState_) {
        currentState_->onExit();
        currentState_.reset();
    }

    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();

    MIX_Quit();

    if (renderer_) SDL_DestroyRenderer(renderer_);
    if (window_)   SDL_DestroyWindow(window_);
    SDL_Quit();
}

// ════════════════════════════════════════════════════════════════════
// changeState
// ════════════════════════════════════════════════════════════════════
void Application::changeState(StateType type, GameMode mode, GameVariant variant)
{
    if (currentState_)
        currentState_->onExit();

    currentState_ = stateManager_.create(type, mode, variant);

    if (currentState_)
        currentState_->onEnter();
}

} // namespace dangadle
