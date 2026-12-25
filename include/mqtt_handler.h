#pragma once

// Sets up the MQTT client (topics derived from the device's MAC address).
void mqtt_begin();

// Must be called every loop() iteration. Handles (re)connection, Home
// Assistant discovery publishing, and periodic state publishing.
void mqtt_loop();
