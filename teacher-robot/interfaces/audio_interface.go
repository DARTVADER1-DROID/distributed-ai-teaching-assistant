package interfaces

import "github.com/DARTVADER1-DROID/distributed-ai-teaching-assistant/teacher-robot/models"

// AudioInterface defines the host audio-device operations required by the
// teacher robot. Implementations are responsible for using the platform audio
// backend to discover devices and apply the selected device.
type AudioInterface interface {
	// ScanDevices discovers the available input and output audio devices
	// currently exposed by the host operating system.
	ScanDevices() ([]models.AudioDevice, error)

	// SelectDevice selects an audio device by the opaque ID returned by
	// ScanDevices. The implementation should return an error for an unknown
	// ID or a device that is no longer available.
	SelectDevice(deviceID string) error

	// Speak converts the supplied text to speech and plays it through the selected output device.
	Speak(text string) error
}
