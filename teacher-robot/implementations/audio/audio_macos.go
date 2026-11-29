//go:build darwin

package implementations

import (
	"fmt"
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
// The selected endpoint is retained for a future playback/capture stream;
// selecting it does not itself start an audio stream.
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

// Speak is part of the AudioInterface contract. Text-to-speech playback
// will be implemented when a speech synthesis backend is selected.
func (a *MacOSAudio) Speak(text string) error {
	return fmt.Errorf("speech synthesis is not implemented yet")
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
