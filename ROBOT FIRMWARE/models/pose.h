#pragma once

#include <Arduino.h>

class Pose {
public:
    static constexpr uint8_t SERVO_COUNT = 8;
    static constexpr float DEFAULT_SERVO_ANGLE = 90.0f;

private:
    String name;
    float servoAngles[SERVO_COUNT];
    String faceExpression;

public:
    Pose() : name(""), faceExpression("IDLE") {
        for (uint8_t channel = 0; channel < SERVO_COUNT; ++channel) {
            servoAngles[channel] = DEFAULT_SERVO_ANGLE;
        }
    }

    void setName(const String& poseName) {
        name = poseName;
    }

    const String& getName() const {
        return name;
    }

    bool setServoAngle(uint8_t channel, float angle) {
        if (channel >= SERVO_COUNT) {
            return false;
        }

        servoAngles[channel] = constrain(angle, 0.0f, 180.0f);
        return true;
    }

    float getServoAngle(uint8_t channel) const {
        if (channel >= SERVO_COUNT) {
            return DEFAULT_SERVO_ANGLE;
        }

        return servoAngles[channel];
    }

    const float* getServoAngles() const {
        return servoAngles;
    }

    void setFaceExpression(const String& expression) {
        faceExpression = expression;
    }

    const String& getFaceExpression() const {
        return faceExpression;
    }
};
