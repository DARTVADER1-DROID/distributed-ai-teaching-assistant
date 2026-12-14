#pragma once

#include <Arduino.h>
#include <Adafruit_PWMServoDriver.h>
#include <math.h>
#include <stdexcept>

class ServoMotor {
private:
    Adafruit_PWMServoDriver& pca9685;

    static constexpr uint8_t PCA9685_CHANNEL_COUNT = 16;
    static constexpr uint16_t MIN_PULSE_US = 500;
    static constexpr uint16_t MAX_PULSE_US = 2500;
    static constexpr uint16_t PWM_PERIOD_US = 20000; // 50 Hz
    static constexpr float RESET_ANGLE = 90.0f;

    static void validateChannel(uint8_t channel) {
        if (channel >= PCA9685_CHANNEL_COUNT) {
            throw std::out_of_range(
                "ServoMotor: PCA9685 channel must be between 0 and 15"
            );
        }
    }

    static void validateAngle(float angle) {
        if (!isfinite(angle)) {
            throw std::invalid_argument(
                "ServoMotor: angle must be a finite number"
            );
        }

        if (angle < 0.0f || angle > 180.0f) {
            throw std::out_of_range(
                "ServoMotor: angle must be between 0 and 180 degrees"
            );
        }
    }

public:
    explicit ServoMotor(Adafruit_PWMServoDriver& controller)
        : pca9685(controller) {
    }

    // Set the requested angle on a PCA9685 channel.
    void setAngle(float angle, uint8_t channel) {
        validateChannel(channel);
        validateAngle(angle);

        const uint16_t pulseWidthUs = MIN_PULSE_US +
            static_cast<uint16_t>(
                (MAX_PULSE_US - MIN_PULSE_US) * (angle / 180.0f)
            );

        const uint16_t pwmTicks =
            static_cast<uint32_t>(pulseWidthUs) * 4096UL /
            PWM_PERIOD_US;

        pca9685.setPWM(channel, 0, pwmTicks);
    }

    // Return the selected servo to its neutral position.
    void resetAngle(uint8_t channel) {
        setAngle(RESET_ANGLE, channel);
    }
};
