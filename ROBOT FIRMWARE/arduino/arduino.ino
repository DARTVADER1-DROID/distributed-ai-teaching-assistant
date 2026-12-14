#include <Arduino.h>
#include <Wire.h>
#include <ctype.h>
#include <exception>
#include <stdexcept>
#include <string.h>

#include "src/models/pose.h"
#include "src/service/pose_service.h"
#include "src/storage/pose_storage.h"
#include "src/drivers/face.h"
#include "src/drivers/servo_motor.h"

namespace {
constexpr uint8_t I2C_SDA_PIN = 21;
constexpr uint8_t I2C_SCL_PIN = 22;
constexpr uint8_t PCA9685_ADDRESS = 0x40;
constexpr uint8_t FACE_I2C_ADDRESS = 0x27;
constexpr uint32_t SERIAL_BAUD_RATE = 115200;
constexpr size_t SERIAL_COMMAND_CAPACITY = 64;

Adafruit_PWMServoDriver pca9685(PCA9685_ADDRESS);
ServoMotor servoMotor(pca9685);
Face face(FACE_I2C_ADDRESS);
DefaultPoseValidator poseValidator;
PoseService poseService(poseValidator);
PoseStorage poseStorage;

char serialCommandBuffer[SERIAL_COMMAND_CAPACITY];
size_t serialCommandLength = 0;
bool discardingOversizedCommand = false;
bool servoControllerReady = false;
bool poseStorageReady = false;
float lastCommandedAngles[Pose::SERVO_COUNT] = {};
bool servoChannelInitialized[Pose::SERVO_COUNT] = {};

void invalidateServoCache() {
    for (uint8_t channel = 0; channel < Pose::SERVO_COUNT; ++channel) {
        servoChannelInitialized[channel] = false;
    }
}

char* trimWhitespace(char* value) {
    while (*value != '\0' && isspace(static_cast<unsigned char>(*value))) {
        ++value;
    }

    char* end = value + strlen(value);
    while (end > value && isspace(static_cast<unsigned char>(end[-1]))) {
        *--end = '\0';
    }
    return value;
}

void printHelp() {
    Serial.println(F("Commands:"));
    Serial.println(F("  POSE <pose-name>  Apply a stored pose"));
    Serial.println(F("  LIST              List stored pose names"));
    Serial.println(F("  HELP              Show this help"));
    Serial.println(F("Commands must end with a newline."));
}

void applyPose(const Pose& pose) {
    if (!servoControllerReady) {
        throw std::runtime_error("PCA9685 is not available");
    }
    if (!face.isInitialized()) {
        throw std::logic_error("Face display is not initialized");
    }

    // Skip PWM writes when a channel already has the requested commanded angle.
    // Cache entries are updated only after the driver confirms a successful write.
    for (uint8_t channel = 0; channel < Pose::SERVO_COUNT; ++channel) {
        const ServoPosition& position = pose.getServoPosition(channel);
        const uint8_t servoChannel = position.getChannel();
        const float requestedAngle = position.getAngle();

        if (!servoChannelInitialized[servoChannel] ||
            lastCommandedAngles[servoChannel] != requestedAngle) {
            servoMotor.setAngle(requestedAngle, servoChannel);
            lastCommandedAngles[servoChannel] = requestedAngle;
            servoChannelInitialized[servoChannel] = true;
        }
    }

    face.displayExpression(pose.getExpression());
}

void listPoses() {
    if (!poseStorageReady) {
        Serial.println(F("[ERR] POSE_STORAGE_NOT_READY"));
        return;
    }

    const size_t count = poseService.getPoseCount();
    Serial.print(F("[OK] POSE_COUNT "));
    Serial.println(count);

    for (size_t index = 0; index < count; ++index) {
        Serial.print(F("  "));
        Serial.println(poseService.getPoseAt(index).getName());
    }
}

void handleSerialCommand(char* rawCommand) {
    char* command = trimWhitespace(rawCommand);
    if (*command == '\0') {
        return;
    }

    char* arguments = command;
    while (*arguments != '\0' &&
           !isspace(static_cast<unsigned char>(*arguments))) {
        ++arguments;
    }

    if (*arguments != '\0') {
        *arguments++ = '\0';
        arguments = trimWhitespace(arguments);
    }

    if (strcmp(command, "HELP") == 0) {
        if (*arguments != '\0') {
            Serial.println(F("[ERR] HELP_TAKES_NO_ARGUMENTS"));
            return;
        }
        printHelp();
        return;
    }

    if (strcmp(command, "LIST") == 0) {
        if (*arguments != '\0') {
            Serial.println(F("[ERR] LIST_TAKES_NO_ARGUMENTS"));
            return;
        }
        listPoses();
        return;
    }

    if (strcmp(command, "POSE") != 0) {
        Serial.println(F("[ERR] UNKNOWN_COMMAND. Send HELP."));
        return;
    }

    if (*arguments == '\0') {
        Serial.println(F("[ERR] MISSING_POSE_NAME. Usage: POSE <pose-name>"));
        return;
    }

    if (!poseStorageReady) {
        Serial.println(F("[ERR] POSE_STORAGE_NOT_READY"));
        return;
    }

    try {
        const Pose& selectedPose = poseService.getPose(String(arguments));
        applyPose(selectedPose);

        Serial.print(F("[OK] POSE_APPLIED "));
        Serial.println(selectedPose.getName());
    } catch (const std::exception& error) {
        Serial.print(F("[ERR] "));
        Serial.println(error.what());
    }
}

void receiveSerialCommands() {
    while (Serial.available() > 0) {
        const int incoming = Serial.read();
        if (incoming < 0) {
            break;
        }

        const char character = static_cast<char>(incoming);
        if (character == '\r') {
            continue;
        }

        if (character == '\n') {
            if (discardingOversizedCommand) {
                Serial.println(F("[ERR] COMMAND_TOO_LONG"));
            } else {
                serialCommandBuffer[serialCommandLength] = '\0';
                handleSerialCommand(serialCommandBuffer);
            }

            serialCommandLength = 0;
            discardingOversizedCommand = false;
            continue;
        }

        if (discardingOversizedCommand) {
            continue;
        }

        if (serialCommandLength >= sizeof(serialCommandBuffer) - 1) {
            // Drop the entire line rather than executing a truncated command.
            discardingOversizedCommand = true;
            continue;
        }

        serialCommandBuffer[serialCommandLength++] = character;
    }
}
} // namespace

void setup() {
    Serial.begin(SERIAL_BAUD_RATE);
    delay(200);
    Serial.println();
    Serial.println(F("Teaching robot firmware starting..."));

    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);

    if (pca9685.begin()) {
        pca9685.setPWMFreq(ServoMotor::DEFAULT_FREQUENCY_HZ);
        invalidateServoCache();
        servoControllerReady = true;
        Serial.println(F("[OK] PCA9685_READY"));
    } else {
        Serial.println(F("[ERR] PCA9685_INITIALIZATION_FAILED"));
    }

    try {
        face.begin();
        Serial.println(F("[OK] FACE_READY"));
    } catch (const std::exception& error) {
        Serial.print(F("[ERR] FACE_INITIALIZATION_FAILED "));
        Serial.println(error.what());
    }

    try {
        poseStorage.begin();
        std::vector<Pose> loadedPoses;
        poseStorage.load(loadedPoses);
        poseService.replaceAll(loadedPoses);
        poseStorageReady = true;

        if (poseStorage.wasLegacyMigrationPerformed()) {
            Serial.println(F("[OK] LEGACY_POSE_STORAGE_MIGRATED_TO_V4"));
        }

        Serial.print(F("[OK] POSES_LOADED "));
        Serial.println(poseService.getPoseCount());
    } catch (const std::exception& error) {
        Serial.print(F("[ERR] POSE_STORAGE_LOAD_FAILED "));
        Serial.println(error.what());
        Serial.println(F("[WARN] Stored pose data was not erased."));
    }

    printHelp();
}

void loop() {
    // Read every available byte without blocking the robot runtime.
    receiveSerialCommands();
}
