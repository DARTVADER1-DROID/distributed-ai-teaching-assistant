#pragma once

#include <Arduino.h>
#include "pcf8574_lcd.h"
#include <stdexcept>
#include <string.h>

// Hardware driver for a 16x2 I2C character LCD used as the robot's face.
class Face {
public:
    static constexpr uint8_t LCD_COLUMNS = 16;
    static constexpr uint8_t LCD_ROWS = 2;

private:
    Pcf8574Lcd lcd;
    bool initialized;
    char displayed[LCD_ROWS][LCD_COLUMNS] = {};
    bool displayCacheValid = false;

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

    void invalidateDisplayCache() {
        displayCacheValid = false;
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
        lcd.begin();
        lcd.backlight();
        lcd.clear();
        invalidateDisplayCache();
        initialized = true;
    }

    void print(const String& text, uint8_t column = 0, uint8_t row = 0) {
        requireInitialized();
        validatePosition(column, row);
        lcd.setCursor(column, row);
        const size_t available = LCD_COLUMNS - column;
        const size_t length = text.length() < available ? text.length() : available;
        lcd.print(text.c_str(), length);
        // print() can change physical display contents outside the frame cache.
        invalidateDisplayCache();
    }

    // Face interprets a single opaque expression. First newline separates rows.
    void displayExpression(const String& expression) {
        requireInitialized();

        char nextFrame[LCD_ROWS][LCD_COLUMNS];
        memset(nextFrame, ' ', sizeof(nextFrame));

        const char* input = expression.c_str();
        uint8_t row = 0;
        uint8_t column = 0;

        // Parse directly into a fixed-size frame; do not allocate temporary Strings.
        while (*input != '\0' && row < LCD_ROWS) {
            const char character = *input++;

            if (character == '\n') {
                ++row;
                column = 0;
                continue;
            }

            // Preserve embedded carriage returns, but strip a trailing CR
            // from CRLF input or from the end of the expression.
            if (character == '\r' &&
                (*input == '\n' || *input == '\0')) {
                continue;
            }

            if (column < LCD_COLUMNS) {
                nextFrame[row][column++] = character;
            }
        }

        // Write only contiguous ranges whose characters have changed.
        for (uint8_t currentRow = 0;
             currentRow < LCD_ROWS;
             ++currentRow) {
            uint8_t currentColumn = 0;

            while (currentColumn < LCD_COLUMNS) {
                while (currentColumn < LCD_COLUMNS &&
                       displayCacheValid &&
                       displayed[currentRow][currentColumn] ==
                           nextFrame[currentRow][currentColumn]) {
                    ++currentColumn;
                }

                if (currentColumn >= LCD_COLUMNS) {
                    break;
                }

                const uint8_t startColumn = currentColumn;
                lcd.setCursor(startColumn, currentRow);

                while (currentColumn < LCD_COLUMNS &&
                       (!displayCacheValid ||
                        displayed[currentRow][currentColumn] !=
                            nextFrame[currentRow][currentColumn])) {
                    lcd.write(static_cast<uint8_t>(
                        nextFrame[currentRow][currentColumn]));
                    ++currentColumn;
                }
            }
        }

        memcpy(displayed, nextFrame, sizeof(displayed));
        displayCacheValid = true;
    }

    void display(const String& expression) {
        displayExpression(expression);
    }

    void clear() {
        requireInitialized();
        lcd.clear();
        invalidateDisplayCache();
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
