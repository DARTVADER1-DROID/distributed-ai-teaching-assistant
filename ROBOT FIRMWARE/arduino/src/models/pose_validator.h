#pragma once

#include <Arduino.h>
#include <vector>
#include <stdexcept>
#include <cstring>
#include "pose.h"

// Shared domain limit used by the in-memory service and snapshot storage.
struct PoseLimits {
    enum : uint16_t { MAX_POSES = 14 };
};

// Contract consumed by services that need pose validation.
// Implementations can be replaced without changing PoseService.
class IPoseValidator {
public:
    virtual ~IPoseValidator() = default;

    virtual void validatePose(const Pose& pose) const = 0;
    virtual void validateCollection(const std::vector<Pose>& poses) const = 0;
};

// Default domain rules for the robot's pose model.
class DefaultPoseValidator final : public IPoseValidator {
private:
    static bool containsEmbeddedNull(const String& value) {
        return value.length() > 0 &&
            memchr(value.c_str(), '\0', value.length()) != nullptr;
    }

    static void validateText(const String& value, size_t maximumLength,
                             bool allowEmpty, const char* fieldName) {
        if (!allowEmpty && value.isEmpty()) {
            throw std::invalid_argument(fieldName);
        }
        if (value.length() > maximumLength) {
            throw std::length_error(fieldName);
        }
        if (containsEmbeddedNull(value)) {
            throw std::invalid_argument("PoseValidator: text cannot contain null bytes");
        }
    }

public:
    void validatePose(const Pose& pose) const override {
        validateText(pose.getName(), Pose::MAX_NAME_LENGTH, false,
                     "PoseValidator: invalid pose name");
        validateText(pose.getExpression(), Pose::MAX_EXPRESSION_LENGTH, true,
                     "PoseValidator: invalid pose expression");

        for (uint8_t channel = 0; channel < Pose::SERVO_COUNT; ++channel) {
            validateText(pose.getServoPosition(channel).getChannelName(),
                         ServoPosition::MAX_CHANNEL_NAME_LENGTH, false,
                         "PoseValidator: invalid servo channel name");
        }
    }

    void validateCollection(const std::vector<Pose>& poses) const override {
        if (poses.size() > PoseLimits::MAX_POSES) {
            throw std::length_error("PoseValidator: maximum of 14 poses reached");
        }

        for (size_t i = 0; i < poses.size(); ++i) {
            validatePose(poses[i]);
            for (size_t j = i + 1; j < poses.size(); ++j) {
                if (poses[i].getName() == poses[j].getName()) {
                    throw std::invalid_argument(
                        "PoseValidator: duplicate pose names in collection"
                    );
                }
            }
        }
    }
};
