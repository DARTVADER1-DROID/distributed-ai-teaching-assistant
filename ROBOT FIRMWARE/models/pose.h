#pragma once

#include <Arduino.h>
#include <math.h>
#include <stdexcept>

// Stores one servo's configuration inside a pose.
class ServoPosition {
private:
    uint8_t channel;
    String channelName;
    float angle;

    static void validateChannel(uint8_t value) {
        if (value >= PoseChannelLimit()) {
            throw std::out_of_range(
                "ServoPosition: channel must be between 0 and 7"
            );
        }
    }

    static void validateAngle(float value) {
        if (!isfinite(value)) {
            throw std::invalid_argument(
                "ServoPosition: angle must be finite"
            );
        }
        if (value < 0.0f || value > 180.0f) {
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

    ServoPosition(uint8_t servoChannel, const String& name, float servoAngle)
        : channel(servoChannel),
          channelName(validateName(name)),
          angle(servoAngle) {
        validateChannel(servoChannel);
        validateAngle(servoAngle);
    }

    uint8_t getChannel() const { return channel; }
    const String& getChannelName() const { return channelName; }
    float getAngle() const { return angle; }

    void setAngle(float value) {
        validateAngle(value);
        angle = value;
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

    static String validateName(const String& value) {
        String candidate = value;
        candidate.trim();
        if (candidate.isEmpty()) {
            throw std::invalid_argument("Pose: name cannot be empty");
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
    Pose() : name(""), expression("") {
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
        name = validateName(poseName);
    }

    const String& getName() const { return name; }
    bool hasName() const { return !name.isEmpty(); }

    void addServoPosition(
        uint8_t channel,
        const String& channelName,
        float angle
    ) {
        validateChannel(channel);
        servoPositions[channel] = ServoPosition(channel, channelName, angle);
    }

    void updateServoPosition(uint8_t channel, float angle) {
        validateChannel(channel);
        servoPositions[channel].setAngle(angle);
    }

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

    // Store one display-agnostic expression value. The display handles its meaning.
    void updateExpression(const String& value) { expression = value; }
    void setExpression(const String& value) { updateExpression(value); }
    const String& getExpression() const { return expression; }
};
