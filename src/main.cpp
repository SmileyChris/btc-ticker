#include <Arduino.h>
#include "display.h"
#include "wifi_provision.h"

bool promptShown = false;

void setup() {
    Serial.begin(115200);
    delay(200);
    display::begin();
    display::setScrollText("PROVISION");
}

void loop() {
    uint32_t now = millis();
    display::scrollStep(now);
    display::update();

    if (!promptShown) {
        wifi_provision::printPrompt();
        promptShown = true;
    }
    String ssid, pass;
    if (wifi_provision::readCredsNonBlocking(ssid, pass)) {
        Serial.print(F("Got SSID: '")); Serial.print(ssid); Serial.println(F("'"));
        Serial.print(F("Got Pass: '")); Serial.print(pass); Serial.println(F("'"));
        wifi_provision::reset();
        promptShown = false;
    }
}
