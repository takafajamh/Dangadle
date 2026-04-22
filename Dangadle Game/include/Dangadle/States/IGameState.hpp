#pragma once

#include <SDL3/SDL.h>

namespace dangadle {

// Forward declaration — avoids circular includes with Application.
class Application;

/// Abstract base class for all game states (MainMenu, Playing, etc.).
class IGameState {
public:
    explicit IGameState(Application& app) : app_(app) {}
    virtual ~IGameState() = default;

    // Non-copyable
    IGameState(const IGameState&) = delete;
    IGameState& operator=(const IGameState&) = delete;

    /// Called once when this state becomes the active state.
    virtual void onEnter() = 0;

    /// Called once when this state is about to be replaced.
    virtual void onExit() = 0;

    /// Forward an SDL event (already processed by ImGui).
    virtual void handleEvent(const SDL_Event& event) = 0;

    /// Logic tick — called once per frame before render.
    virtual void update(float dt) = 0;

    /// Draw ImGui / SDL content for this state.
    virtual void render() = 0;

protected:
    Application& app_;
};

} // namespace dangadle
