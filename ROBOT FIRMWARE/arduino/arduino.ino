#include <Arduino.h>

// ESP32 DevKit V1 Arduino entry point.
// Keep setup() short; long-running work belongs in non-blocking services.

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("Teaching robot firmware starting...");
}

void loop() {
    // Robot event loop will be implemented here.
    // Avoid long delay() calls so servo, display, and communication
    // services can remain responsive.
}
