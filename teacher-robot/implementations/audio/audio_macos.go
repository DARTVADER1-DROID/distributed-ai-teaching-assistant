//go:build darwin

package implementations

import (
	"fmt"
	"os/exec"
	"sync"

	"github.com/DARTVADER1-DROID/distributed-ai-teaching-assistant/teacher-robot/interfaces"
	"github.com/DARTVADER1-DROID/distributed-ai-teaching-assistant/teacher-robot/models"
	"github.com/gen2brain/malgo"
)

type macOSAudioDeviceSelection struct {
	device    models.AudioDevice
	deviceID  malgo.DeviceID
	direction malgo.DeviceType
}

// MacOSAudio implements audio-device discovery and selection on macOS.
// Speech synthesis uses the built-in macOS say command and system default output.
type MacOSAudio struct {
	mu       sync.RWMutex
	devices  map[string]macOSAudioDeviceSelection
	selected *macOSAudioDeviceSelection
}

var _ interfaces.AudioInterface = (*MacOSAudio)(nil)

// NewMacOSAudio creates the macOS audio implementation.
func NewMacOSAudio() *MacOSAudio {
	return &MacOSAudio{
		devices: make(map[string]macOSAudioDeviceSelection),
	}
}

// ScanDevices enumerates macOS playback and capture endpoints through
// miniaudio's Core Audio backend.
func (a *MacOSAudio) ScanDevices() ([]models.AudioDevice, error) {
	ctx, err := malgo.InitContext([]malgo.Backend{malgo.BackendCoreAudio}, malgo.ContextConfig{}, nil)
	if err != nil {
		return nil, fmt.Errorf("initialize macOS audio context: %w", err)
	}
	defer func() {
		_ = ctx.Uninit()
		ctx.Free()
	}()

	found := make(map[string]macOSAudioDeviceSelection)
	result := make([]models.AudioDevice, 0)

	enumerations := []struct {
		deviceType malgo.DeviceType
		direction  models.AudioDeviceDirection
	}{
		{deviceType: malgo.Playback, direction: models.AudioOutput},
		{deviceType: malgo.Capture, direction: models.AudioInput},
	}

	for _, enumeration := range enumerations {
		infos, err := ctx.Devices(enumeration.deviceType)
		if err != nil {
			return nil, fmt.Errorf("enumerate %s devices: %w", enumeration.direction, err)
		}

		for i := range infos {
			info := infos[i]
			id := string(enumeration.direction) + ":" + info.ID.String()
			device := models.AudioDevice{
				ID:        id,
				Name:      info.Name(),
				Direction: enumeration.direction,
				IsDefault: info.IsDefault != 0,
			}

			found[id] = macOSAudioDeviceSelection{
				device:    device,
				deviceID:  info.ID,
				direction: enumeration.deviceType,
			}
			result = append(result, device)
		}
	}

	a.mu.Lock()
	a.devices = found
	if a.selected != nil {
		if refreshed, ok := found[a.selected.device.ID]; ok {
			a.selected = &refreshed
		} else {
			a.selected = nil
		}
	}
	a.mu.Unlock()

	return result, nil
}

// SelectDevice validates a device ID returned by the most recent ScanDevices
// call and retains it as the selected endpoint.
func (a *MacOSAudio) SelectDevice(deviceID string) error {
	a.mu.Lock()
	defer a.mu.Unlock()

	device, ok := a.devices[deviceID]
	if !ok {
		return fmt.Errorf("audio device %q is unknown; call ScanDevices before selecting a device", deviceID)
	}

	selected := device
	a.selected = &selected
	return nil
}

// Speak synthesizes and plays text using the built-in macOS speech synthesizer.
// Playback is synchronous and uses the current macOS default output device.
// The selected malgo device is not used by the say command.
func (a *MacOSAudio) Speak(text string) error {
	if text == "" {
		return fmt.Errorf("speech text must not be empty")
	}

	output, err := exec.Command("say", text).CombinedOutput()
	if err != nil {
		if len(output) > 0 {
			return fmt.Errorf("macOS speech synthesis failed: %w: %s", err, output)
		}
		return fmt.Errorf("macOS speech synthesis failed: %w", err)
	}

	return nil
}

// SelectedDevice returns the currently selected endpoint, if one is selected.
func (a *MacOSAudio) SelectedDevice() (models.AudioDevice, bool) {
	a.mu.RLock()
	defer a.mu.RUnlock()

	if a.selected == nil {
		return models.AudioDevice{}, false
	}
	return a.selected.device, true
}

// selectedNativeDevice returns the native miniaudio selection for stream setup.
func (a *MacOSAudio) selectedNativeDevice() (malgo.DeviceID, malgo.DeviceType, bool) {
	a.mu.RLock()
	defer a.mu.RUnlock()

	if a.selected == nil {
		return malgo.DeviceID{}, 0, false
	}
	return a.selected.deviceID, a.selected.direction, true
}
