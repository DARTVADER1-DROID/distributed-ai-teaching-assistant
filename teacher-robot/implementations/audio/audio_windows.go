//go:build windows

package implementations

import (
	"encoding/base64"
	"fmt"
	"os/exec"
	"sync"

	"github.com/DARTVADER1-DROID/distributed-ai-teaching-assistant/teacher-robot/interfaces"
	"github.com/DARTVADER1-DROID/distributed-ai-teaching-assistant/teacher-robot/models"
	"github.com/gen2brain/malgo"
)

type audioDeviceSelection struct {
	device    models.AudioDevice
	deviceID  malgo.DeviceID
	direction malgo.DeviceType
}

// WindowsAudio implements audio-device discovery and selection on Windows.
// Speech synthesis uses the Windows SAPI voice and the system default output.
type WindowsAudio struct {
	mu       sync.RWMutex
	devices  map[string]audioDeviceSelection
	selected *audioDeviceSelection
}

var _ interfaces.AudioInterface = (*WindowsAudio)(nil)

// NewWindowsAudio creates the Windows audio implementation.
func NewWindowsAudio() *WindowsAudio {
	return &WindowsAudio{
		devices: make(map[string]audioDeviceSelection),
	}
}

// ScanDevices enumerates Windows playback and capture endpoints through
// miniaudio's WASAPI backend.
func (a *WindowsAudio) ScanDevices() ([]models.AudioDevice, error) {
	ctx, err := malgo.InitContext([]malgo.Backend{malgo.BackendWasapi}, malgo.ContextConfig{}, nil)
	if err != nil {
		return nil, fmt.Errorf("initialize Windows audio context: %w", err)
	}
	defer func() {
		_ = ctx.Uninit()
		ctx.Free()
	}()

	found := make(map[string]audioDeviceSelection)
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

			found[id] = audioDeviceSelection{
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
func (a *WindowsAudio) SelectDevice(deviceID string) error {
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

// Speak synthesizes and plays text using the Windows SAPI voice.
// Playback is synchronous and uses the current Windows default output device.
// The selected malgo device is not used by SAPI.
func (a *WindowsAudio) Speak(text string) error {
	if text == "" {
		return fmt.Errorf("speech text must not be empty")
	}

	// Pass text as Base64 so quotes, newlines, and other user content cannot
	// alter the PowerShell command that invokes SAPI.
	encodedText := base64.StdEncoding.EncodeToString([]byte(text))
	script := fmt.Sprintf(
		"$text = [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String('%s')); "+
			"$voice = New-Object -ComObject SAPI.SpVoice; "+
			"[void]$voice.Speak($text, 0)",
		encodedText,
	)

	output, err := exec.Command(
		"powershell.exe",
		"-NoLogo",
		"-NoProfile",
		"-NonInteractive",
		"-Command",
		script,
	).CombinedOutput()
	if err != nil {
		if len(output) > 0 {
			return fmt.Errorf("Windows speech synthesis failed: %w: %s", err, output)
		}
		return fmt.Errorf("Windows speech synthesis failed: %w", err)
	}

	return nil
}

// SelectedDevice returns the currently selected endpoint, if one is selected.
// The direction and native ID can be used when creating a malgo audio stream.
func (a *WindowsAudio) SelectedDevice() (models.AudioDevice, bool) {
	a.mu.RLock()
	defer a.mu.RUnlock()

	if a.selected == nil {
		return models.AudioDevice{}, false
	}
	return a.selected.device, true
}

// selectedNativeDevice returns the native miniaudio selection for stream setup.
func (a *WindowsAudio) selectedNativeDevice() (malgo.DeviceID, malgo.DeviceType, bool) {
	a.mu.RLock()
	defer a.mu.RUnlock()

	if a.selected == nil {
		return malgo.DeviceID{}, 0, false
	}
	return a.selected.deviceID, a.selected.direction, true
}
