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
const uint8_t UP_ARROW[]   = {0x04, 0x06, 0xFF, 0x06, 0x04};
const uint8_t DOWN_ARROW[] = {0x20, 0x60, 0xFF, 0x60, 0x20};

// Forward declaration so the custom-glyph lookup below can call emitInto,
// which is defined further down with the rest of the column-builder helpers.
void emitInto(uint8_t* outCols, uint16_t& outCount, const uint8_t* src, uint8_t len);

// Custom 5x8 glyphs for the subset of characters in the ticker text. These
// use the full 8-pixel height; the rest of the text (e.g. '$', space) falls
// through to the MD_MAX72XX library's default 5x7 font.
// Each entry is column-major, bit 0 = top row.
struct Glyph { const uint8_t* data; uint8_t width; };
#define G(name, ...) const uint8_t name[] = { __VA_ARGS__ }

G(G_B,  0xFF, 0x89, 0x89, 0x76);
G(G_T,  0x01, 0x01, 0xFF, 0x01, 0x01);
G(G_C,  0x7E, 0x81, 0x81, 0x81, 0x42);
G(G_N,  0xFF, 0x06, 0x18, 0x60, 0xFF);
G(G_Z,  0xE1, 0x91, 0x89, 0x85, 0x83);
G(G_U,  0x7F, 0x80, 0x80, 0x80, 0x7F);
G(G_S,  0x46, 0x89, 0x89, 0x89, 0x72);
G(G_D,  0xFF, 0x81, 0x81, 0x81, 0x7E);
G(G_k,  0xFF, 0x10, 0x28, 0x44, 0x80);
G(G_PCT,0x43, 0x33, 0x0C, 0xC2, 0xC1);
G(G_LP, 0x3C, 0x42, 0x81);
G(G_RP, 0x81, 0x42, 0x3C);
G(G_0,  0x7E, 0x81, 0x81, 0x81, 0x7E);
G(G_1,  0x84, 0x82, 0xFF, 0x80, 0x80);
G(G_2,  0xC2, 0xA1, 0x91, 0x89, 0x86);
G(G_3,  0x42, 0x81, 0x89, 0x89, 0x76);
G(G_4,  0x18, 0x14, 0x12, 0xFF, 0x10);
G(G_5,  0x4F, 0x89, 0x89, 0x89, 0x71);
G(G_6,  0x7E, 0x89, 0x89, 0x89, 0x72);
G(G_7,  0x01, 0xE1, 0x11, 0x09, 0x07);
G(G_8,  0x76, 0x89, 0x89, 0x89, 0x76);
G(G_9,  0x06, 0x89, 0x89, 0x89, 0x7E);
G(G_DOT, 0xC0, 0xC0);  // 2x2 square at rows 6-7

#undef G

bool emitCustomGlyph(uint8_t c, uint8_t* outCols, uint16_t& outCount) {
    const uint8_t* d = nullptr; uint8_t w = 0;
    switch (c) {
        case 'B': d = G_B;  w = sizeof(G_B);  break;
        case 'T': d = G_T;  w = sizeof(G_T);  break;
        case 'C': d = G_C;  w = sizeof(G_C);  break;
        case 'N': d = G_N;  w = sizeof(G_N);  break;
        case 'Z': d = G_Z;  w = sizeof(G_Z);  break;
        case 'U': d = G_U;  w = sizeof(G_U);  break;
        case 'S': d = G_S;  w = sizeof(G_S);  break;
        case 'D': d = G_D;  w = sizeof(G_D);  break;
        case 'k': d = G_k;  w = sizeof(G_k);  break;
        case '%': d = G_PCT;w = sizeof(G_PCT);break;
        case '(': d = G_LP; w = sizeof(G_LP); break;
        case ')': d = G_RP; w = sizeof(G_RP); break;
        case '0': d = G_0;  w = sizeof(G_0);  break;
        case '1': d = G_1;  w = sizeof(G_1);  break;
        case '2': d = G_2;  w = sizeof(G_2);  break;
        case '3': d = G_3;  w = sizeof(G_3);  break;
        case '4': d = G_4;  w = sizeof(G_4);  break;
        case '5': d = G_5;  w = sizeof(G_5);  break;
        case '6': d = G_6;  w = sizeof(G_6);  break;
        case '7': d = G_7;  w = sizeof(G_7);  break;
        case '8': d = G_8;  w = sizeof(G_8);  break;
        case '9': d = G_9;  w = sizeof(G_9);  break;
        case '.': d = G_DOT;w = sizeof(G_DOT);break;
        default: return false;
    }
    emitInto(outCols, outCount, d, w);
    return true;
}

void emitInto(uint8_t* outCols, uint16_t& outCount, const uint8_t* src, uint8_t len) {
    for (uint8_t j = 0; j < len && outCount < MAX_TEXT_COLUMNS; ++j) {
        outCols[outCount++] = src[j];
    }
}

// Forward declaration so appendSparkline can call buildColumns.
void buildColumns(const char* text, uint8_t* outCols, uint16_t& outCount);

// Append sparkline label + data columns to an existing column buffer.
// Caller has already set outCount. Does nothing if count == 0.
static void appendSparkline(const float* prices, uint8_t count,
                            uint8_t* outCols, uint16_t& outCount) {
    if (count == 0) return;

    // Normalize prices to 0..7 range.
    float minP = prices[0], maxP = prices[0];
    for (uint8_t i = 1; i < count; i++) {
        if (prices[i] < minP) minP = prices[i];
        if (prices[i] > maxP) maxP = prices[i];
    }
    float range = maxP - minP;
    if (range < 0.01f) range = 1.0f;

    // Gap before sparkline.
    for (uint8_t i = 0; i < 8 && outCount < MAX_TEXT_COLUMNS; i++)
        outCols[outCount++] = 0;

    // "BTC wkly" label using existing column builder.
    {
        uint8_t  labelCols[96];
        uint16_t labelCount;
        buildColumns("BTC wkly", labelCols, labelCount);
        for (uint16_t i = 0; i < labelCount && outCount < MAX_TEXT_COLUMNS; i++)
            outCols[outCount++] = labelCols[i];
    }

    // Compute heights first so we can connect adjacent points.
    uint8_t heights[28];  // SPARKLINE_MAX_SAMPLES
    for (uint8_t i = 0; i < count; i++) {
        float   normalized = (prices[i] - minP) / range;
        heights[i] = (uint8_t)(normalized * 7.0f + 0.5f);
    }

    // Invert heights to match the display's reverseBits() orientation.
    // The display applies reverseBits to every column; text glyphs are
    // pre-designed for this but raw sparkline columns aren't.
    // height 0 → bit 7 (visual bottom), height 7 → bit 0 (visual top).
    for (uint8_t i = 0; i < count; i++)
        heights[i] = 7 - heights[i];

    // Emit columns that connect adjacent points.
    for (uint8_t i = 0; i < count && outCount < MAX_TEXT_COLUMNS; i++) {
        uint8_t h     = heights[i];
        uint8_t nextH = (i + 1 < count) ? heights[i + 1] : h;
        uint8_t lo    = h < nextH ? h : nextH;
        uint8_t hi    = h > nextH ? h : nextH;
        uint8_t col   = (1U << (hi + 1)) - (1U << lo);
        outCols[outCount++] = col;
    }

    // Gap after sparkline.
    for (uint8_t i = 0; i < 8 && outCount < MAX_TEXT_COLUMNS; i++)
        outCols[outCount++] = 0;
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
        } else if (emitCustomGlyph(c, outCols, outCount)) {
            // custom 5x8 glyph emitted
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

void setTickerText(const char* priceText,
                   const float* sparklinePrices,
                   uint8_t sparklineCount) {
    buildColumns(priceText, scrollCols, scrollCount);
    appendSparkline(sparklinePrices, sparklineCount, scrollCols, scrollCount);
    strncpy(scrollText, priceText, MAX_SCROLL_TEXT);
    scrollText[MAX_SCROLL_TEXT] = '\0';
    scrollOffset = -WIDTH;
    hasPending = false;
}

void queueTickerText(const char* priceText,
                     const float* sparklinePrices,
                     uint8_t sparklineCount) {
    if (scrollCount == 0) {
        setTickerText(priceText, sparklinePrices, sparklineCount);
        return;
    }
    buildColumns(priceText, pendingCols, pendingCount);
    appendSparkline(sparklinePrices, sparklineCount, pendingCols, pendingCount);
    strncpy(pendingText, priceText, MAX_SCROLL_TEXT);
    pendingText[MAX_SCROLL_TEXT] = '\0';
    pendingQueuedAtOffset = scrollOffset;
    hasPending = true;
}

bool pendingPastHalf() {
    if (!hasPending) return false;
    int16_t cycle = (int16_t)scrollCount + INTER_TEXT_GAP;
    int16_t advanced = scrollOffset - pendingQueuedAtOffset;
    if (advanced < 0) advanced += cycle;
    return advanced >= (int16_t)(scrollCount / 2);
}

}  // namespace display
