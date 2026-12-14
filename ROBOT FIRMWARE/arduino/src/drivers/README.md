# Drivers

Hardware-facing wrappers. Drivers may depend on peripheral libraries; models must not depend on drivers.

- `face.h`: 16x2 I2C LCD driver. It accepts one expression string and interprets the first newline as the row separator.
- `servo_motor.h`: PCA9685 servo output driver. The application owns I2C/PCA9685 initialization and supplies the shared controller.

Keep power sequencing, board pin configuration, and runtime scheduling in the application layer.
