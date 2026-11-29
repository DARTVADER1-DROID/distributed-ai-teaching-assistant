# Implementations

Platform-specific implementations of the interfaces live here.

## Windows audio

`audio_windows.go` implements `interfaces.AudioInterface` using
[malgo](https://github.com/gen2brain/malgo), a Go binding for miniaudio. It
uses the WASAPI backend to enumerate Windows playback and capture endpoints.

- `ScanDevices()` returns output and input devices, including their names,
  opaque IDs, and default-device status.
- `SelectDevice(id)` validates an ID from the latest scan and stores that
  endpoint as the implementation's selected device.
- `SelectedDevice()` exposes the selected model for application code.
- `Speak(text)` uses the Windows SAPI voice through PowerShell COM to
  synthesize and play speech. Playback is synchronous and uses the current
  Windows default output device.

The SAPI speech path uses the Windows speech components and does not add a Go
TTS dependency. It requires `powershell.exe` and an available SAPI voice.
Speech currently plays through the Windows default output device; it does not
follow the endpoint selected through `SelectDevice()`. Device selection is
kept inside this implementation and does not change Windows' system-wide
default device or start a miniaudio stream.

### Build requirements

- Windows
- Go with CGO enabled
- A C compiler supported by Go for Windows builds (for example, MinGW-w64)
- Windows PowerShell with SAPI available at runtime for `Speak()`

The implementation is guarded by the `windows` build tag, so it is excluded
from non-Windows builds.

## Linux audio

`audio_linux.go` implements the same `interfaces.AudioInterface` contract
using [malgo](https://github.com/gen2brain/malgo). It asks miniaudio to use
PulseAudio first and ALSA as a fallback when initializing the Linux audio
context.

- `ScanDevices()` returns output and input devices with names, opaque IDs,
  and default-device status.
- `SelectDevice(id)` validates an ID from the latest scan and stores that
  endpoint as the implementation's selected device.
- `SelectedDevice()` exposes the selected model for application code.
- `Speak(text)` uses `espeak-ng`, falling back to `espeak`, to synthesize
  and play speech synchronously.

Install either `espeak-ng` (preferred) or `espeak` and ensure its executable
is available on `PATH`. The implementation invokes the executable directly
(without a shell), so speech text is passed as an argument rather than
interpolated into a command string. Playback uses the system's default output
device; it does not follow the endpoint selected through `SelectDevice()`.

As with the Windows implementation, selection is local to this implementation:
it does not change the desktop's system-wide default device and does not start
playback or recording. A future audio stream must use the selected native
device ID.

### Build requirements

- Linux
- Go with CGO enabled
- A C toolchain
- The runtime audio backend and its development/runtime libraries as required
  by the Linux distribution (PulseAudio and/or ALSA)
- Either `espeak-ng` (preferred) or `espeak` installed and available on
  `PATH` for `Speak()`

The implementation is guarded by the `linux` build tag and is excluded from
other operating systems.

## macOS audio

`audio_macos.go` implements the same `interfaces.AudioInterface` contract
using [malgo](https://github.com/gen2brain/malgo) and miniaudio's Core Audio
backend.

- `ScanDevices()` returns playback and capture devices with names, opaque
  IDs, and default-device status.
- `SelectDevice(id)` validates an ID from the latest scan and stores that
  endpoint as the implementation's selected device.
- `SelectedDevice()` exposes the selected model for application code.
- `Speak(text)` invokes the built-in macOS `say` command to synthesize and
  play speech synchronously.

The speech implementation requires the `say` command, which is included with
macOS. It uses the current macOS default output device and does not route
speech through the endpoint selected by `SelectDevice()`. Device selection
remains local to this implementation and does not change the system-wide
default device or start a miniaudio stream.

### Build requirements

- macOS
- Go with CGO enabled
- Xcode Command Line Tools (Clang)
- The built-in `say` command at runtime for `Speak()`

The implementation is guarded by the `darwin` build tag and is excluded
from other operating systems.
