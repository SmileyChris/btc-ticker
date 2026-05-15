#include <Arduino.h>
#include "display.h"

void setup() {
    Serial.begin(115200);
    display::begin();
    display::setScrollText("BTC $67,234  +2.3%   ");
    display::setSpinnerActive(false);   // off by default; flip to true for visual test
}

void loop() {
    uint32_t now = millis();
    display::scrollStep(now);
    display::spinnerStep(now);
    display::drawSpinnerOverlay();
    display::update();
}
