#pragma once

#include <Arduino.h>
#include <vector>
#include <stdexcept>
#include <cstring>
#include <limits>
#include "../models/pose.h"

// Owns the stable versioned binary representation of a pose collection.
class SnapshotCodec {
public:
    static constexpr uint16_t MAX_POSES = 14;
    static constexpr size_t MAX_RECORD_SIZE =
        1 + Pose::MAX_NAME_LENGTH +
        1 + Pose::MAX_EXPRESSION_LENGTH +
        Pose::SERVO_COUNT * (1 + ServoPosition::MAX_CHANNEL_NAME_LENGTH + 4);
    static constexpr size_t SNAPSHOT_HEADER_SIZE = 16;
    static constexpr size_t SNAPSHOT_CRC_SIZE = 4;
    static constexpr size_t MAX_SNAPSHOT_SIZE =
        SNAPSHOT_HEADER_SIZE + SNAPSHOT_CRC_SIZE + MAX_POSES * MAX_RECORD_SIZE;

private:
    static constexpr uint16_t STORAGE_VERSION = 4;
    static constexpr size_t EXPRESSION_SIZE = Pose::MAX_EXPRESSION_LENGTH + 1;

    static_assert(sizeof(float) == sizeof(uint32_t),
                  "SnapshotCodec requires 32-bit float storage");
    static_assert(std::numeric_limits<float>::is_iec559,
                  "SnapshotCodec requires IEEE-754 float storage");

    class SnapshotReader {
    private:
        const uint8_t* data;
        size_t length;
        size_t offset;

        void require(size_t amount) const {
            if (amount > length - offset) {
                throw std::runtime_error("SnapshotCodec: truncated NVS snapshot");
            }
        }

    public:
        SnapshotReader(const uint8_t* bytes, size_t size, size_t start = 0)
            : data(bytes), length(size), offset(start) {
            if (start > size) {
                throw std::runtime_error("SnapshotCodec: invalid snapshot offset");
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
                throw std::runtime_error("SnapshotCodec: invalid snapshot text length");
            }
            require(textLength);

            char text[EXPRESSION_SIZE];
            if (textLength > 0) {
                memcpy(text, data + offset, textLength);
            }
            offset += textLength;
            text[textLength] = '\0';

            if (memchr(text, '\0', textLength) != nullptr) {
                throw std::runtime_error("SnapshotCodec: embedded null in snapshot text");
            }

            String result(text);
            if (!allowEmpty && result.isEmpty()) {
                throw std::runtime_error("SnapshotCodec: empty required snapshot text");
            }
            return result;
        }

        size_t position() const { return offset; }
    };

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
            throw std::runtime_error("SnapshotCodec: truncated snapshot checksum");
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
            throw std::invalid_argument("SnapshotCodec: text cannot contain null bytes");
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


public:
    static void validatePose(const Pose& pose) {
        validateText(pose.getName(), Pose::MAX_NAME_LENGTH, false,
                     "SnapshotCodec: invalid pose name");
        validateText(pose.getExpression(), Pose::MAX_EXPRESSION_LENGTH, true,
                     "SnapshotCodec: invalid pose expression");

        for (uint8_t i = 0; i < Pose::SERVO_COUNT; ++i) {
            validateText(pose.getServoPosition(i).getChannelName(),
                         ServoPosition::MAX_CHANNEL_NAME_LENGTH, false,
                         "SnapshotCodec: invalid servo channel name");
        }
    }

    static void requireCapacity(size_t requestedCount) {
        if (requestedCount > MAX_POSES) {
            const String message = String("SnapshotCodec: maximum of ") +
                String(MAX_POSES) + " poses reached";
            throw std::length_error(message.c_str());
        }
    }

    static void validateCollection(const std::vector<Pose>& collection) {
        requireCapacity(collection.size());
        for (size_t i = 0; i < collection.size(); ++i) {
            validateForStorage(collection[i]);
            for (size_t j = i + 1; j < collection.size(); ++j) {
                if (collection[i].getName() == collection[j].getName()) {
                    throw std::invalid_argument(
                        "SnapshotCodec: duplicate pose names in snapshot"
                    );
                }
            }
        }
    }


private:
    static std::vector<uint8_t> serializeSnapshot(
        const std::vector<Pose>& collection, uint32_t generation) {
        validateUniqueNames(collection);

        std::vector<uint8_t> payload;
        payload.reserve(collection.size() * MAX_RECORD_SIZE);

        for (const Pose& pose : collection) {
            appendText(payload, pose.getName(), Pose::MAX_NAME_LENGTH, false,
                       "SnapshotCodec: invalid pose name");
            appendText(payload, pose.getExpression(), Pose::MAX_EXPRESSION_LENGTH,
                       true, "SnapshotCodec: invalid pose expression");

            for (uint8_t channel = 0; channel < Pose::SERVO_COUNT; ++channel) {
                const ServoPosition& servo = pose.getServoPosition(channel);
                appendText(payload, servo.getChannelName(),
                           ServoPosition::MAX_CHANNEL_NAME_LENGTH, false,
                           "SnapshotCodec: invalid servo channel name");

                uint32_t angleBits = 0;
                const float angle = servo.getAngle();
                memcpy(&angleBits, &angle, sizeof(angleBits));
                appendU32(payload, angleBits);
            }
        }

        if (payload.size() > MAX_POSES * MAX_RECORD_SIZE) {
            throw std::length_error("SnapshotCodec: snapshot payload exceeds limit");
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
            throw std::length_error("SnapshotCodec: snapshot exceeds storage limit");
        }
        return snapshot;
    }

    static void decodeSnapshot(const std::vector<uint8_t>& snapshot,
                               std::vector<Pose>& decoded,
                               uint32_t& generation) {
        if (snapshot.size() < SNAPSHOT_HEADER_SIZE + SNAPSHOT_CRC_SIZE ||
            snapshot.size() > MAX_SNAPSHOT_SIZE) {
            throw std::runtime_error("SnapshotCodec: invalid NVS snapshot size");
        }

        const uint32_t storedCrc = readU32At(snapshot, snapshot.size() - SNAPSHOT_CRC_SIZE);
        const uint32_t calculatedCrc =
            calculateCrc32(snapshot.data(), snapshot.size() - SNAPSHOT_CRC_SIZE);
        if (storedCrc != calculatedCrc) {
            throw std::runtime_error("SnapshotCodec: NVS snapshot checksum mismatch");
        }

        SnapshotReader reader(snapshot.data(), snapshot.size());
        if (reader.readU8() != 'R' || reader.readU8() != 'P' ||
            reader.readU8() != 'O' || reader.readU8() != 'S') {
            throw std::runtime_error("SnapshotCodec: invalid NVS snapshot magic");
        }

        if (reader.readU16() != STORAGE_VERSION) {
            throw std::runtime_error("SnapshotCodec: unsupported NVS snapshot version");
        }

        generation = reader.readU32();
        const uint16_t count = reader.readU16();
        const uint32_t payloadLength = reader.readU32();

        if (count > MAX_POSES ||
            payloadLength != snapshot.size() - SNAPSHOT_HEADER_SIZE - SNAPSHOT_CRC_SIZE) {
            throw std::runtime_error("SnapshotCodec: invalid NVS snapshot header");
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

            validatePose(pose);
            for (const Pose& existing : temporary) {
                if (existing.getName() == pose.getName()) {
                    throw std::runtime_error("SnapshotCodec: duplicate pose in NVS snapshot");
                }
            }
            temporary.push_back(pose);
        }

        if (reader.position() != payloadEnd) {
            throw std::runtime_error("SnapshotCodec: unexpected snapshot payload length");
        }
        decoded.swap(temporary);
    }



public:
    static std::vector<uint8_t> encode(
        const std::vector<Pose>& poses, uint32_t generation) {
        return serializeSnapshot(poses, generation);
    }

    static void decode(
        const std::vector<uint8_t>& bytes,
        std::vector<Pose>& poses,
        uint32_t& generation) {
        decodeSnapshot(bytes, poses, generation);
    }
};
