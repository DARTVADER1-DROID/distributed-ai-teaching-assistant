#pragma once

#include <Arduino.h>
#include <math.h>
#include <stdexcept>

class Pose {
public:
    static constexpr uint8_t SERVO_COUNT = 8;
    static constexpr float DEFAULT_SERVO_ANGLE = 90.0f;

private:
    String name;
    float servoAngles[SERVO_COUNT];
    String faceExpression;

    static void validateChannel(uint8_t channel) {
        if (channel >= SERVO_COUNT) {
            throw std::out_of_range("Pose: servo channel must be between 0 and 7");
        }
    }

public:
    Pose() : name(""), faceExpression("IDLE") {
        for (uint8_t channel = 0; channel < SERVO_COUNT; ++channel) {
            servoAngles[channel] = DEFAULT_SERVO_ANGLE;
        }
    }

    explicit Pose(const String& poseName) : Pose() {
        setName(poseName);
    }

    void setName(const String& poseName) {
        String candidate = poseName;
        candidate.trim();

        if (candidate.isEmpty()) {
            throw std::invalid_argument("Pose: name cannot be empty");
        }

        name = candidate;
    }

    const String& getName() const {
        return name;
    }

    bool hasName() const {
        return !name.isEmpty();
    }

    void setServoAngle(uint8_t channel, float angle) {
        validateChannel(channel);

        if (!isfinite(angle)) {
            throw std::invalid_argument("Pose: servo angle must be a finite number");
        }

        if (angle < 0.0f || angle > 180.0f) {
            throw std::out_of_range("Pose: servo angle must be between 0 and 180 degrees");
        }

        servoAngles[channel] = angle;
    }

    float getServoAngle(uint8_t channel) const {
        validateChannel(channel);
        return servoAngles[channel];
    }

    const float* getServoAngles() const {
        return servoAngles;
    }

    void setFaceExpression(const String& expression) {
        String candidate = expression;
        candidate.trim();

        if (candidate.isEmpty()) {
            throw std::invalid_argument("Pose: face expression cannot be empty");
        }

        faceExpression = candidate;
    }

    const String& getFaceExpression() const {
        return faceExpression;
    }
};
