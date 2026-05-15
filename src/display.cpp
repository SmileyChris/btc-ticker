#include "display.h"
#include <MD_MAX72xx.h>

namespace {

constexpr MD_MAX72XX::moduleType_t HARDWARE_TYPE = MD_MAX72XX::FC16_HW;
constexpr uint8_t NUM_DEVICES = 4;
constexpr uint8_t CS_PIN = 15;          // D8 on NodeMCU
constexpr uint8_t WIDTH = NUM_DEVICES * 8;  // 32 columns

MD_MAX72XX mx(HARDWARE_TYPE, CS_PIN, NUM_DEVICES);

uint8_t fb[WIDTH];

constexpr uint32_t KR_STEP_MS = 50;
uint32_t krLastStep = 0;
int8_t krPos = 0;
int8_t krDir = 1;

}  // namespace

namespace display {

void begin() {
    mx.begin();
    mx.control(MD_MAX72XX::INTENSITY, 3);
    mx.clear();
    for (uint8_t i = 0; i < WIDTH; ++i) fb[i] = 0;
}

void clear() {
    for (uint8_t i = 0; i < WIDTH; ++i) fb[i] = 0;
}

void setIntensity(uint8_t level) {
    mx.control(MD_MAX72XX::INTENSITY, level);
}

void update() {
    mx.control(MD_MAX72XX::UPDATE, MD_MAX72XX::OFF);
    for (uint8_t c = 0; c < WIDTH; ++c) {
        mx.setColumn(WIDTH - 1 - c, fb[c]);
    }
    mx.control(MD_MAX72XX::UPDATE, MD_MAX72XX::ON);
}

void knightRiderStep(uint32_t now) {
    if (now - krLastStep < KR_STEP_MS) return;
    krLastStep = now;

    clear();
    fb[krPos] = 0xFF;

    krPos += krDir;
    if (krPos >= (int8_t)WIDTH - 1) { krPos = WIDTH - 1; krDir = -1; }
    else if (krPos <= 0)            { krPos = 0;         krDir = 1;  }

    update();
}

}  // namespace display
