#pragma once

#include <Arduino.h>
#include <LiquidCrystal_I2C.h>
#include <stdexcept>

class Face {
public:
    static constexpr uint8_t LCD_COLUMNS = 16;
    static constexpr uint8_t LCD_ROWS = 2;

private:
    LiquidCrystal_I2C lcd;
    bool initialized;

    static void validatePosition(uint8_t column, uint8_t row) {
        if (column >= LCD_COLUMNS) {
            throw std::out_of_range(
                "Face: LCD column must be between 0 and 15"
            );
        }
        if (row >= LCD_ROWS) {
            throw std::out_of_range("Face: LCD row must be 0 or 1");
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
        if (i2cAddress < 0x03 || i2cAddress > 0x77) {
            throw std::out_of_range(
                "Face: I2C address must be a valid 7-bit address (0x03-0x77)"
            );
        }
    }

    // Configure Wire.begin(SDA, SCL) before calling begin().
    void begin() {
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

    // Display the literal two-line expression stored in a Pose.
    // No expression-name lookup or interpretation is performed.
    void displayExpression(
        const String& firstLine,
        const String& secondLine
    ) {
        requireInitialized();
        lcd.clear();

        lcd.setCursor(0, 0);
        lcd.print(firstLine.substring(0, LCD_COLUMNS));

        lcd.setCursor(0, 1);
        lcd.print(secondLine.substring(0, LCD_COLUMNS));
    }

    // General-purpose two-row text display.
    void display(const String& firstLine, const String& secondLine = "") {
        displayExpression(firstLine, secondLine);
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
