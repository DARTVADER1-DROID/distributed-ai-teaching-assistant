#pragma once

#include <Arduino.h>
#include <LiquidCrystal_I2C.h>
#include <stdexcept>

// Hardware driver for a 16x2 I2C character LCD used as the robot's face.
class Face {
public:
    static constexpr uint8_t LCD_COLUMNS = 16;
    static constexpr uint8_t LCD_ROWS = 2;

private:
    LiquidCrystal_I2C lcd;
    bool initialized;

    static void validateAddress(uint8_t address) {
        if (address < 0x03 || address > 0x77) {
            throw std::out_of_range("Face: I2C address must be between 0x03 and 0x77");
        }
    }

    static void validatePosition(uint8_t column, uint8_t row) {
        if (column >= LCD_COLUMNS || row >= LCD_ROWS) {
            throw std::out_of_range("Face: cursor position is outside the 16x2 display");
        }
    }

    void requireInitialized() const {
        if (!initialized) {
            throw std::logic_error("Face: call begin() before using the LCD");
        }
    }

public:
    explicit Face(uint8_t i2cAddress = 0x27)
        : lcd(i2cAddress, LCD_COLUMNS, LCD_ROWS), initialized(false) {
        validateAddress(i2cAddress);
    }

    Face(const Face&) = delete;
    Face& operator=(const Face&) = delete;

    // Wire.begin(SDA, SCL) must be called by the application first.
    void begin() {
        if (initialized) {
            return;
        }
        lcd.init();
        lcd.backlight();
        lcd.clear();
        initialized = true;
    }

    void print(const String& text, uint8_t column = 0, uint8_t row = 0) {
        requireInitialized();
        validatePosition(column, row);
        lcd.setCursor(column, row);
        lcd.print(text.substring(0, LCD_COLUMNS - column));
    }

    // Face interprets a single opaque expression. First newline separates rows.
    void displayExpression(const String& expression) {
        requireInitialized();
        const int separator = expression.indexOf('\n');

        String firstLine = separator < 0
            ? expression
            : expression.substring(0, separator);
        String secondLine = separator < 0
            ? String("")
            : expression.substring(separator + 1);

        // Accept CRLF input without rendering the carriage return glyph.
        if (firstLine.endsWith("\r")) {
            firstLine.remove(firstLine.length() - 1);
        }
        const int nextSeparator = secondLine.indexOf('\n');
        if (nextSeparator >= 0) {
            secondLine = secondLine.substring(0, nextSeparator);
        }
        if (secondLine.endsWith("\r")) {
            secondLine.remove(secondLine.length() - 1);
        }

        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print(firstLine.substring(0, LCD_COLUMNS));
        lcd.setCursor(0, 1);
        lcd.print(secondLine.substring(0, LCD_COLUMNS));
    }

    void display(const String& expression) {
        displayExpression(expression);
    }

    void clear() {
        requireInitialized();
        lcd.clear();
    }

    void setBacklight(bool enabled) {
        requireInitialized();
        if (enabled) {
            lcd.backlight();
        } else {
            lcd.noBacklight();
        }
    }

    bool isInitialized() const { return initialized; }
};
