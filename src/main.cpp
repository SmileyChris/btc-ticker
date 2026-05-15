#include <Arduino.h>
#include "display.h"

void setup() {
    Serial.begin(115200);
    display::begin();
    display::setScrollText("BTC $67,234  +2.3%   ");
}

void loop() {
    display::scrollStep(millis());
}
