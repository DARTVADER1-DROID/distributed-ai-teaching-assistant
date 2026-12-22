#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <vector>
#include <stdexcept>
#include <cstring>
#include "../models/pose_validator.h"
#include "snapshot_codec.h"

// Owns NVS access, snapshot persistence, verification, and v3 migration.
class PoseStorage {
private:
    static constexpr uint8_t LEGACY_STORAGE_VERSION = 3;
    static constexpr size_t NAME_SIZE = Pose::MAX_NAME_LENGTH + 1;
    static constexpr size_t EXPRESSION_SIZE = Pose::MAX_EXPRESSION_LENGTH + 1;
    static constexpr size_t SERVO_NAME_SIZE =
        ServoPosition::MAX_CHANNEL_NAME_LENGTH + 1;

    struct LegacyStoredPose {
        uint8_t version;
        char name[NAME_SIZE];
        char expression[EXPRESSION_SIZE];
        char servoNames[Pose::SERVO_COUNT][SERVO_NAME_SIZE];
        float angles[Pose::SERVO_COUNT];
    };

    Preferences nvs;
    bool storageOpen = false;
    bool legacyMigrationPerformed = false;

    void requireOpen() const {
        if (!storageOpen) {
            throw std::logic_error("PoseStorage: call begin() first");
        }
    }

    bool hasLegacyStorage() {
        if (nvs.isKey("count")) {
            return true;
        }
        for (uint16_t i = 0; i < 64; ++i) {
            const String key = String("p") + String(i);
            if (nvs.isKey(key.c_str())) {
                return true;
            }
        }
        return false;
    }

    static Pose decodeLegacy(const LegacyStoredPose& record) {
        if (record.version != LEGACY_STORAGE_VERSION ||
            memchr(record.name, '\0', sizeof(record.name)) == nullptr ||
            record.name[0] == '\0' ||
            memchr(record.expression, '\0', sizeof(record.expression)) == nullptr) {
            throw std::runtime_error("PoseStorage: invalid legacy version-3 pose");
        }

        Pose pose{String(record.name)};
        pose.updateExpression(String(record.expression));

        for (uint8_t channel = 0; channel < Pose::SERVO_COUNT; ++channel) {
            if (memchr(record.servoNames[channel], '\0',
                       sizeof(record.servoNames[channel])) == nullptr ||
                record.servoNames[channel][0] == '\0') {
                throw std::runtime_error("PoseStorage: invalid legacy servo name");
            }
            pose.addServoPosition(channel, String(record.servoNames[channel]),
                                  record.angles[channel]);
        }
        const DefaultPoseValidator validator;
        validator.validatePose(pose);
        return pose;
    }

    uint32_t currentGeneration() {
        if (!nvs.isKey("snapshot")) {
            if (hasLegacyStorage()) {
                throw std::runtime_error(
                    "PoseStorage: version-3 data detected; load it before saving"
                );
            }
            return 0;
        }

        const size_t length = nvs.getBytesLength("snapshot");
        if (length == 0 || length > SnapshotCodec::MAX_SNAPSHOT_SIZE) {
            throw std::runtime_error("PoseStorage: existing snapshot has invalid size");
        }

        std::vector<uint8_t> bytes(length);
        if (nvs.getBytes("snapshot", bytes.data(), length) != length) {
            throw std::runtime_error("PoseStorage: cannot read existing snapshot");
        }

        std::vector<Pose> verified;
        uint32_t generation = 0;
        SnapshotCodec::decode(bytes, verified, generation);
        return generation;
    }

    void writeSnapshot(const std::vector<Pose>& collection, uint32_t generation) {
        const std::vector<uint8_t> bytes = SnapshotCodec::encode(collection, generation);
        if (nvs.putBytes("snapshot", bytes.data(), bytes.size()) != bytes.size()) {
            throw std::runtime_error("PoseStorage: snapshot write failed");
        }

        const size_t readbackLength = nvs.getBytesLength("snapshot");
        if (readbackLength != bytes.size()) {
            throw std::runtime_error("PoseStorage: snapshot read-back size mismatch");
        }

        std::vector<uint8_t> readback(readbackLength);
        if (nvs.getBytes("snapshot", readback.data(), readbackLength) != readbackLength) {
            throw std::runtime_error("PoseStorage: snapshot read-back failed");
        }
        if (memcmp(bytes.data(), readback.data(), bytes.size()) != 0) {
            throw std::runtime_error("PoseStorage: snapshot read-back mismatch");
        }

        std::vector<Pose> verified;
        uint32_t verifiedGeneration = 0;
        SnapshotCodec::decode(readback, verified, verifiedGeneration);
        if (verifiedGeneration != generation || verified.size() != collection.size()) {
            throw std::runtime_error("PoseStorage: snapshot verification failed");
        }
    }

    void migrateLegacyStorage(std::vector<Pose>& loaded) {
        if (nvs.isKey("snapshot")) {
            throw std::logic_error("PoseStorage: snapshot already exists; migration is not needed");
        }
        if (!hasLegacyStorage()) {
            throw std::runtime_error("PoseStorage: no legacy version-3 data found");
        }

        const uint16_t count = nvs.getUShort("count", 0);
        if (count > SnapshotCodec::MAX_POSES) {
            throw std::runtime_error(
                "PoseStorage: legacy pose count exceeds current limit; data preserved"
            );
        }

        std::vector<Pose> migrated;
        migrated.reserve(SnapshotCodec::MAX_POSES);

        for (uint16_t i = 0; i < count; ++i) {
            const String key = String("p") + String(i);
            if (nvs.getBytesLength(key.c_str()) != sizeof(LegacyStoredPose)) {
                throw std::runtime_error("PoseStorage: missing or damaged legacy pose");
            }

            LegacyStoredPose record{};
            if (nvs.getBytes(key.c_str(), &record, sizeof(record)) != sizeof(record)) {
                throw std::runtime_error("PoseStorage: legacy NVS read failed");
            }

            Pose pose = decodeLegacy(record);
            for (const Pose& existing : migrated) {
                if (existing.getName() == pose.getName()) {
                    throw std::runtime_error("PoseStorage: duplicate legacy pose name");
                }
            }
            migrated.push_back(pose);
        }

        if (count == 0) {
            for (uint16_t i = 0; i < 64; ++i) {
                const String key = String("p") + String(i);
                if (nvs.isKey(key.c_str())) {
                    throw std::runtime_error(
                        "PoseStorage: orphaned legacy records detected; data preserved"
                    );
                }
            }
        }

        writeSnapshot(migrated, 1);
        loaded.swap(migrated);
        legacyMigrationPerformed = true;
    }

public:
    PoseStorage() = default;
    PoseStorage(const PoseStorage&) = delete;
    PoseStorage& operator=(const PoseStorage&) = delete;

    void begin() {
        if (storageOpen) {
            return;
        }
        if (!nvs.begin("robotposes", false)) {
            throw std::runtime_error("PoseStorage: cannot open NVS namespace");
        }
        storageOpen = true;
    }

    void end() {
        if (!storageOpen) {
            return;
        }
        nvs.end();
        storageOpen = false;
    }

    void save(const std::vector<Pose>& poses) {
        requireOpen();
        const DefaultPoseValidator validator;
        validator.validateCollection(poses);
        const uint32_t nextGeneration = currentGeneration() + 1U;
        writeSnapshot(poses, nextGeneration);
    }

    // Output is replaced only after a complete snapshot or migration succeeds.
    void load(std::vector<Pose>& output) {
        requireOpen();
        legacyMigrationPerformed = false;

        if (!nvs.isKey("snapshot")) {
            std::vector<Pose> loaded;
            if (hasLegacyStorage()) {
                migrateLegacyStorage(loaded);
            }
            output.swap(loaded);
            return;
        }

        const size_t length = nvs.getBytesLength("snapshot");
        if (length == 0 || length > SnapshotCodec::MAX_SNAPSHOT_SIZE) {
            throw std::runtime_error("PoseStorage: invalid snapshot size");
        }

        std::vector<uint8_t> bytes(length);
        if (nvs.getBytes("snapshot", bytes.data(), length) != length) {
            throw std::runtime_error("PoseStorage: snapshot read failed");
        }

        std::vector<Pose> loaded;
        uint32_t generation = 0;
        SnapshotCodec::decode(bytes, loaded, generation);
        output.swap(loaded);
    }

    // Writes a verified empty snapshot; old v3 keys remain as recovery backup.
    void clear() {
        requireOpen();
        uint32_t generation = 0;

        if (nvs.isKey("snapshot")) {
            const size_t length = nvs.getBytesLength("snapshot");
            if (length > 0 && length <= SnapshotCodec::MAX_SNAPSHOT_SIZE) {
                std::vector<uint8_t> bytes(length);
                if (nvs.getBytes("snapshot", bytes.data(), length) == length) {
                    std::vector<Pose> previous;
                    try {
                        SnapshotCodec::decode(bytes, previous, generation);
                    } catch (const std::exception&) {
                        generation = 0;
                    }
                }
            }
        }

        const std::vector<Pose> empty;
        writeSnapshot(empty, generation + 1U);
    }

    bool wasLegacyMigrationPerformed() const {
        return legacyMigrationPerformed;
    }
};
