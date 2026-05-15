#include <Arduino.h>
#include "display.h"

void setup() {
    Serial.begin(115200);
    display::begin();
}

void loop() {
    display::knightRiderStep(millis());
}
