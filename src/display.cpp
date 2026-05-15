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

constexpr uint32_t SCROLL_INTERVAL_MS = 100;
constexpr size_t  MAX_SCROLL_TEXT = 64;
constexpr size_t  MAX_TEXT_COLUMNS = MAX_SCROLL_TEXT * 8;

char     scrollText[MAX_SCROLL_TEXT + 1] = {0};
char     pendingText[MAX_SCROLL_TEXT + 1] = {0};
bool     hasPending = false;
uint8_t  textColumns[MAX_TEXT_COLUMNS];
uint16_t textColumnCount = 0;
uint32_t scrollLastStep = 0;
int16_t  scrollOffset = 0;

constexpr uint32_t SPINNER_STEP_MS = 100;
constexpr uint8_t  SPINNER_X = WIDTH - 3;   // columns 29..31
constexpr uint8_t  SPINNER_Y = 0;           // rows 0..2

bool     spinnerActive = false;
uint32_t spinnerLastStep = 0;
uint8_t  spinnerGap = 0;                    // 0..7, position of dark pixel

// Clockwise perimeter positions of a 3x3, starting at top-left:
struct Pixel { uint8_t dx; uint8_t dy; };
const Pixel SPIN_PERIMETER[8] = {
    {0,0}, {1,0}, {2,0},
    {2,1},
    {2,2}, {1,2}, {0,2},
    {0,1},
};

// Custom 5x7 arrow glyphs, used in formatChange (0x80 up, 0x81 down).
// Column-major, bit 0 = top row.
const uint8_t UP_ARROW[]   = {0x04, 0x06, 0x7F, 0x06, 0x04};
const uint8_t DOWN_ARROW[] = {0x10, 0x30, 0x7F, 0x30, 0x10};

void emitChar(const uint8_t* src, uint8_t len) {
    for (uint8_t j = 0; j < len && textColumnCount < MAX_TEXT_COLUMNS; ++j) {
        textColumns[textColumnCount++] = src[j];
    }
}

void rebuildTextColumns() {
    textColumnCount = 0;
    uint8_t charBuf[16];
    for (size_t i = 0; scrollText[i] != '\0'; ++i) {
        uint8_t c = (uint8_t)scrollText[i];
        if (c == 0x80) {
            emitChar(UP_ARROW, sizeof(UP_ARROW));
        } else if (c == 0x81) {
            emitChar(DOWN_ARROW, sizeof(DOWN_ARROW));
        } else if (c == 0x82) {
            // narrow space: 0 glyph columns; the trailing spacer below gives 1 col gap
        } else {
            uint8_t w = mx.getChar(c, sizeof(charBuf), charBuf);
            emitChar(charBuf, w);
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

}

void setScrollText(const char* text) {
    strncpy(scrollText, text, MAX_SCROLL_TEXT);
    scrollText[MAX_SCROLL_TEXT] = '\0';
    rebuildTextColumns();
    scrollOffset = -WIDTH;
    scrollLastStep = 0;
    hasPending = false;
}

void queueScrollText(const char* text) {
    if (textColumnCount == 0) {
        setScrollText(text);
        return;
    }
    strncpy(pendingText, text, MAX_SCROLL_TEXT);
    pendingText[MAX_SCROLL_TEXT] = '\0';
    hasPending = true;
}

void scrollStep(uint32_t now) {
    if (now - scrollLastStep < SCROLL_INTERVAL_MS) return;
    scrollLastStep = now;

    if (textColumnCount == 0) { clear(); return; }

    clear();
    for (uint8_t c = 0; c < WIDTH; ++c) {
        int16_t src = scrollOffset + c;
        if (src >= 0 && src < (int16_t)textColumnCount) {
            fb[c] = textColumns[src];
        }
    }

    scrollOffset++;
    if (scrollOffset >= (int16_t)textColumnCount) {
        if (hasPending) {
            strncpy(scrollText, pendingText, MAX_SCROLL_TEXT);
            scrollText[MAX_SCROLL_TEXT] = '\0';
            rebuildTextColumns();
            hasPending = false;
        }
        scrollOffset = -WIDTH;
    }
}

void setSpinnerActive(bool active) {
    spinnerActive = active;
}

void spinnerStep(uint32_t now) {
    if (!spinnerActive) return;
    if (now - spinnerLastStep < SPINNER_STEP_MS) return;
    spinnerLastStep = now;
    spinnerGap = (spinnerGap + 1) & 0x07;
}

void drawSpinnerOverlay() {
    if (!spinnerActive) return;
    // Force a 4x4 region clear at top-right (cols 28-31, rows 0-3) so the
    // inner 3x3 spinner is visually isolated from scrolling text underneath.
    // Top edge (row -1) and right edge (col 32) are at display edges already,
    // so only the left column (col 28) and bottom row (row 3) form a visible
    // off-border; the rest is the spinner itself.
    for (uint8_t c = WIDTH - 4; c < WIDTH; ++c) {
        fb[c] &= ~0x0F;
    }
    for (uint8_t i = 0; i < 8; ++i) {
        if (i == spinnerGap) continue;
        uint8_t col = SPINNER_X + SPIN_PERIMETER[i].dx;
        uint8_t row = SPINNER_Y + SPIN_PERIMETER[i].dy;
        fb[col] |= (1 << row);
    }
}

bool hasPendingSwap() {
    return hasPending;
}

}  // namespace display
