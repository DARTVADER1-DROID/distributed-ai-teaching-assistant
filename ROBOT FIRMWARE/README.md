# Robot Firmware — Arduino / ESP32

Arduino-based C++ firmware for the ESP32 DevKit V1 (ESP32-WROOM-32).

## Project layout

- `arduino/arduino.ino` — Arduino sketch entry point.
- `models/` — robot data models (for example, `Pose`).
- `README.md` — setup and build instructions.

## Requirements

- Arduino IDE 2.x or Arduino CLI
- ESP32 board support package by Espressif Systems
- Board: **ESP32 Dev Module** (for ESP32-WROOM-32 DevKit V1)
- Upload speed: 115200 (adjust if your USB-to-UART adapter is stable at a higher rate)

## Arduino IDE setup

1. Install Arduino IDE 2.x.
2. In Boards Manager, install **esp32 by Espressif Systems**.
3. Open `arduino/arduino.ino`.
4. Select **ESP32 Dev Module** and the COM port for your board.
5. Build with **Sketch → Verify**, then upload.

The sketch is intentionally a minimal startup scaffold. Hardware drivers and robot services will be added as separate modules.

## Arduino CLI (Windows PowerShell)

After installing Arduino CLI and the Espressif ESP32 core:

```powershell
arduino-cli core update-index
arduino-cli core install esp32:esp32
arduino-cli board list
arduino-cli compile --fqbn esp32:esp32:esp32 arduino
arduino-cli upload -p COM5 --fqbn esp32:esp32:esp32 arduino
arduino-cli monitor -p COM5 -c baudrate=115200
```

Replace `COM5` with the port shown by `arduino-cli board list`.

## Existing hardware plan

- ESP32 DevKit V1
- PCA9685 servo PWM controller over I2C (planned)
- Eight MG90S servos with a separate regulated 6 V servo supply (planned)
- Face-mounted SPI TFT display (planned)

Do not power servos from the ESP32 3.3 V pin. Connect logic and servo grounds together, use a properly rated external servo supply, and verify wiring and servo pulse limits before attaching mechanical loads.
