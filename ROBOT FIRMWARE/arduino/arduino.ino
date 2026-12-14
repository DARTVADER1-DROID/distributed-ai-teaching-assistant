#include <Arduino.h>
#include <Wire.h>

// Arduino automatically compiles and indexes modules under this sketch's src/ folder.
#include <models/pose.h>
#include <service/pose_service.h>
#include <drivers/face.h>
#include <drivers/servo_motor.h>

// ESP32 DevKit V1 application entry point.
// Keep setup() short and the runtime loop non-blocking.

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("Teaching robot firmware starting...");
}

void loop() {
    // Robot event loop will be implemented here.
}
