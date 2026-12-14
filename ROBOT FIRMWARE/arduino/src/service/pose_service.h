#pragma once

#include <Arduino.h>
#include <vector>
#include <stdexcept>
#include <cstring>
#include "../models/pose.h"
#include "../models/pose_validator.h"

// Owns only the in-memory pose collection and its CRUD rules.
// Validation is supplied through IPoseValidator; no storage or hardware.
class PoseService {
public:
    static constexpr uint16_t MAX_POSES = PoseLimits::MAX_POSES;

private:
    const IPoseValidator& poseValidator;
    std::vector<Pose> poses;

    static String normalizedName(const String& value) {
        String name = value;
        name.trim();
        if (name.isEmpty()) {
            throw std::invalid_argument("PoseService: pose name cannot be empty");
        }
        if (name.length() > Pose::MAX_NAME_LENGTH) {
            throw std::length_error("PoseService: pose name must not exceed 47 bytes");
        }
        if (memchr(name.c_str(), '\0', name.length()) != nullptr) {
            throw std::invalid_argument("PoseService: pose name cannot contain null bytes");
        }
        return name;
    }

    int findIndex(const String& normalized) const {
        for (size_t i = 0; i < poses.size(); ++i) {
            if (poses[i].getName() == normalized) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    int requireIndex(const String& value) const {
        const int index = findIndex(normalizedName(value));
        if (index < 0) {
            throw std::out_of_range("PoseService: pose not found");
        }
        return index;
    }

    void validateCollection(const std::vector<Pose>& collection) const {
        poseValidator.validateCollection(collection);
    }

public:
    explicit PoseService(const IPoseValidator& validator)
        : poseValidator(validator) {
        poses.reserve(MAX_POSES);
    }

    PoseService(const PoseService&) = delete;
    PoseService& operator=(const PoseService&) = delete;

    void createPose(const String& value) {
        const String name = normalizedName(value);
        if (findIndex(name) >= 0) {
            throw std::invalid_argument("PoseService: pose already exists");
        }
        if (poses.size() >= MAX_POSES) {
            throw std::length_error("PoseService: maximum of 14 poses reached");
        }
        Pose newPose(name);
        poseValidator.validatePose(newPose);
        poses.push_back(newPose);
    }

    void addPose(const Pose& pose) {
        poseValidator.validatePose(pose);
        if (findIndex(pose.getName()) >= 0) {
            throw std::invalid_argument("PoseService: pose already exists");
        }
        if (poses.size() >= MAX_POSES) {
            throw std::length_error("PoseService: maximum of 14 poses reached");
        }
        poses.push_back(pose);
    }

    // Transactional collection replacement: invalid input leaves current state intact.
    void replaceAll(const std::vector<Pose>& replacement) {
        validateCollection(replacement);
        std::vector<Pose> next;
        next.reserve(MAX_POSES);
        next.insert(next.end(), replacement.begin(), replacement.end());
        poses.swap(next);
    }

    const std::vector<Pose>& getAllPoses() const {
        return poses;
    }

    const Pose& getPose(const String& name) const {
        return poses[requireIndex(name)];
    }

    const Pose& getPoseAt(size_t index) const {
        if (index >= poses.size()) {
            throw std::out_of_range("PoseService: pose index out of range");
        }
        return poses[index];
    }

    void updatePose(const String& currentName, const Pose& updatedPose) {
        const int index = requireIndex(currentName);
        poseValidator.validatePose(updatedPose);
        const int duplicate = findIndex(updatedPose.getName());
        if (duplicate >= 0 && duplicate != index) {
            throw std::invalid_argument("PoseService: updated name is already used");
        }
        poses[index] = updatedPose;
    }

    void updateServoPosition(const String& name, uint8_t channel,
                             const String& channelName, float angle) {
        const int index = requireIndex(name);
        Pose updated = poses[index];
        updated.addServoPosition(channel, channelName, angle);
        poseValidator.validatePose(updated);
        poses[index] = updated;
    }

    void updateServoAngle(const String& name, uint8_t channel, float angle) {
        const int index = requireIndex(name);
        Pose updated = poses[index];
        updated.updateServoPosition(channel, angle);
        poseValidator.validatePose(updated);
        poses[index] = updated;
    }

    void updateExpression(const String& poseName, const String& expression) {
        const int index = requireIndex(poseName);
        Pose updated = poses[index];
        updated.updateExpression(expression);
        poseValidator.validatePose(updated);
        poses[index] = updated;
    }

    void deletePose(const String& name) {
        poses.erase(poses.begin() + requireIndex(name));
    }

    bool poseExists(const String& value) const {
        return findIndex(normalizedName(value)) >= 0;
    }

    size_t getPoseCount() const { return poses.size(); }
    bool isEmpty() const { return poses.empty(); }
    void deleteAllPoses() { poses.clear(); }
};
