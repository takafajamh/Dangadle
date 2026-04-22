#pragma once

#include "Dangadle/States/IGameState.hpp"
#include <SDL3/SDL.h>

namespace dangadle {

/// Main menu state — title screen with Daily / Endless buttons.
class MainMenuState final : public IGameState {
public:
    explicit MainMenuState(Application& app);
    ~MainMenuState() override = default;

    void onEnter() override;
    void onExit()  override;
    void handleEvent(const SDL_Event& event) override;
    void update(float dt) override;
    void render() override;

private:
    SDL_Texture* backgroundTexture_ = nullptr;
    float titlePulse_ = 0.0f;  // subtle animation timer
};

} // namespace dangadle
