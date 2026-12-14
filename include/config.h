#pragma once

// Set both values for your 2.4 GHz network in a private copy of secrets.example.h at
// include/secrets.h (ignored by Git). Never share a configured binary.
#if __has_include("secrets.h")
#include "secrets.h"
#else
#define WIFI_SSID     "YOUR_WIFI_SSID"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
#endif

#define SPINDLE_NAME "Spindle"
#define SPINDLE_STORE "US"
#define SPINDLE_BRIGHTNESS 65  // 0..100

// Set to 1 for a standalone test with simulated songs and local controls.
// This also tests real artwork lookups when Wi-Fi has been configured.
#define SPINDLE_DEMO 0
#define SPINDLE_TRACE_TOUCH 0
