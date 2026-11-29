package models

// AudioDeviceDirection identifies how an audio device can be used.
type AudioDeviceDirection string

const (
	AudioInput  AudioDeviceDirection = "input"
	AudioOutput AudioDeviceDirection = "output"
)

// AudioDevice describes an audio endpoint discovered on the host machine.
// ID is an opaque identifier supplied by the platform audio backend.
type AudioDevice struct {
	ID        string               `json:"id"`
	Name      string               `json:"name"`
	Direction AudioDeviceDirection `json:"direction"`
	IsDefault bool                 `json:"is_default"`
}
