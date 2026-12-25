#pragma once

// Initializes the GC9A01 and shows a splash until the first display_update().
void display_begin();

// Call every loop() iteration. Rotates through the four screens (pool probe 1,
// pool probe 2, air quality, gases) and refreshes the current one.
void display_update();
