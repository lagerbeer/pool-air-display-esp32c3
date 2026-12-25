#pragma once

#include <WebServer.h>

// Adds the settings page (GET /settings) and its form actions to the server.
void settingspage_register(WebServer& server);
