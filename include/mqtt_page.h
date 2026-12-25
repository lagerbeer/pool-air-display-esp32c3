#pragma once

#include <WebServer.h>

// Adds the MQTT sensor page (GET /mqtt) and its form actions to the server.
void mqttpage_register(WebServer& server);
