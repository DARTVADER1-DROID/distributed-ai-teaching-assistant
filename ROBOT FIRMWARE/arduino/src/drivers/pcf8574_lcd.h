#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <stdexcept>

// PCF8574-backed HD44780 LCD transport using the common LiquidCrystal_I2C
// backpack wiring: P0=RS, P1=RW, P2=E, P3=backlight, P4..P7=D4..D7.
class Pcf8574Lcd {
public:
    static constexpr uint8_t REGISTER_SELECT = 0x01;
    static constexpr uint8_t READ_WRITE = 0x02;
    static constexpr uint8_t ENABLE = 0x04;
    static constexpr uint8_t BACKLIGHT = 0x08;

    static constexpr uint8_t FUNCTION_SET = 0x20;
    static constexpr uint8_t DISPLAY_CONTROL = 0x08;
    static constexpr uint8_t ENTRY_MODE_SET = 0x04;
    static constexpr uint8_t CLEAR_DISPLAY = 0x01;
    static constexpr uint8_t RETURN_HOME = 0x02;

private:
    const uint8_t address;
    const uint8_t columns;
    const uint8_t rows;
    uint8_t backlightMask = 0;

    void writePort(uint8_t value) {
        Wire.beginTransmission(address);
        const size_t queued = Wire.write(value);
        const uint8_t status = Wire.endTransmission();

        if (queued != 1 || status != 0) {
            throw std::runtime_error("Pcf8574Lcd: I2C port write failed");
        }
    }

    bool tryWritePort(uint8_t value) {
        Wire.beginTransmission(address);
        const size_t queued = Wire.write(value);
        const uint8_t status = Wire.endTransmission();
        return queued == 1 && status == 0;
    }

    // Each acknowledged PCF8574 byte updates the output port. The three
    // Enable states are therefore delivered in order within one I2C write.
    void writeNibble(uint8_t value) {
        const uint8_t lowState =
            static_cast<uint8_t>((value | backlightMask) & ~ENABLE);
        const uint8_t states[] = {
            lowState,
            static_cast<uint8_t>(lowState | ENABLE),
            lowState
        };

        Wire.beginTransmission(address);
        const size_t queued = Wire.write(states, sizeof(states));
        const uint8_t status = Wire.endTransmission();

        if (queued != sizeof(states) || status != 0) {
            (void)tryWritePort(lowState);
            throw std::runtime_error("Pcf8574Lcd: batched I2C nibble write failed");
        }

        // Preserve the previous transport's post-Enable settling interval.
        delayMicroseconds(50);
    }

    void writeByte(uint8_t value, bool dataMode) {
        const uint8_t registerSelect = dataMode ? REGISTER_SELECT : 0;
        writeNibble(static_cast<uint8_t>((value & 0xF0) | registerSelect));
        writeNibble(static_cast<uint8_t>(((value << 4) & 0xF0) | registerSelect));
    }

    void command(uint8_t value) {
        writeByte(value, false);
    }

public:
    explicit Pcf8574Lcd(uint8_t i2cAddress,
                        uint8_t lcdColumns = 16,
                        uint8_t lcdRows = 2)
        : address(i2cAddress), columns(lcdColumns), rows(lcdRows) {
        if (address < 0x03 || address > 0x77) {
            throw std::out_of_range("Pcf8574Lcd: invalid I2C address");
        }
        if (columns == 0 || rows == 0 || rows > 2) {
            throw std::invalid_argument("Pcf8574Lcd: unsupported display dimensions");
        }
    }

    // The application must initialize the shared Wire bus before this call.
    void begin() {
        backlightMask = 0;
        writePort(0);
        delay(50);
        delay(1000);

        // HD44780 power-on reset sequence: select the 4-bit interface.
        writeNibble(0x30);
        delayMicroseconds(4500);
        writeNibble(0x30);
        delayMicroseconds(4500);
        writeNibble(0x30);
        delayMicroseconds(150);
        writeNibble(0x20);

        command(FUNCTION_SET | 0x08);       // 4-bit, two-line, 5x8 font
        command(DISPLAY_CONTROL | 0x04);   // Display on; cursor/blink off
        clear();
        command(ENTRY_MODE_SET | 0x02);    // Increment cursor; no display shift
        command(RETURN_HOME);
        delayMicroseconds(2000);
    }

    void backlight() {
        backlightMask = BACKLIGHT;
        writePort(0);
    }

    void noBacklight() {
        backlightMask = 0;
        writePort(0);
    }

    void clear() {
        command(CLEAR_DISPLAY);
        delayMicroseconds(2000);
    }

    void setCursor(uint8_t column, uint8_t row) {
        static const uint8_t rowOffsets[] = {0x00, 0x40};
        if (row >= rows) {
            row = rows - 1;
        }
        if (column >= columns) {
            column = columns - 1;
        }
        command(static_cast<uint8_t>(0x80 | (column + rowOffsets[row])));
    }

    size_t write(uint8_t value) {
        writeByte(value, true);
        return 1;
    }

    size_t print(const char* text, size_t length) {
        if (text == nullptr) {
            return 0;
        }
        size_t written = 0;
        while (written < length) {
            write(static_cast<uint8_t>(text[written]));
            ++written;
        }
        return written;
    }
};
