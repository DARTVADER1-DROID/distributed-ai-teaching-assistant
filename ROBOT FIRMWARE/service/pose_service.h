#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <vector>
#include <stdexcept>
#include <cstring>
#include "../models/pose.h"

class PoseService {
public:
    static constexpr uint16_t MAX_POSES = 64;

private:
    static constexpr uint8_t STORAGE_VERSION = 2;
    static constexpr size_t NAME_SIZE = 48;
    static constexpr size_t EXPRESSION_LINE_SIZE = Pose::LCD_LINE_LENGTH + 1;
    static constexpr size_t SERVO_NAME_SIZE = 24;

    struct StoredPose {
        uint8_t version;
        char name[NAME_SIZE];
        char expressionLine1[EXPRESSION_LINE_SIZE];
        char expressionLine2[EXPRESSION_LINE_SIZE];
        char servoNames[Pose::SERVO_COUNT][SERVO_NAME_SIZE];
        float angles[Pose::SERVO_COUNT];
    };

    std::vector<Pose> poses;
    Preferences nvs;
    bool storageOpen = false;

    int findIndex(const String& name) const {
        for (size_t i = 0; i < poses.size(); ++i) {
            if (poses[i].getName() == name) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    int requireIndex(const String& name) const {
        String key = name;
        key.trim();
        if (key.isEmpty()) {
            throw std::invalid_argument("PoseService: pose name is empty");
        }

        const int index = findIndex(key);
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

    static void copyText(char* target, size_t size, const String& value) {
        if (value.length() >= size) {
            throw std::length_error(
                "PoseService: text exceeds NVS storage capacity"
            );
        }
        memcpy(target, value.c_str(), value.length() + 1);
    }

    static bool validText(const char* value, size_t size) {
        return memchr(value, '\0', size) != nullptr;
    }

    static String storageKey(uint16_t index) {
        return String("p") + String(index);
    }

    static StoredPose encode(const Pose& pose) {
        StoredPose record{};
        record.version = STORAGE_VERSION;

        copyText(record.name, sizeof(record.name), pose.getName());
        copyText(record.expressionLine1, sizeof(record.expressionLine1),
                 pose.getExpressionLine1());
        copyText(record.expressionLine2, sizeof(record.expressionLine2),
                 pose.getExpressionLine2());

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
            !validText(record.name, sizeof(record.name)) ||
            record.name[0] == '\0' ||
            !validText(record.expressionLine1, sizeof(record.expressionLine1)) ||
            !validText(record.expressionLine2, sizeof(record.expressionLine2))) {
            throw std::runtime_error("PoseService: invalid NVS pose record");
        }

        Pose pose{String(record.name)};
        pose.updateExpression(
            String(record.expressionLine1),
            String(record.expressionLine2)
        );

        for (uint8_t i = 0; i < Pose::SERVO_COUNT; ++i) {
            if (!validText(record.servoNames[i], sizeof(record.servoNames[i])) ||
                record.servoNames[i][0] == '\0') {
                throw std::runtime_error("PoseService: invalid NVS servo name");
            }
            pose.addServoPosition(
                i,
                String(record.servoNames[i]),
                record.angles[i]
            );
        }
        return pose;
    }

public:
    PoseService() = default;

    void beginStorage() {
        if (!storageOpen) {
            if (!nvs.begin("robotposes", false)) {
                throw std::runtime_error("PoseService: cannot open NVS");
            }
            storageOpen = true;
        }
    }

    void endStorage() {
        if (storageOpen) {
            nvs.end();
            storageOpen = false;
        }
    }

    void saveToNVS() {
        requireStorage();
        if (poses.size() > MAX_POSES) {
            throw std::length_error("PoseService: maximum of 64 poses exceeded");
        }

        const uint16_t oldCount = nvs.getUShort("count", 0);

        for (uint16_t i = 0; i < poses.size(); ++i) {
            const StoredPose record = encode(poses[i]);
            const String key = storageKey(i);
            if (nvs.putBytes(key.c_str(), &record, sizeof(record)) != sizeof(record)) {
                throw std::runtime_error("PoseService: NVS write failed");
            }
        }

        for (uint16_t i = poses.size(); i < oldCount && i < MAX_POSES; ++i) {
            const String key = storageKey(i);
            nvs.remove(key.c_str());
        }

        if (nvs.putUShort("count", poses.size()) != sizeof(uint16_t)) {
            throw std::runtime_error("PoseService: failed to save pose count");
        }
    }

    void loadFromNVS() {
        requireStorage();

        const uint16_t count = nvs.getUShort("count", 0);
        if (count > MAX_POSES) {
            throw std::runtime_error("PoseService: invalid NVS pose count");
        }

        std::vector<Pose> loaded;
        loaded.reserve(count);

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
            const String key = storageKey(i);
            nvs.remove(key.c_str());
        }

        if (nvs.putUShort("count", 0) != sizeof(uint16_t)) {
            throw std::runtime_error("PoseService: failed to clear NVS index");
        }
    }

    void createPose(const String& name) {
        String validName = name;
        validName.trim();

        if (validName.isEmpty()) {
            throw std::invalid_argument("PoseService: pose name is empty");
        }
        if (validName.length() >= NAME_SIZE) {
            throw std::length_error("PoseService: pose name exceeds 47 characters");
        }
        if (findIndex(validName) >= 0) {
            throw std::invalid_argument("PoseService: pose already exists");
        }
        if (poses.size() >= MAX_POSES) {
            throw std::length_error("PoseService: maximum of 64 poses reached");
        }
        poses.emplace_back(validName);
    }

    void addPose(const Pose& pose) {
        if (!pose.hasName()) {
            throw std::invalid_argument("PoseService: pose must have a name");
        }
        if (pose.getName().length() >= NAME_SIZE) {
            throw std::length_error("PoseService: pose name exceeds storage capacity");
        }
        if (findIndex(pose.getName()) >= 0) {
            throw std::invalid_argument("PoseService: pose already exists");
        }
        if (poses.size() >= MAX_POSES) {
            throw std::length_error("PoseService: maximum of 64 poses reached");
        }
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
        if (!updatedPose.hasName()) {
            throw std::invalid_argument("PoseService: updated pose must have a name");
        }

        const int duplicate = findIndex(updatedPose.getName());
        if (duplicate >= 0 && duplicate != index) {
            throw std::invalid_argument("PoseService: updated name is already used");
        }
        poses[index] = updatedPose;
    }

    void updateServoPosition(
        const String& name,
        uint8_t channel,
        const String& channelName,
        float angle
    ) {
        poses[requireIndex(name)].addServoPosition(channel, channelName, angle);
    }

    void updateServoAngle(const String& name, uint8_t channel, float angle) {
        poses[requireIndex(name)].updateServoPosition(channel, angle);
    }

    // The pose name selects the instance; both strings are literal LCD rows.
    void updateExpression(
        const String& poseName,
        const String& firstLine,
        const String& secondLine
    ) {
        poses[requireIndex(poseName)].updateExpression(firstLine, secondLine);
    }

    void deletePose(const String& name) {
        poses.erase(poses.begin() + requireIndex(name));
    }

    bool poseExists(const String& name) const {
        String key = name;
        key.trim();
        if (key.isEmpty()) {
            throw std::invalid_argument("PoseService: pose name is empty");
        }
        return findIndex(key) >= 0;
    }

    size_t getPoseCount() const { return poses.size(); }
    bool isEmpty() const { return poses.empty(); }
    void deleteAllPoses() { poses.clear(); }
};
