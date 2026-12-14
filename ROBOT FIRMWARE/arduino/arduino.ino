#include <Arduino.h>
#include <Wire.h>

// Compile-check the firmware modules from the Arduino entry point.
#include "../models/pose.h"
#include "../service/pose_service.h"
#include "../drivers/face.h"
#include "../drivers/servo_motor.h"

// ESP32 DevKit V1: application initialization and the non-blocking event loop
// will be added here. Keep hardware ownership outside the data models.

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("Teaching robot firmware starting...");
}

void loop() {
    // Keep this loop non-blocking so motion and communication stay responsive.
}
