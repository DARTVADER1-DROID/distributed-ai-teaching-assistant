# Robot Firmware — ESP32 Arduino

Modular Arduino C++ firmware for the ESP32 DevKit V1 (ESP32-WROOM-32).

## Structure

```text
ROBOT FIRMWARE/
├── arduino/
│   ├── arduino.ino
│   └── src/
│       ├── models/       # Hardware-independent robot data
│       ├── service/      # Pose collection and NVS persistence
│       └── drivers/      # LCD and PCA9685 hardware drivers
├── .gitignore
└── README.md
```

All firmware modules live under Arduino's supported `src/` directory, so Arduino IDE and Arduino CLI can discover them as part of the sketch.

## Serial pose command interface

The ESP32 continuously reads newline-terminated commands from its USB serial port at **115200 baud**. Select **Newline** or **Both NL & CR** as the Serial Monitor line ending.

| Command | Action |
|---|---|
| `POSE HAPPY` | Retrieve the stored pose named `HAPPY` and apply it |
| `LIST` | List pose names loaded from NVS |
| `HELP` | Print the available commands |

Command keywords are uppercase. Pose names are matched exactly as stored (for example, `HAPPY` is different from `happy`). A pose name may contain spaces.

Example session:

```text
> LIST
[OK] POSE_COUNT 2
  HAPPY
  IDLE

> POSE HAPPY
[OK] POSE_APPLIED HAPPY

> POSE UNKNOWN
[ERR] PoseService: pose not found
```

The command flow is:

1. The serial reader accumulates bytes into a fixed-size line buffer. It does not wait for a complete command, and discards overlong lines rather than executing truncated input.
2. The command handler validates the command and asks `PoseService` for the requested pose.
3. The application sends all eight stored servo targets through `ServoMotor` to the PCA9685.
4. The application passes the pose's single expression string to `Face`; the display driver interprets its first newline as the LCD row separator.
5. The serial interface reports success or an error.

Only already-stored poses can be activated through this interface. Create and save poses in firmware code or another trusted provisioning path; the serial interface does not currently mutate NVS.

## Hardware baseline

- ESP32 DevKit V1 / ESP32-WROOM-32
- PCA9685 at I2C address `0x40`, using channels 0–7 for eight MG90S servos
- 16x2 I2C character LCD, commonly at `0x27` or `0x3F`
- I2C pins: SDA GPIO21, SCL GPIO22
- Separate regulated 6 V servo supply, sized for the actual simultaneous servo load

Never power servos from the ESP32 3.3 V output. Join ESP32, PCA9685 logic, and servo-supply grounds. Keep the high-current servo path out of a solderless breadboard. Verify each servo's safe pulse range and mechanical travel before connecting linkages.

## Dependencies

Install these Arduino libraries through Library Manager:

- Adafruit PWM Servo Driver Library (3.x; the driver checks the `setPWM()` status)
- LiquidCrystal I2C (a compatible library exposing `LiquidCrystal_I2C`)

The ESP32 Arduino core supplies `Preferences` for NVS storage.

## Build

Install Arduino IDE 2.x or Arduino CLI and Espressif's ESP32 board package. Select **ESP32 Dev Module**.

The code uses C++ exceptions for invalid arguments, invalid state, and storage failures. Enable exceptions for the sketch build:

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 --build-property compiler.cpp.extra_flags=-fexceptions arduino
```

Upload and monitor (replace COM5):

```powershell
arduino-cli upload -p COM5 --fqbn esp32:esp32:esp32 arduino
arduino-cli monitor -p COM5 -c baudrate=115200
```

## Design rules

- `Pose` stores data only: a name, eight servo targets, and one opaque expression string.
- `PoseService` manages poses and explicit NVS persistence. It has no display or servo-driver dependency.
- `Face` owns LCD interpretation. A newline separates the two LCD rows; extra rows are ignored.
- `ServoMotor` converts angles to PCA9685 PWM pulses. The application initializes I2C and the PCA9685.
- Hardware initialization and runtime orchestration belong in the Arduino application, not in the models.
- Pose edits change RAM only. Call `saveToNVS()` after a group of edits to persist them.
- Call `beginStorage()` before NVS operations and `endStorage()` when storage access is finished.

## Pose and storage limits

- The in-memory and persisted collection is limited to **14 poses** (`PoseService::MAX_POSES`).
- Pose names: 1–47 bytes after trimming leading and trailing whitespace.
- Pose expressions: 0–63 bytes. The model stores the expression as one opaque string; the 16x2 `Face` driver displays at most 16 columns on each of its first two rows.
- Servo channel names: 1–23 bytes after trimming leading and trailing whitespace.
- Servo channels are numbered 0–7, with one target per channel. Angles must be finite and between 0° and 180°.
- Text limits are measured in **bytes** (`String::length()`), not Unicode characters. Multi-byte UTF-8 text consumes multiple bytes.
- The stored record remains version 3; the field widths are unchanged. The 14-pose ceiling is a conservative software limit for the expected default ESP32 NVS layout, not a runtime measurement of free NVS capacity. Custom partition tables or other NVS users can reduce available space.
- The current `StoredPose` record is approximately 340 bytes on the ESP32 target, so 14 records use about 4,760 bytes of raw record data before NVS metadata and indexing overhead.
- If an existing device reports more than 14 stored poses, the new firmware rejects the load and preserves the stored records; it does not erase or truncate them. Back up and reduce that data before deploying the lower limit.

## Startup and NVS behavior

At startup the application initializes I2C, PCA9685, LCD, and then loads pose records from the `robotposes` NVS namespace. It does not erase data when loading fails. The serial interface still responds, but pose activation/listing reports that storage is not ready.

The pose record format is version 3. Older stored records are not migrated automatically. Back up any data you need before clearing or replacing the `robotposes` namespace. Do not erase NVS automatically during startup.

Pose records are validated and encoded before flash writes begin. The record set is not yet a fully transactional, power-loss-safe snapshot; avoid removing power while `saveToNVS()` is running.

## Current scope

The serial command loop is non-blocking and only applies complete stored poses. Motion interpolation, smooth servo transitions, serial command authentication, remote pose creation, and hardware-level integration tests have not yet been added.
