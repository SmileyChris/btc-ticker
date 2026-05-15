#include "display.h"
#include <MD_MAX72xx.h>
#include <string.h>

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

constexpr uint32_t SCROLL_INTERVAL_MS = 60;
constexpr size_t  MAX_SCROLL_TEXT = 64;
constexpr size_t  MAX_TEXT_COLUMNS = MAX_SCROLL_TEXT * 8;

char     scrollText[MAX_SCROLL_TEXT + 1] = {0};
uint8_t  textColumns[MAX_TEXT_COLUMNS];
uint16_t textColumnCount = 0;
uint32_t scrollLastStep = 0;
int16_t  scrollOffset = 0;

void rebuildTextColumns() {
    textColumnCount = 0;
    uint8_t charBuf[16];
    for (size_t i = 0; scrollText[i] != '\0'; ++i) {
        uint8_t w = mx.getChar((uint8_t)scrollText[i], sizeof(charBuf), charBuf);
        for (uint8_t j = 0; j < w && textColumnCount < MAX_TEXT_COLUMNS; ++j) {
            textColumns[textColumnCount++] = charBuf[j];
        }
        if (textColumnCount < MAX_TEXT_COLUMNS) textColumns[textColumnCount++] = 0;
    }
}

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

void setScrollText(const char* text) {
    strncpy(scrollText, text, MAX_SCROLL_TEXT);
    scrollText[MAX_SCROLL_TEXT] = '\0';
    rebuildTextColumns();
    scrollOffset = -WIDTH;
    scrollLastStep = 0;
}

void scrollStep(uint32_t now) {
    if (now - scrollLastStep < SCROLL_INTERVAL_MS) return;
    scrollLastStep = now;

    if (textColumnCount == 0) { clear(); update(); return; }

    clear();
    for (uint8_t c = 0; c < WIDTH; ++c) {
        int16_t src = scrollOffset + c;
        if (src >= 0 && src < (int16_t)textColumnCount) {
            fb[c] = textColumns[src];
        }
    }

    scrollOffset++;
    if (scrollOffset >= (int16_t)textColumnCount) scrollOffset = -WIDTH;

    update();
}

}  // namespace display
