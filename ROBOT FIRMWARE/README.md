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

All firmware modules live under Arduino's supported `src/` directory, so Arduino IDE and Arduino CLI can discover them without fragile includes outside the sketch.

## Hardware baseline

- ESP32 DevKit V1 / ESP32-WROOM-32
- PCA9685 at I2C address `0x40`, using channels 0–7 for eight MG90S servos
- 16x2 I2C character LCD, commonly at `0x27` or `0x3F`
- I2C pins: SDA GPIO21, SCL GPIO22
- Separate regulated 6 V servo supply, sized for the actual simultaneous servo load

Never power servos from the ESP32 3.3 V output. Join ESP32, PCA9685 logic, and servo-supply grounds. Keep the high-current servo path out of a solderless breadboard. Verify each servo's safe pulse range and mechanical travel before connecting linkages.

## Dependencies

Install these Arduino libraries through Library Manager:

- Adafruit PWM Servo Driver Library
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

## NVS compatibility and limitations

The pose record format is version 3. Older stored records are not migrated automatically. Back up any data you need before clearing or replacing the `robotposes` namespace. Do not erase NVS automatically during startup.

All pose records are validated and encoded before flash writes begin. The record set is not yet a fully transactional, power-loss-safe snapshot; avoid removing power while `saveToNVS()` is running.

## Current scope

The firmware currently provides pose models, pose persistence, and peripheral drivers. A non-blocking robot event loop, motion interpolation, sensor services, and hardware-level integration tests have not yet been added.
