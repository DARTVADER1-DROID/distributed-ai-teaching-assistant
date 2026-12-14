#pragma once

#include <Arduino.h>
#include <math.h>
#include <stdexcept>

// Stored servo configuration for a pose.
// This is pose data only; ServoMotor remains responsible for PCA9685 PWM.
struct ServoPosition {
    uint8_t channel;
    String channelName;
    float angle;

    ServoPosition()
        : channel(0), channelName(""), angle(90.0f) {
    }

    ServoPosition(uint8_t servoChannel, const String& name, float servoAngle)
        : channel(servoChannel), channelName(name), angle(servoAngle) {
    }
};

class Pose {
public:
    static constexpr uint8_t SERVO_COUNT = 8;
    static constexpr float DEFAULT_SERVO_ANGLE = 90.0f;

private:
    String name;
    ServoPosition servoPositions[SERVO_COUNT];
    String expression;

    static void validateChannel(uint8_t channel) {
        if (channel >= SERVO_COUNT) {
            throw std::out_of_range(
                "Pose: servo channel must be between 0 and 7"
            );
        }
    }

    static void validateAngle(float angle) {
        if (!isfinite(angle)) {
            throw std::invalid_argument(
                "Pose: servo angle must be a finite number"
            );
        }

        if (angle < 0.0f || angle > 180.0f) {
            throw std::out_of_range(
                "Pose: servo angle must be between 0 and 180 degrees"
            );
        }
    }

public:
    Pose() : name(""), expression("IDLE") {
        for (uint8_t channel = 0; channel < SERVO_COUNT; ++channel) {
            servoPositions[channel] = ServoPosition(
                channel,
                String("SERVO_") + String(channel),
                DEFAULT_SERVO_ANGLE
            );
        }
    }

    explicit Pose(const String& poseName) : Pose() {
        setName(poseName);
    }

    // Set or replace the pose name.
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

    // Add/configure a servo position in this pose.
    // Channel names are descriptive labels such as HEAD or LEFT_ARM.
    void addServoPosition(
        uint8_t channel,
        const String& channelName,
        float angle
    ) {
        validateChannel(channel);
        validateAngle(angle);

        String candidate = channelName;
        candidate.trim();

        if (candidate.isEmpty()) {
            throw std::invalid_argument(
                "Pose: servo channel name cannot be empty"
            );
        }

        servoPositions[channel] = ServoPosition(
            channel,
            candidate,
            angle
        );
    }

    // Update the angle of an already configured servo channel.
    void updateServoPosition(uint8_t channel, float angle) {
        validateChannel(channel);
        validateAngle(angle);
        servoPositions[channel].angle = angle;
    }

    // Compatibility alias for callers using the earlier method name.
    void setServoAngle(uint8_t channel, float angle) {
        updateServoPosition(channel, angle);
    }

    float getServoAngle(uint8_t channel) const {
        validateChannel(channel);
        return servoPositions[channel].angle;
    }

    const ServoPosition& getServoPosition(uint8_t channel) const {
        validateChannel(channel);
        return servoPositions[channel];
    }

    const ServoPosition* getServoPositions() const {
        return servoPositions;
    }

    // Store the expression identifier. PoseService will interpret it
    // and pass the corresponding LCD content to the Face hardware class.
    void updateExpression(const String& faceExpression) {
        String candidate = faceExpression;
        candidate.trim();

        if (candidate.isEmpty()) {
            throw std::invalid_argument(
                "Pose: face expression cannot be empty"
            );
        }

        expression = candidate;
    }

    void setFaceExpression(const String& faceExpression) {
        updateExpression(faceExpression);
    }

    const String& getExpression() const {
        return expression;
    }

    const String& getFaceExpression() const {
        return expression;
    }
};
