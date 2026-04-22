#pragma once

namespace dangadle {

/// Which screen/state the application is in.
enum class StateType {
    MainMenu,
    Playing
};

/// Whether the current game session is daily (deterministic) or endless (random).
enum class GameMode {
    Daily,
    Endless
};

/// Which gameplay ruleset is active.
enum class GameVariant {
    Classic,
    Image
};

} // namespace dangadle
