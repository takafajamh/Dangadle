// ─────────────────────────────────────────────────────────────────────
// Dangadle — main.cpp
// SDL3 primary callbacks forward to the Application singleton.
// ─────────────────────────────────────────────────────────────────────
#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "Dangadle/Core/Application.hpp"

// ── 1. Initialisation ──────────────────────────────────────────────
SDL_AppResult SDL_AppInit(void** appstate, int argc, char* argv[])
{
    (void)argc;
    (void)argv;

    auto* app = new dangadle::Application();
    if (!app->init()) {
        SDL_Log("Application::init() failed");
        delete app;
        return SDL_APP_FAILURE;
    }

    *appstate = app;
    return SDL_APP_CONTINUE;
}

// ── 2. Event handling ──────────────────────────────────────────────
SDL_AppResult SDL_AppEvent(void* appstate, SDL_Event* event)
{
    auto* app = static_cast<dangadle::Application*>(appstate);
    return app->handleEvent(event);
}

// ── 3. Main loop iteration ─────────────────────────────────────────
SDL_AppResult SDL_AppIterate(void* appstate)
{
    auto* app = static_cast<dangadle::Application*>(appstate);
    return app->iterate();
}

// ── 4. Cleanup ─────────────────────────────────────────────────────
void SDL_AppQuit(void* appstate, SDL_AppResult result)
{
    (void)result;
    auto* app = static_cast<dangadle::Application*>(appstate);
    if (app) {
        app->quit();
        delete app;
    }
}
