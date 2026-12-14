# Robot Firmware (ESP32 DevKit V1)

ESP-IDF C project for the ESP32-WROOM-32 / ESP32 DevKit V1. The initial firmware configures an external PCA9685 over I2C and commands channels 0-7 to a conservative 90-degree midpoint.

## Requirements

- ESP-IDF 5.2 or later (uses the I2C master bus API)
- ESP32 DevKit V1 / ESP32-WROOM-32
- PCA9685 module at I2C address 0x40
- Eight MG90S servos (servo power supplied separately)

## Wiring

| ESP32 | PCA9685 |
|---|---|
| GPIO21 | SDA |
| GPIO22 | SCL |
| 3V3 | VCC (logic) |
| GND | GND |
| External regulated 6V | V+ (servo rail) |

Connect the external servo supply ground to ESP32/PCA9685 ground. Do not power the servos from the ESP32. Ensure I2C pull-ups go to 3.3V, not 5V. PCA9685 OE should be held HIGH during wiring and initial power-up; the current starter firmware does not drive OE.

## Build and flash (Windows PowerShell)

Open an ESP-IDF 5.2+ PowerShell environment, then:

```powershell
cd "ROBOT FIRMWARE"
idf.py set-target esp32
idf.py build
idf.py -p COM5 flash monitor
```

Replace COM5 with the serial port assigned to your board. On Linux/macOS, use the appropriate device path, such as /dev/ttyUSB0 or /dev/ttyACM0.

## Current implementation

- ESP-IDF CMake project.
- ESP32 I2C master on GPIO21/GPIO22.
- PCA9685 initialization at 0x40.
- 50 Hz PWM configuration.
- Eight servo channels (0-7) initialized to 90 degrees.

## Safety and calibration

- Disconnect servo horns/linkages for the first test.
- Use a regulated 6V supply sized for the servos; never connect 6V to PCA9685 VCC or ESP32 3V3.
- Verify your MG90S variant's safe pulse range before attaching mechanical loads. The 1000-2000 us mapping is an initial calibration range, not a guaranteed 0-180 degree range.
- Use a properly fused servo power distribution board and wiring rated for the stall current.
- The PCA9685 is a signal generator, not a servo power supply.
- The starter firmware has no current sensing, stall detection, motion interpolation, or emergency-stop implementation yet.
