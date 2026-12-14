#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <vector>
#include <stdexcept>
#include <cstring>
#include "../models/pose.h"

// Controls the in-memory collection of poses and explicitly persists it to ESP32 NVS.
// This service manages pose data only; it does not move servos or drive the LCD.
class PoseService {
public:
    static constexpr uint16_t MAX_STORED_POSES = 64;

private:
    static constexpr uint8_t STORAGE_VERSION = 1;
    static constexpr size_t POSE_NAME_CAPACITY = 48;
    static constexpr size_t EXPRESSION_CAPACITY = 32;
    static constexpr size_t SERVO_NAME_CAPACITY = 24;

    // Fixed-size record avoids storing Arduino String object internals in flash.
    struct StoredPose {
        uint8_t version;
        char name[POSE_NAME_CAPACITY];
        char expression[EXPRESSION_CAPACITY];
        char servoNames[Pose::SERVO_COUNT][SERVO_NAME_CAPACITY];
        float servoAngles[Pose::SERVO_COUNT];
    };

    std::vector<Pose> poses;
    Preferences storage;
    bool storageReady = false;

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
            throw std::invalid_argument("PoseService: pose name cannot be empty");
        }
        return candidate;
    }

    int requirePoseIndex(const String& poseName) const {
        const String validName = validatePoseName(poseName);
        const int index = findPoseIndex(validName);

        if (index < 0) {
            throw std::out_of_range("PoseService: requested pose does not exist");
        }
        return index;
    }

    void requireStorageReady() const {
        if (!storageReady) {
            throw std::logic_error(
                "PoseService: call beginStorage() before using NVS storage"
            );
        }
    }

    static void copyToBuffer(
        char* destination,
        size_t capacity,
        const String& source,
        const char* fieldName
    ) {
        const size_t length = source.length();
        if (length == 0 || length >= capacity) {
            throw std::length_error(fieldName);
        }

        memcpy(destination, source.c_str(), length);
        destination[length] = '\0';
    }

    static bool isTerminated(const char* value, size_t capacity) {
        return memchr(value, '\0', capacity) != nullptr;
    }

    static String poseStorageKey(uint16_t index) {
        return String("p") + String(index);
    }

    static StoredPose serializePose(const Pose& pose) {
        if (!pose.hasName()) {
            throw std::invalid_argument(
                "PoseService: cannot persist a pose without a name"
            );
        }

        StoredPose record{};
        record.version = STORAGE_VERSION;

        copyToBuffer(
            record.name, sizeof(record.name), pose.getName(),
            "PoseService: pose name exceeds NVS record capacity"
        );
        copyToBuffer(
            record.expression, sizeof(record.expression), pose.getExpression(),
            "PoseService: expression exceeds NVS record capacity"
        );

        for (uint8_t channel = 0; channel < Pose::SERVO_COUNT; ++channel) {
            const ServoPosition& position = pose.getServoPosition(channel);
            copyToBuffer(
                record.servoNames[channel],
                sizeof(record.servoNames[channel]),
                position.getChannelName(),
                "PoseService: servo name exceeds NVS record capacity"
            );
            record.servoAngles[channel] = position.getAngle();
        }

        return record;
    }

    static Pose deserializePose(const StoredPose& record) {
        if (record.version != STORAGE_VERSION ||
            !isTerminated(record.name, sizeof(record.name)) ||
            !isTerminated(record.expression, sizeof(record.expression))) {
            throw std::runtime_error(
                "PoseService: invalid or unsupported NVS pose record"
            );
        }

        Pose pose{String(record.name)};
        pose.updateExpression(String(record.expression));

        for (uint8_t channel = 0; channel < Pose::SERVO_COUNT; ++channel) {
            if (!isTerminated(
                    record.servoNames[channel],
                    sizeof(record.servoNames[channel]))) {
                throw std::runtime_error(
                    "PoseService: corrupted servo name in NVS pose record"
                );
            }

            pose.addServoPosition(
                channel,
                String(record.servoNames[channel]),
                record.servoAngles[channel]
            );
        }

        return pose;
    }

public:
    PoseService() = default;

    // Open the NVS namespace. Call once during setup(), before save/load methods.
    void beginStorage() {
        if (storageReady) {
            return;
        }

        if (!storage.begin("robotposes", false)) {
            throw std::runtime_error(
                "PoseService: failed to open ESP32 NVS namespace"
            );
        }

        storageReady = true;
    }

    void endStorage() {
        if (storageReady) {
            storage.end();
            storageReady = false;
        }
    }

    // Persist the complete in-memory collection. Existing stored records are
    // replaced; the stored count is updated last.
    void saveToNVS() {
        requireStorageReady();

        if (poses.size() > MAX_STORED_POSES) {
            throw std::length_error(
                "PoseService: maximum number of stored poses is 64"
            );
        }

        const uint16_t oldCount = storage.getUShort("count", 0);

        for (uint16_t index = 0; index < poses.size(); ++index) {
            const StoredPose record = serializePose(poses[index]);
            const String key = poseStorageKey(index);

            if (storage.putBytes(key.c_str(), &record, sizeof(record)) != sizeof(record)) {
                throw std::runtime_error(
                    "PoseService: failed to write pose record to NVS"
                );
            }
        }

        // Remove records left over when the collection became smaller.
        for (uint16_t index = static_cast<uint16_t>(poses.size());
             index < oldCount && index < MAX_STORED_POSES;
             ++index) {
            const String key = poseStorageKey(index);
            storage.remove(key.c_str());
        }

        if (storage.putUShort("count", static_cast<uint16_t>(poses.size())) !=
            sizeof(uint16_t)) {
            throw std::runtime_error(
                "PoseService: failed to update NVS pose count"
            );
        }
    }

    // Replace the in-memory collection with the poses stored in NVS.
    void loadFromNVS() {
        requireStorageReady();

        const uint16_t count = storage.getUShort("count", 0);
        if (count > MAX_STORED_POSES) {
            throw std::runtime_error(
                "PoseService: NVS pose count is invalid"
            );
        }

        std::vector<Pose> loadedPoses;
        loadedPoses.reserve(count);

        for (uint16_t index = 0; index < count; ++index) {
            const String key = poseStorageKey(index);

            if (storage.getBytesLength(key.c_str()) != sizeof(StoredPose)) {
                throw std::runtime_error(
                    "PoseService: missing or invalid pose record in NVS"
                );
            }

            StoredPose record{};
            if (storage.getBytes(key.c_str(), &record, sizeof(record)) != sizeof(record)) {
                throw std::runtime_error(
                    "PoseService: failed to read pose record from NVS"
                );
            }

            Pose pose = deserializePose(record);
            for (const Pose& existing : loadedPoses) {
                if (existing.getName() == pose.getName()) {
                    throw std::runtime_error(
                        "PoseService: duplicate pose names found in NVS"
                    );
                }
            }
            loadedPoses.push_back(pose);
        }

        poses.swap(loadedPoses);
    }

    // Remove all persisted pose records without changing the current RAM collection.
    void clearNVS() {
        requireStorageReady();

        const uint16_t count = storage.getUShort("count", 0);
        if (count > MAX_STORED_POSES) {
            throw std::runtime_error(
                "PoseService: NVS pose count is invalid"
            );
        }

        for (uint16_t index = 0; index < count; ++index) {
            const String key = poseStorageKey(index);
            storage.remove(key.c_str());
        }

        if (storage.putUShort("count", 0) != sizeof(uint16_t)) {
            throw std::runtime_error(
                "PoseService: failed to clear NVS pose index"
            );
        }
    }

    void createPose(const String& poseName) {
        const String validName = validatePoseName(poseName);
        if (findPoseIndex(validName) >= 0) {
            throw std::invalid_argument(
                "PoseService: a pose with this name already exists"
            );
        }
        poses.emplace_back(validName);
    }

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

    const Pose& getPose(const String& poseName) const {
        return poses[requirePoseIndex(poseName)];
    }

    const Pose& getPoseAt(size_t index) const {
        if (index >= poses.size()) {
            throw std::out_of_range("PoseService: pose index is out of range");
        }
        return poses[index];
    }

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

    void updateServoPosition(
        const String& poseName,
        uint8_t channel,
        const String& channelName,
        float angle
    ) {
        Pose& pose = poses[static_cast<size_t>(requirePoseIndex(poseName))];
        pose.addServoPosition(channel, channelName, angle);
    }

    void updateServoAngle(const String& poseName, uint8_t channel, float angle) {
        Pose& pose = poses[static_cast<size_t>(requirePoseIndex(poseName))];
        pose.updateServoPosition(channel, angle);
    }

    void updateExpression(const String& poseName, const String& expression) {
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
