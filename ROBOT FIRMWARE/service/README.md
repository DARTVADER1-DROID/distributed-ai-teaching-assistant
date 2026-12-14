# Services

Application-level operations over models and storage.

- `pose_service.h`: manages the in-memory pose collection and explicitly persists it through ESP32 Preferences (NVS).

Services must not depend on display or servo hardware drivers. Hardware effects are performed by the application using data returned from the service.
