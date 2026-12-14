#pragma once

#include <Arduino.h>
#include <LiquidCrystal_I2C.h>

class Face {
public:
    static constexpr uint8_t LCD_COLUMNS = 16;
    static constexpr uint8_t LCD_ROWS = 2;

private:
    LiquidCrystal_I2C lcd;

public:
    explicit Face(uint8_t i2cAddress = 0x27)
        : lcd(i2cAddress, LCD_COLUMNS, LCD_ROWS) {
    }

    // Initialize after configuring the I2C bus with Wire.begin().
    void begin() {
        lcd.init();
        lcd.backlight();
        lcd.clear();
    }

    // Print text at a specific LCD position.
    void print(const String& text, uint8_t column = 0, uint8_t row = 0) {
        if (column >= LCD_COLUMNS || row >= LCD_ROWS) {
            return;
        }

        lcd.setCursor(column, row);
        lcd.print(text);
    }

    // Replace the contents of both LCD rows.
    void display(const String& firstLine, const String& secondLine = "") {
        lcd.clear();

        lcd.setCursor(0, 0);
        lcd.print(firstLine.substring(0, LCD_COLUMNS));

        lcd.setCursor(0, 1);
        lcd.print(secondLine.substring(0, LCD_COLUMNS));
    }

    void clear() {
        lcd.clear();
    }

    void setBacklight(bool enabled) {
        if (enabled) {
            lcd.backlight();
        } else {
            lcd.noBacklight();
        }
    };
};
