#include "wifi_provision.h"

namespace {

enum class Stage { WAIT_SSID, WAIT_PASS, DONE };

Stage   stage = Stage::WAIT_SSID;
String  ssidBuf;
String  passBuf;

void promptSsid() { Serial.print(F("SSID: ")); }
void promptPass() { Serial.print(F("Pass: ")); }

}  // namespace

namespace wifi_provision {

void printPrompt() {
    Serial.println();
    Serial.println(F("[WiFi] No saved credentials or saved network not reachable."));
    stage = Stage::WAIT_SSID;
    ssidBuf = "";
    passBuf = "";
    promptSsid();
}

void reset() {
    stage = Stage::WAIT_SSID;
    ssidBuf = "";
    passBuf = "";
}

bool readCredsNonBlocking(String& ssidOut, String& passOut) {
    while (Serial.available() > 0) {
        char c = (char)Serial.read();
        if (c == '\r') continue;

        if (c == '\n') {
            if (stage == Stage::WAIT_SSID) {
                Serial.println();
                stage = Stage::WAIT_PASS;
                promptPass();
            } else if (stage == Stage::WAIT_PASS) {
                Serial.println();
                stage = Stage::DONE;
                ssidOut = ssidBuf;
                passOut = passBuf;
                return true;
            }
            continue;
        }

        if (stage == Stage::WAIT_SSID) {
            ssidBuf += c;
            Serial.write(c);
        } else if (stage == Stage::WAIT_PASS) {
            passBuf += c;
            Serial.write('*');
        }
    }
    return false;
}

}  // namespace wifi_provision
