#pragma once
#include "config.h"
#include "sensor_manager.h"

// mqttStatus (optional) returns one line for the status page; it is called
// from the web server task.
void webBegin(Config& cfg, SensorManager& sensors, bool (*onConfigChanged)(),
              std::string (*mqttStatus)() = nullptr);
void webLoop();
