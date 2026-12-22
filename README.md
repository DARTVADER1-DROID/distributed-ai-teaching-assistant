# AI Runtime Software

C++17 + Qt 6 Widgets desktop runtime for the AI-powered teaching assistant.

## Requirements

- CMake 3.21 or newer
- A C++17 compiler (MSVC, GCC, or Clang)
- Qt 6.2 or newer, with the **Widgets** component
- Ninja or Make (optional; use the generator available on your system)

## Build

Run these commands from this directory:

```sh
cmake -S . -B build
cmake --build build --config Release
```

Run the application:

- Linux: `./build/teaching_assistant_runtime`
- Windows: `./build/Release/teaching_assistant_runtime.exe` (multi-config generators), or `./build/teaching_assistant_runtime.exe` (single-config generators)
- macOS: `./build/teaching_assistant_runtime`

If Qt is installed in a non-standard location, pass its CMake package directory:

```sh
cmake -S . -B build -DQt6_DIR=/path/to/Qt/6.x.x/<kit>/lib/cmake/Qt6
```

## Project layout

```text
app/                  Application entry point
include/ui/           Public UI declarations
src/ui/               UI implementations
```

## Current scope

This is an intentionally small, buildable starting point: a Qt Widgets main
window with a central runtime placeholder and status bar. Runtime services,
course state, event-loop orchestration, audio, and AI integration are not
implemented yet. Keep UI code separate from those future application/domain
services.

## Design direction

- Keep the Qt layer responsible for presentation and user interaction.
- Put runtime orchestration and domain logic in Qt-independent C++ modules.
- Inject service interfaces into UI/controller classes rather than letting
  widgets own infrastructure directly.
- Add tests for domain and service modules before wiring hardware or AI backends.
