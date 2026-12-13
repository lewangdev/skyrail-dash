#pragma once

// Extend the CW2017 test's shared bus declarations for the optional IMU.
#include "../../battery_stubs/driver/i2c_master.h"
#define ESP_ERR_NOT_FINISHED 0x10C
esp_err_t i2c_master_probe(i2c_master_bus_handle_t bus, uint16_t address, int timeout_ms);
