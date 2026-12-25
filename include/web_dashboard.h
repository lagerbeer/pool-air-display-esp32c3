#pragma once

// Starts the local HTTP dashboard (GET / for the page, GET /data for JSON).
void web_begin();

// Must be called every loop() iteration.
void web_handleClient();
