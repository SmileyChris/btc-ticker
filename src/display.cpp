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

// Animation cadence is driven by the caller (a Ticker in main.cpp). Each
// *Step() advances by exactly one unit per call; no internal throttling.
int8_t krPos = 0;
int8_t krDir = 1;

constexpr size_t  MAX_SCROLL_TEXT = 64;
constexpr size_t  MAX_TEXT_COLUMNS = MAX_SCROLL_TEXT * 8;
constexpr int16_t INTER_TEXT_GAP = 8;   // blank cols between successive ticker iterations

char     scrollText[MAX_SCROLL_TEXT + 1] = {0};
uint8_t  scrollCols[MAX_TEXT_COLUMNS];
uint16_t scrollCount = 0;

char     pendingText[MAX_SCROLL_TEXT + 1] = {0};
uint8_t  pendingCols[MAX_TEXT_COLUMNS];
uint16_t pendingCount = 0;
bool     hasPending = false;
int16_t  pendingQueuedAtOffset = 0;     // scrollOffset value when pending was queued

int16_t  scrollOffset = 0;

constexpr uint8_t  SPINNER_X = WIDTH - 3;   // columns 29..31
constexpr uint8_t  SPINNER_Y = 0;           // rows 0..2

bool     spinnerActive = false;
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

void emitInto(uint8_t* outCols, uint16_t& outCount, const uint8_t* src, uint8_t len) {
    for (uint8_t j = 0; j < len && outCount < MAX_TEXT_COLUMNS; ++j) {
        outCols[outCount++] = src[j];
    }
}

void buildColumns(const char* text, uint8_t* outCols, uint16_t& outCount) {
    outCount = 0;
    uint8_t charBuf[16];
    for (size_t i = 0; text[i] != '\0'; ++i) {
        uint8_t c = (uint8_t)text[i];
        if (c == 0x80) {
            emitInto(outCols, outCount, UP_ARROW, sizeof(UP_ARROW));
        } else if (c == 0x81) {
            emitInto(outCols, outCount, DOWN_ARROW, sizeof(DOWN_ARROW));
        } else if (c == 0x82) {
            // narrow space: 0 glyph columns; the trailing spacer below gives 1 col gap
        } else {
            uint8_t w = mx.getChar(c, sizeof(charBuf), charBuf);
            emitInto(outCols, outCount, charBuf, w);
        }
        if (outCount < MAX_TEXT_COLUMNS) outCols[outCount++] = 0;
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

static inline uint8_t reverseBits(uint8_t b) {
    b = ((b & 0xF0) >> 4) | ((b & 0x0F) << 4);
    b = ((b & 0xCC) >> 2) | ((b & 0x33) << 2);
    b = ((b & 0xAA) >> 1) | ((b & 0x55) << 1);
    return b;
}

void update() {
    // Display is mounted upside-down: flip column mapping (c instead of WIDTH-1-c)
    // and reverse each column's bit order (row 0 -> row 7).
    mx.control(MD_MAX72XX::UPDATE, MD_MAX72XX::OFF);
    for (uint8_t c = 0; c < WIDTH; ++c) {
        mx.setColumn(c, reverseBits(fb[c]));
    }
    mx.control(MD_MAX72XX::UPDATE, MD_MAX72XX::ON);
}

void knightRiderStep(uint32_t /*now*/) {
    clear();
    fb[krPos] = 0xFF;

    krPos += krDir;
    if (krPos >= (int8_t)WIDTH - 1) { krPos = WIDTH - 1; krDir = -1; }
    else if (krPos <= 0)            { krPos = 0;         krDir = 1;  }
}

void setScrollText(const char* text) {
    strncpy(scrollText, text, MAX_SCROLL_TEXT);
    scrollText[MAX_SCROLL_TEXT] = '\0';
    buildColumns(scrollText, scrollCols, scrollCount);
    scrollOffset = -WIDTH;
    hasPending = false;
}

void queueScrollText(const char* text) {
    if (scrollCount == 0) {
        setScrollText(text);
        return;
    }
    strncpy(pendingText, text, MAX_SCROLL_TEXT);
    pendingText[MAX_SCROLL_TEXT] = '\0';
    buildColumns(pendingText, pendingCols, pendingCount);
    pendingQueuedAtOffset = scrollOffset;
    hasPending = true;
}

void scrollStep(uint32_t /*now*/) {
    if (scrollCount == 0) { clear(); return; }

    clear();

    // Render "current" text, and start rendering "next" after an inter-text gap
    // so the next iteration begins entering at the right while the current is
    // still partially visible on the left.
    const uint8_t* nextCols  = hasPending ? pendingCols  : scrollCols;
    uint16_t       nextCount = hasPending ? pendingCount : scrollCount;
    int16_t        nextStart = (int16_t)scrollCount + INTER_TEXT_GAP;

    for (uint8_t c = 0; c < WIDTH; ++c) {
        int16_t src = scrollOffset + c;
        if (src >= 0 && src < (int16_t)scrollCount) {
            fb[c] = scrollCols[src];
        } else if (src >= nextStart) {
            int16_t nsrc = src - nextStart;
            if (nsrc < (int16_t)nextCount) {
                fb[c] = nextCols[nsrc];
            }
        }
    }

    scrollOffset++;
    if (scrollOffset >= nextStart) {
        if (hasPending) {
            memcpy(scrollCols, pendingCols, pendingCount);
            scrollCount = pendingCount;
            strncpy(scrollText, pendingText, MAX_SCROLL_TEXT + 1);
            hasPending = false;
        }
        scrollOffset = 0;   // continue from start of the (possibly promoted) text
    }
}

void setSpinnerActive(bool active) {
    spinnerActive = active;
}

void spinnerStep(uint32_t /*now*/) {
    if (!spinnerActive) return;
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

bool pendingPastHalf() {
    if (!hasPending) return false;
    int16_t cycle = (int16_t)scrollCount + INTER_TEXT_GAP;
    int16_t advanced = scrollOffset - pendingQueuedAtOffset;
    if (advanced < 0) advanced += cycle;
    return advanced >= (int16_t)(scrollCount / 2);
}

}  // namespace display
