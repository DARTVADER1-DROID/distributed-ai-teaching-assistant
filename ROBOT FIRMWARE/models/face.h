#pragma once

#include <Arduino.h>
#include <LiquidCrystal_I2C.h>
#include <stdexcept>
#include <string.h>

class Face {
public:
    static constexpr uint8_t LCD_COLUMNS = 16;
    static constexpr uint8_t LCD_ROWS = 2;

private:
    LiquidCrystal_I2C lcd;

    static String normalizeExpression(const String& expression) {
        String normalized = expression;
        normalized.trim();
        normalized.toUpperCase();

        if (normalized.isEmpty()) {
            throw std::invalid_argument("Face: expression cannot be empty");
        }

        return normalized;
    }

    void render(const char* label, const char* features) {
        lcd.clear();

        const size_t labelLength = strlen(label);
        const uint8_t labelColumn = (labelLength < LCD_COLUMNS)
            ? (LCD_COLUMNS - labelLength) / 2
            : 0;

        lcd.setCursor(labelColumn, 0);
        lcd.print(label);

        const size_t featureLength = strlen(features);
        const uint8_t featureColumn = (featureLength < LCD_COLUMNS)
            ? (LCD_COLUMNS - featureLength) / 2
            : 0;

        lcd.setCursor(featureColumn, 1);
        lcd.print(features);
    }

public:
    explicit Face(uint8_t i2cAddress = 0x27)
        : lcd(i2cAddress, LCD_COLUMNS, LCD_ROWS) {
    }

    // Call Wire.begin(SDA, SCL) before begin(), for example:
    // Wire.begin(21, 22);
    void begin() {
        lcd.init();
        lcd.backlight();
        setExpression("IDLE");
    }

    void setExpression(const String& expression) {
        const String normalized = normalizeExpression(expression);

        if (normalized == "IDLE") {
            render("IDLE", "o      o");
        } else if (normalized == "HAPPY") {
            render("HAPPY", "\\ ^_^ /");
        } else if (normalized == "LISTENING") {
            render("LISTENING", "( o   o )");
        } else if (normalized == "THINKING") {
            render("THINKING", "( o   ? )");
        } else if (normalized == "CONFUSED") {
            render("CONFUSED", "( @_@ )");
        } else if (normalized == "TALKING") {
            render("TALKING", "( o  O  o )");
        } else if (normalized == "SLEEPING") {
            render("SLEEPING", "(-.-) zZ");
        } else if (normalized == "ERROR") {
            render("ERROR", "( x   x )");
        } else {
            throw std::invalid_argument(
                "Face: unsupported expression. Supported: IDLE, HAPPY, "
                "LISTENING, THINKING, CONFUSED, TALKING, SLEEPING, ERROR"
            );
        }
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
    }
};
