#pragma once
#include <Arduino.h>

namespace wifi_provision {

// Print the SSID prompt header to Serial. Call once when entering provisioning.
void printPrompt();

// Non-blocking. Reads characters from Serial. Returns true exactly once,
// when both SSID and password lines have been received. Writes results into
// the provided String references (caller-owned).
//
// Behaviour:
//   - First line collected -> "SSID" captured; echoes characters as typed.
//   - Second line collected -> "password" captured; echoes '*' per char.
//   - Lines are terminated by '\n' (CR is ignored).
//   - Backspace handling is intentionally omitted.
bool readCredsNonBlocking(String& ssidOut, String& passOut);

// Reset internal state so the next call starts fresh.
void reset();

}  // namespace wifi_provision
