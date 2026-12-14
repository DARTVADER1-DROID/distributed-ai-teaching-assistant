#pragma once

#include <Arduino.h>
#include <Adafruit_PWMServoDriver.h>

class ServoMotor {
private:
    Adafruit_PWMServoDriver& pca9685;

    static constexpr uint16_t MIN_PULSE_US = 500;
    static constexpr uint16_t MAX_PULSE_US = 2500;
    static constexpr uint16_t PWM_PERIOD_US = 20000; // 50 Hz
    static constexpr float RESET_ANGLE = 90.0f;

public:
    explicit ServoMotor(Adafruit_PWMServoDriver& controller)
        : pca9685(controller) {
    }

    void setAngle(float angle, uint8_t channel) {
        if (channel > 15) {
            return;
        }

        angle = constrain(angle, 0.0f, 180.0f);

        const uint16_t pulseWidthUs = MIN_PULSE_US +
            static_cast<uint16_t>(
                (MAX_PULSE_US - MIN_PULSE_US) * (angle / 180.0f)
            );

        const uint16_t pwmTicks =
            static_cast<uint32_t>(pulseWidthUs) * 4096UL /
            PWM_PERIOD_US;

        pca9685.setPWM(channel, 0, pwmTicks);
    }

    void resetAngle(uint8_t channel) {
        setAngle(RESET_ANGLE, channel);
    }
};
