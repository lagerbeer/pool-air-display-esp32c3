#pragma once

#include <WebServer.h>

// Adds the read-only MQTT sensors page (GET /mqtt) to the server.
void mqttpage_register(WebServer& server);
