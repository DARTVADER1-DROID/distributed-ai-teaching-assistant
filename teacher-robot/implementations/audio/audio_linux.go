//go:build linux

package implementations

import (
	"fmt"
	"os/exec"
	"strings"
	"sync"

	"github.com/DARTVADER1-DROID/distributed-ai-teaching-assistant/teacher-robot/interfaces"
	"github.com/DARTVADER1-DROID/distributed-ai-teaching-assistant/teacher-robot/models"
	"github.com/gen2brain/malgo"
)

type linuxAudioDeviceSelection struct {
	device    models.AudioDevice
	deviceID  malgo.DeviceID
	direction malgo.DeviceType
}

// LinuxAudio implements audio-device discovery and selection on Linux.
// The selected endpoint is retained for a future playback/capture stream;
// selecting it does not itself start an audio stream.
type LinuxAudio struct {
	mu       sync.RWMutex
	devices  map[string]linuxAudioDeviceSelection
	selected *linuxAudioDeviceSelection
}

var _ interfaces.AudioInterface = (*LinuxAudio)(nil)

// NewLinuxAudio creates the Linux audio implementation.
func NewLinuxAudio() *LinuxAudio {
	return &LinuxAudio{
		devices: make(map[string]linuxAudioDeviceSelection),
	}
}

// ScanDevices enumerates Linux playback and capture endpoints. It asks
// miniaudio to use PulseAudio when available, with ALSA as a fallback.
func (a *LinuxAudio) ScanDevices() ([]models.AudioDevice, error) {
	ctx, err := malgo.InitContext(
		[]malgo.Backend{malgo.BackendPulseaudio, malgo.BackendAlsa},
		malgo.ContextConfig{},
		nil,
	)
	if err != nil {
		return nil, fmt.Errorf("initialize Linux audio context: %w", err)
	}
	defer func() {
		_ = ctx.Uninit()
		ctx.Free()
	}()

	found := make(map[string]linuxAudioDeviceSelection)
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

			found[id] = linuxAudioDeviceSelection{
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
func (a *LinuxAudio) SelectDevice(deviceID string) error {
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

// Speak synthesizes and plays text using the first available command-line
// speech engine: espeak-ng, then espeak. The command uses the system's default
// output device; it does not route audio through SelectDevice().
func (a *LinuxAudio) Speak(text string) error {
	text = strings.TrimSpace(text)
	if text == "" {
		return fmt.Errorf("speech text must not be empty")
	}

	engine, err := exec.LookPath("espeak-ng")
	if err != nil {
		engine, err = exec.LookPath("espeak")
	}
	if err != nil {
		return fmt.Errorf("no supported speech engine found: install espeak-ng or espeak")
	}

	cmd := exec.Command(engine, text)
	if output, err := cmd.CombinedOutput(); err != nil {
		if len(output) > 0 {
			return fmt.Errorf("Linux speech synthesis failed: %w: %s", err, strings.TrimSpace(string(output)))
		}
		return fmt.Errorf("Linux speech synthesis failed: %w", err)
	}
	return nil
}

// SelectedDevice returns the currently selected endpoint, if one is selected.
func (a *LinuxAudio) SelectedDevice() (models.AudioDevice, bool) {
	a.mu.RLock()
	defer a.mu.RUnlock()

	if a.selected == nil {
		return models.AudioDevice{}, false
	}
	return a.selected.device, true
}

// selectedNativeDevice returns the native miniaudio selection for stream setup.
func (a *LinuxAudio) selectedNativeDevice() (malgo.DeviceID, malgo.DeviceType, bool) {
	a.mu.RLock()
	defer a.mu.RUnlock()

	if a.selected == nil {
		return malgo.DeviceID{}, 0, false
	}
	return a.selected.deviceID, a.selected.direction, true
}
