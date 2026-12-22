# Robot Firmware — ESP32 Arduino

Modular Arduino C++ firmware for the ESP32 DevKit V1 (ESP32-WROOM-32).

## Structure

```text
ROBOT FIRMWARE/
├── arduino/
│   ├── arduino.ino
│   └── src/
│       ├── models/       # Hardware-independent robot data and validation
│       ├── service/      # In-memory pose collection and CRUD
│       ├── storage/      # NVS persistence and snapshot codec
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
- Built-in `Pcf8574Lcd` driver for the common PCF8574-to-HD44780 backpack mapping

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
- `PoseService` owns only the in-memory pose collection and CRUD. It receives an `IPoseValidator` through constructor injection and has no storage or hardware dependency.
- `IPoseValidator` is the validation contract; `DefaultPoseValidator` owns the current pose and collection constraints. `PoseLimits` is the shared source of the 14-pose capacity.
- `PoseStorage` owns the Preferences/NVS lifecycle, snapshot writes, read-back verification, loading, clearing, and version-3 migration.
- `SnapshotCodec` owns the version-4 binary format, CRC32, and encode/decode operations. It delegates domain validation to `DefaultPoseValidator` and has no NVS dependency.
- Storage loads into a temporary collection; the application replaces the service collection only after the complete load succeeds.
- `Face` owns LCD interpretation. A newline separates the two LCD rows; extra rows are ignored. Its `Pcf8574Lcd` transport batches the three Enable states for each 4-bit nibble into one I²C transaction.
- `ServoMotor` converts angles to PCA9685 PWM pulses. The application initializes I2C and the PCA9685.
- Hardware initialization and runtime orchestration belong in the Arduino application, not in the models.
- Pose edits change RAM only. Persist a collection with `poseStorage.save(poseService.getAllPoses())` after a group of edits.
- Call `poseStorage.begin()` before NVS operations and `poseStorage.end()` when storage access is finished.
- Use `poseStorage.load(loadedPoses)` followed by `poseService.replaceAll(loadedPoses)` to load atomically into the in-memory service.

## Pose and storage limits

- The in-memory and persisted collection is limited to **14 poses** (`PoseLimits::MAX_POSES`, also exposed as `PoseService::MAX_POSES`).
- Pose names: 1–47 bytes after trimming leading and trailing whitespace.
- Pose expressions: 0–63 bytes. The model stores the expression as one opaque string; the 16x2 `Face` driver displays at most 16 columns on each of its first two rows.
- Servo channel names: 1–23 bytes after trimming leading and trailing whitespace.
- Servo channels are numbered 0–7, with one target per channel. Angles must be finite and between 0° and 180°.
- Text limits are measured in **bytes** (`String::length()`), not Unicode characters. Multi-byte UTF-8 text consumes multiple bytes.
- Snapshot format version 4 uses an explicit byte layout: magic, format version, generation, pose count, payload length, pose data, and CRC32. Servo angles are stored as their IEEE-754 binary32 bit patterns; C++ structure padding is not persisted.
- The maximum encoded snapshot is approximately 4.7 KB for 14 maximum-sized poses. Actual NVS capacity depends on the partition layout, fragmentation, and other NVS users. NVS needs enough free space to update a key while retaining the previous value during the update; verify capacity on the target partition before deployment.

## Startup and NVS behavior

At startup the application initializes I2C, PCA9685, LCD, opens `PoseStorage`, loads pose data from the `robotposes` NVS namespace into a temporary vector, and then transactionally installs that collection in `PoseService`. It does not erase data when loading fails. The serial interface still responds, but pose activation/listing reports that storage is not ready.

### Snapshot persistence

All current poses are serialized into one `snapshot` blob. `PoseStorage::save()` validates the complete collection before writing, updates the single NVS key, reads it back, compares the bytes, and validates the decoded snapshot and CRC32 before reporting success.

ESP-IDF NVS is designed to protect individual key updates against sudden power loss: after an interrupted update, the previous value or the new value should remain available. This is not a guarantee against out-of-spec power conditions, flash damage, or a full/fragmented NVS partition. Do not remove power during writes, and test the actual partition and power supply.

`PoseStorage::load()` validates the entire snapshot and decodes into a temporary collection. It replaces the in-memory collection only after every field, length, angle, duplicate name, version, and checksum has passed validation. A corrupt or unsupported snapshot is not silently erased.

`PoseStorage::clear()` writes and verifies a valid empty snapshot instead of deleting multiple keys. `deleteAllPoses()` only clears RAM; call `PoseStorage::clear()` when the persisted snapshot must also become empty.

### Automatic migration of existing version-3 devices

The previous firmware stored separate `p0`–`p63` records and a `count` key. On startup, `PoseStorage::load()` now detects this legacy layout and automatically runs the version-3-to-version-4 migration. No temporary source-code edit or special migration firmware is required.

The migration validates every legacy record, writes and reads back the new version-4 snapshot, verifies its checksum, and only then replaces the in-memory pose collection. All old version-3 keys remain in NVS as a recovery backup. A successful automatic migration prints:

```text
[OK] LEGACY_POSE_STORAGE_MIGRATED_TO_V4
[OK] POSES_LOADED <count>
```

If migration encounters more than 14 legacy poses, malformed records, duplicate names, or orphaned records, startup reports a storage-load error and preserves the original legacy data. It does not erase NVS or silently discard records. Back up and resolve the reported issue before retrying. The migration needs enough free NVS space to hold the new snapshot while the old records remain present.

## Current scope

The serial command loop is non-blocking while receiving bytes and only applies complete stored poses. Pose application itself is synchronous. Motion interpolation, smooth servo transitions, serial command authentication, remote pose creation, and hardware-level integration tests have not yet been added.
