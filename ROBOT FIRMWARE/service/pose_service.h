#pragma once

#include <Arduino.h>
#include <vector>
#include <stdexcept>
#include "../models/pose.h"

// Controls the in-memory collection of poses.
// This service manages pose data only; it does not move servos or drive the LCD.
class PoseService {
private:
    std::vector<Pose> poses;

    int findPoseIndex(const String& poseName) const {
        for (size_t i = 0; i < poses.size(); ++i) {
            if (poses[i].getName() == poseName) {
                return static_cast<int>(i);
            }
        }

        return -1;
    }

    static String validatePoseName(const String& value) {
        String candidate = value;
        candidate.trim();

        if (candidate.isEmpty()) {
            throw std::invalid_argument(
                "PoseService: pose name cannot be empty"
            );
        }

        return candidate;
    }

    int requirePoseIndex(const String& poseName) const {
        const String validName = validatePoseName(poseName);
        const int index = findPoseIndex(validName);

        if (index < 0) {
            throw std::out_of_range(
                "PoseService: requested pose does not exist"
            );
        }

        return index;
    }

public:
    PoseService() = default;

    // Create a pose with default servo angles and the model's default expression.
    // Pose names must be unique.
    void createPose(const String& poseName) {
        const String validName = validatePoseName(poseName);

        if (findPoseIndex(validName) >= 0) {
            throw std::invalid_argument(
                "PoseService: a pose with this name already exists"
            );
        }

        poses.emplace_back(validName);
    }

    // Store a complete pose. Its name must be set and unique.
    void addPose(const Pose& pose) {
        if (!pose.hasName()) {
            throw std::invalid_argument(
                "PoseService: cannot store a pose without a name"
            );
        }

        const String validName = validatePoseName(pose.getName());

        if (findPoseIndex(validName) >= 0) {
            throw std::invalid_argument(
                "PoseService: a pose with this name already exists"
            );
        }

        poses.push_back(pose);
    }

    // Return a read-only reference. It remains valid only until the collection
    // is modified in a way that reallocates or erases its elements.
    const Pose& getPose(const String& poseName) const {
        return poses[requirePoseIndex(poseName)];
    }

    const Pose& getPoseAt(size_t index) const {
        if (index >= poses.size()) {
            throw std::out_of_range(
                "PoseService: pose index is out of range"
            );
        }

        return poses[index];
    }

    // Replace a complete pose. The replacement may have a new name, provided
    // that name is not already used by another pose.
    void updatePose(const String& currentName, const Pose& updatedPose) {
        const int index = requirePoseIndex(currentName);

        if (!updatedPose.hasName()) {
            throw std::invalid_argument(
                "PoseService: updated pose must have a name"
            );
        }

        const String updatedName = validatePoseName(updatedPose.getName());
        const int duplicateIndex = findPoseIndex(updatedName);

        if (duplicateIndex >= 0 && duplicateIndex != index) {
            throw std::invalid_argument(
                "PoseService: another pose already uses the updated name"
            );
        }

        poses[static_cast<size_t>(index)] = updatedPose;
    }

    // Update one servo position without replacing the rest of the pose.
    void updateServoPosition(
        const String& poseName,
        uint8_t channel,
        const String& channelName,
        float angle
    ) {
        Pose& pose = poses[static_cast<size_t>(requirePoseIndex(poseName))];
        pose.addServoPosition(channel, channelName, angle);
    }

    // Update only the angle, retaining the servo channel's current name.
    void updateServoAngle(
        const String& poseName,
        uint8_t channel,
        float angle
    ) {
        Pose& pose = poses[static_cast<size_t>(requirePoseIndex(poseName))];
        pose.updateServoPosition(channel, angle);
    }

    void updateExpression(
        const String& poseName,
        const String& expression
    ) {
        Pose& pose = poses[static_cast<size_t>(requirePoseIndex(poseName))];
        pose.updateExpression(expression);
    }

    void deletePose(const String& poseName) {
        const int index = requirePoseIndex(poseName);
        poses.erase(poses.begin() + index);
    }

    bool poseExists(const String& poseName) const {
        const String validName = validatePoseName(poseName);
        return findPoseIndex(validName) >= 0;
    }

    size_t getPoseCount() const {
        return poses.size();
    }

    bool isEmpty() const {
        return poses.empty();
    }

    void deleteAllPoses() {
        poses.clear();
    }
};
