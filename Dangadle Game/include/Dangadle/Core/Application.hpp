#pragma once

#include <SDL3/SDL.h>
#include <memory>

#include "Dangadle/Core/Types.hpp"
#include "Dangadle/Core/GameStateManager.hpp"
#include "Dangadle/Data/CharacterDB.hpp"

namespace dangadle {

/// Central application class.
/// Owns the SDL window, renderer, ImGui context, character data, and current game state.
class Application {
public:
    Application();
    ~Application() = default;

    // Non-copyable, non-movable
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    // ── SDL3 callback entry points ──
    bool            init();
    SDL_AppResult   handleEvent(SDL_Event* event);
    SDL_AppResult   iterate();
    void            quit();

    // ── State management ──
    void changeState(
        StateType type,
        GameMode mode = GameMode::Endless,
        GameVariant variant = GameVariant::Classic);

    // ── Accessors ──
    [[nodiscard]] SDL_Window*   window()   const { return window_; }
    [[nodiscard]] SDL_Renderer* renderer() const { return renderer_; }
    [[nodiscard]] CharacterDB&  characterDB()    { return characterDB_; }

private:
    SDL_Window*   window_   = nullptr;
    SDL_Renderer* renderer_ = nullptr;

    CharacterDB   characterDB_;
    GameStateManager stateManager_;
    std::unique_ptr<IGameState> currentState_;

    Uint64 lastTick_ = 0;

    // Initialisation helpers
    bool initSDL();
    bool initImGui();
    void setupImGuiStyle();
    bool loadData();
};

} // namespace dangadle
