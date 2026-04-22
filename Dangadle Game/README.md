# Dangadle

A Wordle-like character-guessing game built with **C++20**, **SDL3**, **Dear ImGui**, **EnTT**, and **OpenXLSX**.  
Built for the web via **Emscripten**, with full native support for local development.

## Prerequisites

### Native Build
- **CMake** ≥ 3.20
- A C++20-capable compiler (MSVC 2022, GCC 13+, Clang 16+)
- **Git** (for FetchContent dependency fetching)

### Emscripten Build
- All of the above
- **Emscripten SDK** ([Installation guide](https://emscripten.org/docs/getting_started/downloads.html))

## Setup

1. Keep the character data in `assets/characters.json` for web builds. Native builds can also fall back to `assets/data.xlsx`.

2. *(Optional)* Place a TTF font supporting Polish characters (e.g. Roboto) at `assets/Fonts/Roboto-Regular.ttf`.  
   The game will fall back to ImGui's built-in font if none is found.

3. Native builds automatically regenerate `assets/characters.json` from the spreadsheet before the game is built. If your XLSX lives somewhere else, pass its path with `-DDANGADLE_DATA_FILE=...` during CMake configure.

## Building

### Native (Windows / Linux / macOS)

```bash
# Configure (Release)
cmake -B build -DCMAKE_BUILD_TYPE=Release

# Build
cmake --build build --config Release

# Run
./build/Dangadle          # Linux/macOS
.\build\Release\Dangadle.exe   # Windows
```

### Debug Build

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
```

### Emscripten (Web)

```bash
# Activate emsdk
source /path/to/emsdk/emsdk_env.sh  # Linux/macOS
# or: emsdk_env.bat                  # Windows

# Configure (Release — optimized, smaller binary)
emcmake cmake -B build-web -DCMAKE_BUILD_TYPE=Release

# Build
cmake --build build-web

# Serve locally
python3 -m http.server -d build-web/web 8080
# Then open http://localhost:8080/index.html
```

### Emscripten Debug Build

```bash
emcmake cmake -B build-web-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build-web-debug
```

## Project Structure

```
Dangadle/
├── CMakeLists.txt
├── README.md
├── assets/
│   ├── characters.json    # Character database for web builds
│   ├── data.xlsx          # Optional spreadsheet source for native builds
│   ├── Fonts/             # TTF fonts
│   ├── GPX/               # Background images
│   ├── Music/             # Background music
│   └── Sounds/            # Sound effects
├── include/
│   └── Dangadle/
│       ├── Core/          # Application, types
│       ├── Data/          # Character database
│       └── States/        # Game states (Menu, Play)
└── src/
    ├── main.cpp
    ├── Core/
    ├── Data/
    └── States/
```

The Emscripten build emits its distributable files into `build-web/web/`, which keeps the generated `html`, `js`, `wasm`, and `data` files separate from CMake's internal build files.

## Dependencies (automatically fetched)

| Library    | Purpose             |
|------------|---------------------|
| SDL3       | Windowing, rendering, input |
| SDL3_mixer | Audio playback      |
| Dear ImGui | Immediate-mode GUI  |
| EnTT       | Entity Component System |
| OpenXLSX   | Excel file parsing  |

## License

This project is for personal/educational use.
