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

Selection is kept inside this implementation. It does not change Windows'
system-wide default device and does not start playback or recording; a future
audio stream implementation must pass the selected native device ID to
miniaudio when it creates that stream.

### Build requirements

- Windows
- Go with CGO enabled
- A C compiler supported by Go for Windows builds (for example, MinGW-w64)

The implementation is guarded by the `windows` build tag, so it is excluded
from non-Windows builds.
