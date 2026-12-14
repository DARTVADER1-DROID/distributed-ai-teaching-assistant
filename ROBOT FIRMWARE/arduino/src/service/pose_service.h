#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <vector>
#include <stdexcept>
#include <cstring>
#include <limits>
#include "../models/pose.h"

// Owns the in-memory pose collection and its explicit NVS persistence.
class PoseService {
public:
    static constexpr uint16_t MAX_POSES = 14;

private:
    static constexpr uint16_t STORAGE_VERSION = 4;
    static constexpr uint8_t LEGACY_STORAGE_VERSION = 3;
    static constexpr size_t NAME_SIZE = Pose::MAX_NAME_LENGTH + 1;
    static constexpr size_t EXPRESSION_SIZE = Pose::MAX_EXPRESSION_LENGTH + 1;
    static constexpr size_t SERVO_NAME_SIZE = ServoPosition::MAX_CHANNEL_NAME_LENGTH + 1;

    static constexpr size_t SNAPSHOT_HEADER_SIZE = 16;
    static constexpr size_t SNAPSHOT_CRC_SIZE = 4;
    static constexpr size_t MAX_RECORD_SIZE =
        1 + Pose::MAX_NAME_LENGTH +
        1 + Pose::MAX_EXPRESSION_LENGTH +
        Pose::SERVO_COUNT * (1 + ServoPosition::MAX_CHANNEL_NAME_LENGTH + 4);
    static constexpr size_t MAX_SNAPSHOT_SIZE =
        SNAPSHOT_HEADER_SIZE + SNAPSHOT_CRC_SIZE + MAX_POSES * MAX_RECORD_SIZE;

    static_assert(sizeof(float) == sizeof(uint32_t),
                  "PoseService requires 32-bit float storage");
    static_assert(std::numeric_limits<float>::is_iec559,
                  "PoseService requires IEEE-754 float storage");

    // This layout is retained solely to read the previous version-3 format.
    // Do not use it for new writes.
    struct LegacyStoredPose {
        uint8_t version;
        char name[NAME_SIZE];
        char expression[EXPRESSION_SIZE];
        char servoNames[Pose::SERVO_COUNT][SERVO_NAME_SIZE];
        float angles[Pose::SERVO_COUNT];
    };

    class SnapshotReader {
    private:
        const uint8_t* data;
        size_t length;
        size_t offset;

        void require(size_t amount) const {
            if (amount > length - offset) {
                throw std::runtime_error("PoseService: truncated NVS snapshot");
            }
        }

    public:
        SnapshotReader(const uint8_t* bytes, size_t size, size_t start = 0)
            : data(bytes), length(size), offset(start) {
            if (start > size) {
                throw std::runtime_error("PoseService: invalid snapshot offset");
            }
        }

        uint8_t readU8() {
            require(1);
            return data[offset++];
        }

        uint16_t readU16() {
            const uint16_t value =
                static_cast<uint16_t>(readU8()) |
                (static_cast<uint16_t>(readU8()) << 8);
            return value;
        }

        uint32_t readU32() {
            const uint32_t b0 = readU8();
            const uint32_t b1 = readU8();
            const uint32_t b2 = readU8();
            const uint32_t b3 = readU8();
            return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
        }

        String readText(size_t maximumLength, bool allowEmpty) {
            const size_t textLength = readU8();
            if (textLength > maximumLength || textLength >= EXPRESSION_SIZE) {
                throw std::runtime_error("PoseService: invalid snapshot text length");
            }
            require(textLength);

            char text[EXPRESSION_SIZE];
            if (textLength > 0) {
                memcpy(text, data + offset, textLength);
            }
            offset += textLength;
            text[textLength] = '\0';

            if (memchr(text, '\0', textLength) != nullptr) {
                throw std::runtime_error("PoseService: embedded null in snapshot text");
            }

            String result(text);
            if (!allowEmpty && result.isEmpty()) {
                throw std::runtime_error("PoseService: empty required snapshot text");
            }
            return result;
        }

        size_t position() const { return offset; }
    };

    std::vector<Pose> poses;
    Preferences nvs;
    bool storageOpen = false;
    bool legacyMigrationPerformed = false;

    static void appendU8(std::vector<uint8_t>& output, uint8_t value) {
        output.push_back(value);
    }

    static void appendU16(std::vector<uint8_t>& output, uint16_t value) {
        appendU8(output, static_cast<uint8_t>(value));
        appendU8(output, static_cast<uint8_t>(value >> 8));
    }

    static void appendU32(std::vector<uint8_t>& output, uint32_t value) {
        appendU8(output, static_cast<uint8_t>(value));
        appendU8(output, static_cast<uint8_t>(value >> 8));
        appendU8(output, static_cast<uint8_t>(value >> 16));
        appendU8(output, static_cast<uint8_t>(value >> 24));
    }

    static uint32_t readU32At(const std::vector<uint8_t>& data, size_t offset) {
        if (offset > data.size() || data.size() - offset < 4) {
            throw std::runtime_error("PoseService: truncated snapshot checksum");
        }
        return static_cast<uint32_t>(data[offset]) |
            (static_cast<uint32_t>(data[offset + 1]) << 8) |
            (static_cast<uint32_t>(data[offset + 2]) << 16) |
            (static_cast<uint32_t>(data[offset + 3]) << 24);
    }

    static uint32_t calculateCrc32(const uint8_t* data, size_t length) {
        uint32_t crc = 0xFFFFFFFFUL;
        for (size_t i = 0; i < length; ++i) {
            crc ^= data[i];
            for (uint8_t bit = 0; bit < 8; ++bit) {
                crc = (crc & 1U)
                    ? ((crc >> 1) ^ 0xEDB88320UL)
                    : (crc >> 1);
            }
        }
        return ~crc;
    }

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
            throw std::invalid_argument("PoseService: text cannot contain null bytes");
        }
    }

    static void appendText(std::vector<uint8_t>& output, const String& value,
                           size_t maximumLength, bool allowEmpty,
                           const char* fieldName) {
        validateText(value, maximumLength, allowEmpty, fieldName);
        const size_t length = value.length();
        appendU8(output, static_cast<uint8_t>(length));
        const char* bytes = value.c_str();
        output.insert(output.end(), bytes, bytes + length);
    }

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
        validateText(pose.getName(), Pose::MAX_NAME_LENGTH, false,
                     "PoseService: invalid pose name");
        validateText(pose.getExpression(), Pose::MAX_EXPRESSION_LENGTH, true,
                     "PoseService: invalid pose expression");

        for (uint8_t i = 0; i < Pose::SERVO_COUNT; ++i) {
            validateText(pose.getServoPosition(i).getChannelName(),
                         ServoPosition::MAX_CHANNEL_NAME_LENGTH, false,
                         "PoseService: invalid servo channel name");
        }
    }

    static void requireCapacity(size_t requestedCount) {
        if (requestedCount > MAX_POSES) {
            const String message = String("PoseService: maximum of ") +
                String(MAX_POSES) + " poses reached";
            throw std::length_error(message.c_str());
        }
    }

    static void validateUniqueNames(const std::vector<Pose>& collection) {
        requireCapacity(collection.size());
        for (size_t i = 0; i < collection.size(); ++i) {
            validateForStorage(collection[i]);
            for (size_t j = i + 1; j < collection.size(); ++j) {
                if (collection[i].getName() == collection[j].getName()) {
                    throw std::invalid_argument(
                        "PoseService: duplicate pose names in snapshot"
                    );
                }
            }
        }
    }

    static std::vector<uint8_t> serializeSnapshot(
        const std::vector<Pose>& collection, uint32_t generation) {
        validateUniqueNames(collection);

        std::vector<uint8_t> payload;
        payload.reserve(collection.size() * MAX_RECORD_SIZE);

        for (const Pose& pose : collection) {
            appendText(payload, pose.getName(), Pose::MAX_NAME_LENGTH, false,
                       "PoseService: invalid pose name");
            appendText(payload, pose.getExpression(), Pose::MAX_EXPRESSION_LENGTH,
                       true, "PoseService: invalid pose expression");

            for (uint8_t channel = 0; channel < Pose::SERVO_COUNT; ++channel) {
                const ServoPosition& servo = pose.getServoPosition(channel);
                appendText(payload, servo.getChannelName(),
                           ServoPosition::MAX_CHANNEL_NAME_LENGTH, false,
                           "PoseService: invalid servo channel name");

                uint32_t angleBits = 0;
                const float angle = servo.getAngle();
                memcpy(&angleBits, &angle, sizeof(angleBits));
                appendU32(payload, angleBits);
            }
        }

        if (payload.size() > MAX_POSES * MAX_RECORD_SIZE) {
            throw std::length_error("PoseService: snapshot payload exceeds limit");
        }

        std::vector<uint8_t> snapshot;
        snapshot.reserve(SNAPSHOT_HEADER_SIZE + payload.size() + SNAPSHOT_CRC_SIZE);
        appendU8(snapshot, 'R');
        appendU8(snapshot, 'P');
        appendU8(snapshot, 'O');
        appendU8(snapshot, 'S');
        appendU16(snapshot, STORAGE_VERSION);
        appendU32(snapshot, generation);
        appendU16(snapshot, static_cast<uint16_t>(collection.size()));
        appendU32(snapshot, static_cast<uint32_t>(payload.size()));
        snapshot.insert(snapshot.end(), payload.begin(), payload.end());

        const uint32_t checksum = calculateCrc32(snapshot.data(), snapshot.size());
        appendU32(snapshot, checksum);

        if (snapshot.size() > MAX_SNAPSHOT_SIZE) {
            throw std::length_error("PoseService: snapshot exceeds storage limit");
        }
        return snapshot;
    }

    static void decodeSnapshot(const std::vector<uint8_t>& snapshot,
                               std::vector<Pose>& decoded,
                               uint32_t& generation) {
        if (snapshot.size() < SNAPSHOT_HEADER_SIZE + SNAPSHOT_CRC_SIZE ||
            snapshot.size() > MAX_SNAPSHOT_SIZE) {
            throw std::runtime_error("PoseService: invalid NVS snapshot size");
        }

        const uint32_t storedCrc = readU32At(snapshot, snapshot.size() - SNAPSHOT_CRC_SIZE);
        const uint32_t calculatedCrc =
            calculateCrc32(snapshot.data(), snapshot.size() - SNAPSHOT_CRC_SIZE);
        if (storedCrc != calculatedCrc) {
            throw std::runtime_error("PoseService: NVS snapshot checksum mismatch");
        }

        SnapshotReader reader(snapshot.data(), snapshot.size());
        if (reader.readU8() != 'R' || reader.readU8() != 'P' ||
            reader.readU8() != 'O' || reader.readU8() != 'S') {
            throw std::runtime_error("PoseService: invalid NVS snapshot magic");
        }

        if (reader.readU16() != STORAGE_VERSION) {
            throw std::runtime_error("PoseService: unsupported NVS snapshot version");
        }

        generation = reader.readU32();
        const uint16_t count = reader.readU16();
        const uint32_t payloadLength = reader.readU32();

        if (count > MAX_POSES ||
            payloadLength != snapshot.size() - SNAPSHOT_HEADER_SIZE - SNAPSHOT_CRC_SIZE) {
            throw std::runtime_error("PoseService: invalid NVS snapshot header");
        }

        const size_t payloadEnd = SNAPSHOT_HEADER_SIZE + payloadLength;
        std::vector<Pose> temporary;
        temporary.reserve(MAX_POSES);

        for (uint16_t i = 0; i < count; ++i) {
            const String name = reader.readText(Pose::MAX_NAME_LENGTH, false);
            const String expression =
                reader.readText(Pose::MAX_EXPRESSION_LENGTH, true);
            Pose pose(name);
            pose.updateExpression(expression);

            for (uint8_t channel = 0; channel < Pose::SERVO_COUNT; ++channel) {
                const String channelName =
                    reader.readText(ServoPosition::MAX_CHANNEL_NAME_LENGTH, false);
                const uint32_t angleBits = reader.readU32();
                float angle = 0.0f;
                memcpy(&angle, &angleBits, sizeof(angle));
                pose.addServoPosition(channel, channelName, angle);
            }

            validateForStorage(pose);
            for (const Pose& existing : temporary) {
                if (existing.getName() == pose.getName()) {
                    throw std::runtime_error("PoseService: duplicate pose in NVS snapshot");
                }
            }
            temporary.push_back(pose);
        }

        if (reader.position() != payloadEnd) {
            throw std::runtime_error("PoseService: unexpected snapshot payload length");
        }
        decoded.swap(temporary);
    }

    bool hasLegacyStorage() const {
        if (nvs.isKey("count")) {
            return true;
        }
        // The previous implementation used keys p0 through p63.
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
            throw std::runtime_error("PoseService: invalid legacy version-3 pose");
        }

        Pose pose{String(record.name)};
        pose.updateExpression(String(record.expression));

        for (uint8_t channel = 0; channel < Pose::SERVO_COUNT; ++channel) {
            if (memchr(record.servoNames[channel], '\0',
                       sizeof(record.servoNames[channel])) == nullptr ||
                record.servoNames[channel][0] == '\0') {
                throw std::runtime_error("PoseService: invalid legacy servo name");
            }
            pose.addServoPosition(channel, String(record.servoNames[channel]),
                                  record.angles[channel]);
        }
        validateForStorage(pose);
        return pose;
    }

    uint32_t currentGeneration() {
        if (!nvs.isKey("snapshot")) {
            if (hasLegacyStorage()) {
                throw std::runtime_error(
                    "PoseService: version-3 data detected; call migrateLegacyStorage() first"
                );
            }
            return 0;
        }

        const size_t length = nvs.getBytesLength("snapshot");
        if (length == 0 || length > MAX_SNAPSHOT_SIZE) {
            throw std::runtime_error("PoseService: existing NVS snapshot has invalid size");
        }

        std::vector<uint8_t> bytes(length);
        if (nvs.getBytes("snapshot", bytes.data(), length) != length) {
            throw std::runtime_error("PoseService: cannot read existing NVS snapshot");
        }

        std::vector<Pose> verified;
        uint32_t generation = 0;
        decodeSnapshot(bytes, verified, generation);
        return generation;
    }

    void writeSnapshot(const std::vector<Pose>& collection, uint32_t generation) {
        const std::vector<uint8_t> bytes = serializeSnapshot(collection, generation);
        if (nvs.putBytes("snapshot", bytes.data(), bytes.size()) != bytes.size()) {
            throw std::runtime_error("PoseService: NVS snapshot write failed");
        }

        const size_t readbackLength = nvs.getBytesLength("snapshot");
        if (readbackLength != bytes.size()) {
            throw std::runtime_error("PoseService: NVS snapshot read-back size mismatch");
        }

        std::vector<uint8_t> readback(readbackLength);
        if (nvs.getBytes("snapshot", readback.data(), readbackLength) != readbackLength) {
            throw std::runtime_error("PoseService: NVS snapshot read-back failed");
        }
        if (memcmp(bytes.data(), readback.data(), bytes.size()) != 0) {
            throw std::runtime_error("PoseService: NVS snapshot read-back mismatch");
        }

        std::vector<Pose> verified;
        uint32_t verifiedGeneration = 0;
        decodeSnapshot(readback, verified, verifiedGeneration);
        if (verifiedGeneration != generation || verified.size() != collection.size()) {
            throw std::runtime_error("PoseService: NVS snapshot verification failed");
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

    // Persist the complete collection as one versioned NVS blob.
    void saveToNVS() {
        requireStorage();
        requireCapacity(poses.size());

        const uint32_t previousGeneration = currentGeneration();
        const uint32_t nextGeneration = previousGeneration + 1U;
        writeSnapshot(poses, nextGeneration);
    }

    // Loads into a temporary collection; current RAM state survives a bad snapshot.
    void loadFromNVS() {
        requireStorage();
        legacyMigrationPerformed = false;

        if (!nvs.isKey("snapshot")) {
            if (hasLegacyStorage()) {
                // Upgrade old per-record storage automatically on first boot.
                // The migration verifies the snapshot and retains legacy keys.
                migrateLegacyStorage();
                return;
            }
            poses.clear();
            return;
        }

        const size_t length = nvs.getBytesLength("snapshot");
        if (length == 0 || length > MAX_SNAPSHOT_SIZE) {
            throw std::runtime_error("PoseService: invalid NVS snapshot size");
        }

        std::vector<uint8_t> bytes(length);
        if (nvs.getBytes("snapshot", bytes.data(), length) != length) {
            throw std::runtime_error("PoseService: NVS snapshot read failed");
        }

        std::vector<Pose> loaded;
        uint32_t generation = 0;
        decodeSnapshot(bytes, loaded, generation);
        poses.swap(loaded);
    }

    // Explicit one-time migration. Legacy records remain in NVS as a backup.
    void migrateLegacyStorage() {
        requireStorage();
        if (nvs.isKey("snapshot")) {
            throw std::logic_error("PoseService: snapshot already exists; migration is not needed");
        }
        if (!hasLegacyStorage()) {
            throw std::runtime_error("PoseService: no legacy version-3 data found");
        }

        const uint16_t count = nvs.getUShort("count", 0);
        if (count > MAX_POSES) {
            throw std::runtime_error(
                "PoseService: legacy pose count exceeds current limit; data preserved"
            );
        }

        std::vector<Pose> migrated;
        migrated.reserve(MAX_POSES);

        for (uint16_t i = 0; i < count; ++i) {
            const String key = String("p") + String(i);
            if (nvs.getBytesLength(key.c_str()) != sizeof(LegacyStoredPose)) {
                throw std::runtime_error("PoseService: missing or damaged legacy pose");
            }

            LegacyStoredPose record{};
            if (nvs.getBytes(key.c_str(), &record, sizeof(record)) != sizeof(record)) {
                throw std::runtime_error("PoseService: legacy NVS read failed");
            }

            Pose pose = decodeLegacy(record);
            for (const Pose& existing : migrated) {
                if (existing.getName() == pose.getName()) {
                    throw std::runtime_error("PoseService: duplicate legacy pose name");
                }
            }
            migrated.push_back(pose);
        }

        // A non-empty legacy namespace with a zero count may contain orphaned
        // records. Do not silently reinterpret or discard those records.
        if (count == 0) {
            for (uint16_t i = 0; i < 64; ++i) {
                const String key = String("p") + String(i);
                if (nvs.isKey(key.c_str())) {
                    throw std::runtime_error(
                        "PoseService: orphaned legacy records detected; data preserved"
                    );
                }
            }
        }

        writeSnapshot(migrated, 1);
        poses.swap(migrated);
        legacyMigrationPerformed = true;
    }

    // Replacing the snapshot with a valid empty snapshot is the atomic clear.
    // Legacy version-3 keys are retained as a recovery backup.
    void clearNVS() {
        requireStorage();
        uint32_t generation = 0;

        if (nvs.isKey("snapshot")) {
            const size_t length = nvs.getBytesLength("snapshot");
            if (length > 0 && length <= MAX_SNAPSHOT_SIZE) {
                std::vector<uint8_t> bytes(length);
                if (nvs.getBytes("snapshot", bytes.data(), length) == length) {
                    std::vector<Pose> previous;
                    try {
                        decodeSnapshot(bytes, previous, generation);
                    } catch (const std::exception&) {
                        // Explicit clear is allowed to replace a corrupt snapshot.
                        generation = 0;
                    }
                }
            }
        }

        std::vector<Pose> empty;
        writeSnapshot(empty, generation + 1U);
    }

    void createPose(const String& value) {
        const String name = normalizedName(value);
        if (name.length() > Pose::MAX_NAME_LENGTH) {
            throw std::length_error("PoseService: pose name must not exceed 47 bytes");
        }
        if (containsEmbeddedNull(name)) {
            throw std::invalid_argument("PoseService: pose name cannot contain null bytes");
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
    bool wasLegacyMigrationPerformed() const { return legacyMigrationPerformed; }
    void deleteAllPoses() { poses.clear(); }
};
