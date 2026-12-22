# Drivers

Hardware-facing wrappers. Drivers may depend on peripheral interfaces; models must not depend on drivers.

- `face.h`: 16x2 LCD face abstraction. It accepts one expression string and interprets the first newline as the row separator. It preserves a fixed-size display cache to skip unchanged characters.
- `pcf8574_lcd.h`: direct PCF8574-to-HD44780 transport. It batches Enable LOW/HIGH/LOW output states into one I²C transaction per 4-bit nibble (two transactions per LCD byte). It assumes the common mapping P0=RS, P1=RW, P2=Enable, P3=backlight, P4..P7=D4..D7 and positive backlight polarity.
- `servo_motor.h`: PCA9685 servo output driver. The application owns I2C/PCA9685 initialization and supplies the shared controller.

The application must call `Wire.begin(SDA, SCL)` before initializing the LCD driver. The PCF8574 backpack must support successive output bytes within a single I²C write transaction. The driver checks Wire transmission results and reports failures via exceptions.

Keep power sequencing, board pin configuration, and runtime scheduling in the application layer.
