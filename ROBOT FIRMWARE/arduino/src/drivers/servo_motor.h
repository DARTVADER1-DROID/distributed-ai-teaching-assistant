#pragma once

#include <Arduino.h>
#include <Adafruit_PWMServoDriver.h>
#include <math.h>
#include <stdexcept>

// PCA9685-backed servo output driver. PCA9685 initialization is application-owned.
class ServoMotor {
public:
    static constexpr uint8_t PCA9685_CHANNEL_COUNT = 16;
    static constexpr uint16_t DEFAULT_MIN_PULSE_US = 500;
    static constexpr uint16_t DEFAULT_MAX_PULSE_US = 2500;
    static constexpr uint16_t DEFAULT_FREQUENCY_HZ = 50;
    static constexpr float MIN_ANGLE = 0.0f;
    static constexpr float MAX_ANGLE = 180.0f;
    static constexpr float RESET_ANGLE = 90.0f;

private:
    Adafruit_PWMServoDriver& controller;
    uint16_t minPulseUs;
    uint16_t maxPulseUs;

    void validateChannel(uint8_t channel) const {
        if (channel >= PCA9685_CHANNEL_COUNT) {
            throw std::out_of_range("ServoMotor: PCA9685 channel must be between 0 and 15");
        }
    }

    static void validateAngle(float angle) {
        if (!isfinite(angle)) {
            throw std::invalid_argument("ServoMotor: angle must be finite");
        }
        if (angle < MIN_ANGLE || angle > MAX_ANGLE) {
            throw std::out_of_range("ServoMotor: angle must be between 0 and 180 degrees");
        }
    }

    void validatePulseRange(uint16_t minimum, uint16_t maximum) const {
        if (minimum == 0 || maximum <= minimum || maximum >= 20000) {
            throw std::invalid_argument("ServoMotor: invalid pulse-width range");
        }
    }

public:
    explicit ServoMotor(
        Adafruit_PWMServoDriver& pca9685,
        uint16_t minimumPulseUs = DEFAULT_MIN_PULSE_US,
        uint16_t maximumPulseUs = DEFAULT_MAX_PULSE_US
    )
        : controller(pca9685),
          minPulseUs(minimumPulseUs),
          maxPulseUs(maximumPulseUs) {
        validatePulseRange(minPulseUs, maxPulseUs);
    }

    // angle is in degrees; channel is the PCA9685 output channel.
    void setAngle(float angle, uint8_t channel) {
        validateChannel(channel);
        validateAngle(angle);

        const uint32_t pulseWidthUs = minPulseUs +
            static_cast<uint32_t>(
                (maxPulseUs - minPulseUs) * (angle / 180.0f)
            );
        const uint32_t scaledTicks =
            pulseWidthUs * 4096UL * DEFAULT_FREQUENCY_HZ;
        const uint16_t pwmTicks = static_cast<uint16_t>(
            (scaledTicks + 500000UL) / 1000000UL
        );
        if (controller.setPWM(channel, 0, pwmTicks) != 0) {
            throw std::runtime_error("ServoMotor: PCA9685 PWM write failed");
        }
    }

    void resetAngle(uint8_t channel) {
        setAngle(RESET_ANGLE, channel);
    }
};
