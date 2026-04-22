#pragma once

#include <memory>

#include "Dangadle/Core/Types.hpp"
#include "Dangadle/States/IGameState.hpp"
#include "Dangadle/States/MainMenuState.hpp"
#include "Dangadle/States/ImagePlayState.hpp"
#include "Dangadle/States/PlayState.hpp"

namespace dangadle {

class Application;

/// Small state factory used by Application to switch between the menu and play states.
class GameStateManager {
public:
    explicit GameStateManager(Application& app) : app_(app) {}

    [[nodiscard]] std::unique_ptr<IGameState> create(
        StateType type,
        GameMode mode = GameMode::Endless,
        GameVariant variant = GameVariant::Classic) const
    {
        switch (type) {
            case StateType::MainMenu:
                return std::make_unique<MainMenuState>(app_);
            case StateType::Playing:
                if (variant == GameVariant::Image) {
                    return std::make_unique<ImagePlayState>(app_, mode);
                }
                return std::make_unique<PlayState>(app_, mode);
        }

        return nullptr;
    }

private:
    Application& app_;
};

} // namespace dangadle