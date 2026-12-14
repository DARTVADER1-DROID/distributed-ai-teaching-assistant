#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <vector>
#include <stdexcept>
#include <cstring>
#include "../models/pose.h"

// Owns the in-memory pose collection and its explicit NVS persistence.
class PoseService {
public:
    static constexpr uint16_t MAX_POSES = 14;

private:
    static constexpr uint8_t STORAGE_VERSION = 3;
    static constexpr size_t NAME_SIZE = Pose::MAX_NAME_LENGTH + 1;
    static constexpr size_t EXPRESSION_SIZE = Pose::MAX_EXPRESSION_LENGTH + 1;
    static constexpr size_t SERVO_NAME_SIZE = ServoPosition::MAX_CHANNEL_NAME_LENGTH + 1;

    struct StoredPose {
        uint8_t version;
        char name[NAME_SIZE];
        char expression[EXPRESSION_SIZE];
        char servoNames[Pose::SERVO_COUNT][SERVO_NAME_SIZE];
        float angles[Pose::SERVO_COUNT];
    };

    std::vector<Pose> poses;
    Preferences nvs;
    bool storageOpen = false;

    static String normalizedName(const String& value) {
        String name = value;
        name.trim();
        if (name.isEmpty()) {
            throw std::invalid_argument("PoseService: pose name cannot be empty");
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
        const String name = normalizedName(value);
        const int index = findIndex(name);
        if (index < 0) {
            throw std::out_of_range("PoseService: pose not found");
        }
        return index;
    }

    void requireStorage() const {
        if (!storageOpen) {
            throw std::logic_error("PoseService: call beginStorage() first");
        }
    }

    static void validateForStorage(const Pose& pose) {
        if (!pose.hasName()) {
            throw std::invalid_argument("PoseService: pose must have a name");
        }
        if (pose.getName().length() > Pose::MAX_NAME_LENGTH) {
            throw std::length_error("PoseService: pose name must not exceed 47 bytes");
        }
        if (pose.getExpression().length() > Pose::MAX_EXPRESSION_LENGTH) {
            throw std::length_error("PoseService: expression must not exceed 63 bytes");
        }

        for (uint8_t i = 0; i < Pose::SERVO_COUNT; ++i) {
            if (pose.getServoPosition(i).getChannelName().length() >
                ServoPosition::MAX_CHANNEL_NAME_LENGTH) {
                throw std::length_error("PoseService: servo channel name must not exceed 23 bytes");
            }
        }
    }

    static void copyText(char* target, size_t capacity, const String& value) {
        const size_t length = value.length();
        if (length >= capacity) {
            throw std::length_error("PoseService: text exceeds NVS field capacity");
        }
        memcpy(target, value.c_str(), length + 1);
    }

    static bool hasTerminator(const char* value, size_t capacity) {
        return memchr(value, '\0', capacity) != nullptr;
    }

    static String storageKey(uint16_t index) {
        return String("p") + String(index);
    }

    static void requireCapacity(size_t requestedCount) {
        if (requestedCount > MAX_POSES) {
            const String message = String("PoseService: maximum of ") +
                String(MAX_POSES) + " poses reached";
            throw std::length_error(message.c_str());
        }
    }

    static StoredPose encode(const Pose& pose) {
        validateForStorage(pose);
        StoredPose record{};
        record.version = STORAGE_VERSION;
        copyText(record.name, sizeof(record.name), pose.getName());
        copyText(record.expression, sizeof(record.expression), pose.getExpression());

        for (uint8_t i = 0; i < Pose::SERVO_COUNT; ++i) {
            const ServoPosition& servo = pose.getServoPosition(i);
            copyText(record.servoNames[i], sizeof(record.servoNames[i]),
                     servo.getChannelName());
            record.angles[i] = servo.getAngle();
        }
        return record;
    }

    static Pose decode(const StoredPose& record) {
        if (record.version != STORAGE_VERSION ||
            !hasTerminator(record.name, sizeof(record.name)) ||
            record.name[0] == '\0' ||
            !hasTerminator(record.expression, sizeof(record.expression))) {
            throw std::runtime_error("PoseService: invalid NVS pose record");
        }

        Pose pose{String(record.name)};
        pose.updateExpression(String(record.expression));

        for (uint8_t i = 0; i < Pose::SERVO_COUNT; ++i) {
            if (!hasTerminator(record.servoNames[i], sizeof(record.servoNames[i])) ||
                record.servoNames[i][0] == '\0') {
                throw std::runtime_error("PoseService: invalid NVS servo name");
            }
            pose.addServoPosition(i, String(record.servoNames[i]), record.angles[i]);
        }
        validateForStorage(pose);
        return pose;
    }

    void removeStoredPose(uint16_t index) {
        const String key = storageKey(index);
        if (nvs.isKey(key.c_str()) && !nvs.remove(key.c_str())) {
            throw std::runtime_error("PoseService: failed to remove an NVS pose");
        }
    }

public:
    PoseService() {
        // Allocate once to avoid repeated vector growth and heap fragmentation.
        poses.reserve(MAX_POSES);
    }

    PoseService(const PoseService&) = delete;
    PoseService& operator=(const PoseService&) = delete;

    void beginStorage() {
        if (storageOpen) {
            return;
        }
        if (!nvs.begin("robotposes", false)) {
            throw std::runtime_error("PoseService: cannot open NVS namespace");
        }
        storageOpen = true;
    }

    void endStorage() {
        if (!storageOpen) {
            return;
        }
        nvs.end();
        storageOpen = false;
    }

    // Persist the current RAM snapshot. Call explicitly after a group of edits.
    void saveToNVS() {
        requireStorage();
        requireCapacity(poses.size());
        const uint16_t oldCount = nvs.getUShort("count", 0);
        if (oldCount > MAX_POSES) {
            throw std::runtime_error("PoseService: invalid existing NVS pose count");
        }

        // Encode everything before touching flash, so validation cannot leave a
        // partially updated set of records.
        std::vector<StoredPose> records;
        records.reserve(poses.size());
        for (const Pose& pose : poses) {
            records.push_back(encode(pose));
        }

        for (uint16_t i = 0; i < records.size(); ++i) {
            const String key = storageKey(i);
            if (nvs.putBytes(key.c_str(), &records[i], sizeof(StoredPose)) !=
                sizeof(StoredPose)) {
                throw std::runtime_error("PoseService: NVS write failed");
            }
        }

        // Commit the new visible record count before cleaning obsolete keys.
        // A reset during cleanup can leave harmless orphaned keys, not missing
        // records referenced by the active count.
        if (nvs.putUShort("count", static_cast<uint16_t>(records.size())) !=
            sizeof(uint16_t)) {
            throw std::runtime_error("PoseService: failed to save pose count");
        }

        for (uint16_t i = static_cast<uint16_t>(records.size()); i < oldCount; ++i) {
            removeStoredPose(i);
        }
    }

    // Loads into a temporary collection; current RAM state survives a bad record.
    void loadFromNVS() {
        requireStorage();
        const uint16_t count = nvs.getUShort("count", 0);
        if (count > MAX_POSES) {
            throw std::runtime_error("PoseService: invalid NVS pose count");
        }

        std::vector<Pose> loaded;
        loaded.reserve(MAX_POSES);

        for (uint16_t i = 0; i < count; ++i) {
            const String key = storageKey(i);
            if (nvs.getBytesLength(key.c_str()) != sizeof(StoredPose)) {
                throw std::runtime_error("PoseService: missing or damaged NVS pose");
            }

            StoredPose record{};
            if (nvs.getBytes(key.c_str(), &record, sizeof(record)) != sizeof(record)) {
                throw std::runtime_error("PoseService: NVS read failed");
            }

            Pose pose = decode(record);
            for (const Pose& existing : loaded) {
                if (existing.getName() == pose.getName()) {
                    throw std::runtime_error("PoseService: duplicate pose in NVS");
                }
            }
            loaded.push_back(pose);
        }
        poses.swap(loaded);
    }

    void clearNVS() {
        requireStorage();
        const uint16_t count = nvs.getUShort("count", 0);
        if (count > MAX_POSES) {
            throw std::runtime_error("PoseService: invalid NVS pose count");
        }
        for (uint16_t i = 0; i < count; ++i) {
            removeStoredPose(i);
        }
        if (nvs.putUShort("count", 0) != sizeof(uint16_t)) {
            throw std::runtime_error("PoseService: failed to clear NVS index");
        }
    }

    void createPose(const String& value) {
        const String name = normalizedName(value);
        if (name.length() > Pose::MAX_NAME_LENGTH) {
            throw std::length_error("PoseService: pose name must not exceed 47 bytes");
        }
        if (findIndex(name) >= 0) {
            throw std::invalid_argument("PoseService: pose already exists");
        }
        requireCapacity(poses.size() + 1);
        poses.emplace_back(name);
    }

    void addPose(const Pose& pose) {
        validateForStorage(pose);
        if (findIndex(pose.getName()) >= 0) {
            throw std::invalid_argument("PoseService: pose already exists");
        }
        requireCapacity(poses.size() + 1);
        poses.push_back(pose);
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
        validateForStorage(updatedPose);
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
        validateForStorage(updated);
        poses[index] = updated;
    }

    void updateServoAngle(const String& name, uint8_t channel, float angle) {
        const int index = requireIndex(name);
        Pose updated = poses[index];
        updated.updateServoPosition(channel, angle);
        validateForStorage(updated);
        poses[index] = updated;
    }

    // The expression remains opaque; display interpretation belongs to the caller.
    void updateExpression(const String& poseName, const String& expression) {
        const int index = requireIndex(poseName);
        Pose updated = poses[index];
        updated.updateExpression(expression);
        validateForStorage(updated);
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
