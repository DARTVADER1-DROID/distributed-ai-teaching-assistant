# AI Runtime Software

C++17 + Qt 6 Widgets desktop runtime for the AI-powered teaching assistant.

## Requirements

- CMake 3.21+
- C++17 compiler (MSVC, GCC, or Clang)
- Qt 6.2+ with the Widgets component

## Build

Run from this directory:

```sh
cmake -S . -B build
cmake --build build --config Release
```

Run `./build/teaching_assistant_runtime` on Linux/macOS. On Windows, run
`build/Release/teaching_assistant_runtime.exe` with a multi-config generator,
or `build/teaching_assistant_runtime.exe` with a single-config generator.

For a non-standard Qt installation, pass
`-DQt6_DIR=/path/to/Qt/6.x.x/<kit>/lib/cmake/Qt6` to the configure command.

## Layout

- `app/`: application entry point
- `include/ui/`: public UI declarations
- `src/ui/`: UI implementations

## Scope

This is a minimal Qt Widgets starting point: a main window, central placeholder,
and status bar. Course state, event-loop orchestration, audio, and AI services
remain unimplemented. Keep domain and runtime services independent of Qt.

## Design direction

- Qt widgets handle presentation and user interaction only.
- Runtime orchestration and domain logic belong in Qt-independent C++ modules.
- Depend on service interfaces; inject implementations rather than coupling
  widgets directly to infrastructure.
- Add tests for domain and service modules before integrating hardware or AI.
