#pragma once

// Initializes the GC9A01 and shows a splash until the first display_update().
void display_begin();

// Call every loop() iteration. Rotates through two MQTT sensor screens and two
// air screens, and refreshes the current one.
void display_update();

// Applies rotation, brightness and colors from g_settings right away.
void display_applySettings();

// Clears the screen and shows one line of text.
void display_message(const char* message);

// True while the given MQTT sensor is on the current screen.
bool display_isShowingSensor(int index);
