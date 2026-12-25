#pragma once

// Sets up the MQTT client (topics derived from the device's MAC address).
void mqtt_begin();

// Must be called every loop() iteration. Handles (re)connection, Home
// Assistant discovery publishing, and periodic state publishing.
void mqtt_loop();

bool mqtt_isConnected();

// Reconnects using the broker in g_settings.
void mqtt_applySettings();

// No-ops while disconnected: every (re)connect subscribes to the whole sensor list.
void mqtt_subscribe(const char* topic);
void mqtt_unsubscribe(const char* topic);
