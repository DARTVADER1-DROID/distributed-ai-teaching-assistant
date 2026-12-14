#pragma once

#include <Arduino.h>
#include <math.h>
#include <stdexcept>

// A value object describing one servo's position inside a pose.
// It stores configuration only; it does not generate PWM.
class ServoPosition {
private:
    uint8_t channel;
    String channelName;
    float angle;

    static void validateChannel(uint8_t servoChannel) {
        if (servoChannel >= PoseChannelLimit()) {
            throw std::out_of_range(
                "ServoPosition: channel must be between 0 and 7"
            );
        }
    }

    static void validateAngle(float servoAngle) {
        if (!isfinite(servoAngle)) {
            throw std::invalid_argument(
                "ServoPosition: angle must be a finite number"
            );
        }

        if (servoAngle < 0.0f || servoAngle > 180.0f) {
            throw std::out_of_range(
                "ServoPosition: angle must be between 0 and 180 degrees"
            );
        }
    }

    static constexpr uint8_t PoseChannelLimit() {
        return 8;
    }

    static String validateName(const String& value) {
        String candidate = value;
        candidate.trim();

        if (candidate.isEmpty()) {
            throw std::invalid_argument(
                "ServoPosition: channel name cannot be empty"
            );
        }

        return candidate;
    }

public:
    ServoPosition()
        : channel(0), channelName("SERVO_0"), angle(90.0f) {
    }

    ServoPosition(
        uint8_t servoChannel,
        const String& name,
        float servoAngle
    )
        : channel(servoChannel),
          channelName(validateName(name)),
          angle(servoAngle) {
        validateChannel(servoChannel);
        validateAngle(servoAngle);
    }

    uint8_t getChannel() const {
        return channel;
    }

    const String& getChannelName() const {
        return channelName;
    }

    float getAngle() const {
        return angle;
    }

    void setAngle(float servoAngle) {
        validateAngle(servoAngle);
        angle = servoAngle;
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

    static String validateText(const String& value, const char* fieldName) {
        String candidate = value;
        candidate.trim();

        if (candidate.isEmpty()) {
            throw std::invalid_argument(fieldName);
        }

        return candidate;
    }

    static void validateChannel(uint8_t channel) {
        if (channel >= SERVO_COUNT) {
            throw std::out_of_range(
                "Pose: servo channel must be between 0 and 7"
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

    void setName(const String& poseName) {
        name = validateText(poseName, "Pose: name cannot be empty");
    }

    const String& getName() const {
        return name;
    }

    bool hasName() const {
        return !name.isEmpty();
    }

    // Add or replace the stored configuration for one servo channel.
    void addServoPosition(
        uint8_t channel,
        const String& channelName,
        float angle
    ) {
        validateChannel(channel);

        const ServoPosition candidate(channel, channelName, angle);

        // Channel is the identity; adding it again intentionally replaces it.
        servoPositions[channel] = candidate;
    }

    // Change only the angle while preserving the channel's descriptive name.
    void updateServoPosition(uint8_t channel, float angle) {
        validateChannel(channel);
        servoPositions[channel].setAngle(angle);
    }

    // Backward-compatible method name.
    void setServoAngle(uint8_t channel, float angle) {
        updateServoPosition(channel, angle);
    }

    float getServoAngle(uint8_t channel) const {
        validateChannel(channel);
        return servoPositions[channel].getAngle();
    }

    const ServoPosition& getServoPosition(uint8_t channel) const {
        validateChannel(channel);
        return servoPositions[channel];
    }

    const ServoPosition* getServoPositions() const {
        return servoPositions;
    }

    void updateExpression(const String& faceExpression) {
        expression = validateText(
            faceExpression,
            "Pose: face expression cannot be empty"
        );
    }

    // Backward-compatible method name.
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
