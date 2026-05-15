# BTC Ticker Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build an ESP8266 firmware that fetches BTC/USD price from CoinGecko every 60s and displays it as a scrolling ticker on a 4-panel MAX7219 8x8 LED matrix (32x8 total), with a Knight Rider sweep during WiFi connection and a 3x3 inverted-spinner overlay during HTTP refreshes.

**Architecture:** Single Arduino sketch built with PlatformIO. State machine (CONNECTING / PROVISIONING / TICKER) drives the loop. Display is rendered each frame from a column-oriented framebuffer using `MD_MAX72XX` directly (no `MD_Parola` — we need spinner-over-text overlay). WiFi credentials are not in source; they live in the ESP's persistent flash region after a one-time Serial provisioning prompt.

**Tech Stack:**
- PlatformIO CLI, board `nodemcuv2`, framework `arduino`
- `MD_MAX72XX` (LED matrix driver, framebuffer)
- `ArduinoJson` v7 (parse CoinGecko response)
- `ESP8266WiFi`, `ESP8266HTTPClient`, `WiFiClientSecure` (bundled with ESP8266 Arduino core)
- Unity (native test framework, bundled with PlatformIO)

**Reference spec:** `docs/superpowers/specs/2026-05-15-btc-ticker-design.md`

---

## File structure

| File | Purpose |
|------|---------|
| `platformio.ini` | Build environments: `nodemcuv2` (hardware) + `native` (host tests) |
| `.gitignore` | Ignore `.pio/`, editor cruft |
| `src/main.cpp` | `setup()`, `loop()`, state machine |
| `src/display.h` / `.cpp` | Framebuffer init, Knight Rider sweep, text scroll, spinner overlay |
| `src/api.h` / `.cpp` | `fetchPrice(float& usd, float& change)` — HTTPS to CoinGecko, JSON parse |
| `src/wifi_provision.h` / `.cpp` | Serial SSID/password prompt, non-blocking line reader |
| `src/format.h` / `.cpp` | Pure formatters: `formatPrice`, `formatChange`, `formatTicker` |
| `test/test_format/test_format.cpp` | Unity tests for `format.cpp` (native env, no hardware) |
| `README.md` | Wiring, build, flash, first-boot provisioning |

`format.*` is the only logic with unit tests — it's pure (string in, string out) and runs on the host. Hardware/network code is verified by visual/serial inspection on the device.

---

## Task 1: Project scaffold

**Files:**
- Create: `platformio.ini`
- Create: `.gitignore`
- Create: `src/main.cpp` (stub)

- [ ] **Step 1: Write `platformio.ini`**

```ini
[platformio]
default_envs = nodemcuv2

[env:nodemcuv2]
platform = espressif8266
board = nodemcuv2
framework = arduino
monitor_speed = 115200
upload_speed = 921600
lib_deps =
    majicdesigns/MD_MAX72XX@^3.5.1
    bblanchon/ArduinoJson@^7.0.4

[env:native]
platform = native
test_framework = unity
build_flags = -std=gnu++17
```

- [ ] **Step 2: Write `.gitignore`**

```
.pio/
.vscode/
.idea/
*.swp
.DS_Store
```

- [ ] **Step 3: Write stub `src/main.cpp`**

```cpp
#include <Arduino.h>

void setup() {
  Serial.begin(115200);
  Serial.println("btc-ticker scaffold");
}

void loop() {}
```

- [ ] **Step 4: Verify build works**

Run: `pio run -e nodemcuv2`
Expected: `SUCCESS` (compiles, links, produces firmware.bin under `.pio/build/nodemcuv2/`). Do NOT upload yet.

- [ ] **Step 5: Verify native env builds**

Run: `pio run -e native` (will produce a no-op binary since main.cpp uses Arduino.h — this is expected to **fail** with `Arduino.h: No such file or directory`. Skip the failure for now; the native env only needs to work for the `test/` directory once we add tests in Task 2.)

Acceptable outcome: either success or the `Arduino.h not found` error. Do not panic.

- [ ] **Step 6: Commit**

```bash
git add platformio.ini .gitignore src/main.cpp
git commit -m "scaffold: PlatformIO project skeleton"
```

---

## Task 2: `format` module — pure formatters with unit tests

This module is the only one we can TDD properly. Everything else is hardware/network.

**Files:**
- Create: `src/format.h`
- Create: `src/format.cpp`
- Create: `test/test_format/test_format.cpp`

- [ ] **Step 1: Write failing tests**

Create `test/test_format/test_format.cpp`:

```cpp
#include <unity.h>
#include <string.h>
#include "../../src/format.h"

void setUp(void) {}
void tearDown(void) {}

void test_formatPrice_basic(void) {
    char buf[16];
    formatPrice(buf, sizeof(buf), 67234.0);
    TEST_ASSERT_EQUAL_STRING("$67,234", buf);
}

void test_formatPrice_rounds(void) {
    char buf[16];
    formatPrice(buf, sizeof(buf), 67234.56);
    TEST_ASSERT_EQUAL_STRING("$67,235", buf);
}

void test_formatPrice_six_digits(void) {
    char buf[16];
    formatPrice(buf, sizeof(buf), 100000.0);
    TEST_ASSERT_EQUAL_STRING("$100,000", buf);
}

void test_formatPrice_zero(void) {
    char buf[16];
    formatPrice(buf, sizeof(buf), 0.0);
    TEST_ASSERT_EQUAL_STRING("$0", buf);
}

void test_formatPrice_small(void) {
    char buf[16];
    formatPrice(buf, sizeof(buf), 42.0);
    TEST_ASSERT_EQUAL_STRING("$42", buf);
}

void test_formatChange_positive(void) {
    char buf[16];
    formatChange(buf, sizeof(buf), 2.3);
    TEST_ASSERT_EQUAL_STRING("+2.3%", buf);
}

void test_formatChange_negative(void) {
    char buf[16];
    formatChange(buf, sizeof(buf), -0.4);
    TEST_ASSERT_EQUAL_STRING("-0.4%", buf);
}

void test_formatChange_zero(void) {
    char buf[16];
    formatChange(buf, sizeof(buf), 0.0);
    TEST_ASSERT_EQUAL_STRING("+0.0%", buf);
}

void test_formatChange_rounds(void) {
    char buf[16];
    formatChange(buf, sizeof(buf), 2.349);
    TEST_ASSERT_EQUAL_STRING("+2.3%", buf);
}

void test_formatTicker(void) {
    char buf[48];
    formatTicker(buf, sizeof(buf), 67234.0, 2.3);
    TEST_ASSERT_EQUAL_STRING("BTC $67,234  +2.3%   ", buf);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_formatPrice_basic);
    RUN_TEST(test_formatPrice_rounds);
    RUN_TEST(test_formatPrice_six_digits);
    RUN_TEST(test_formatPrice_zero);
    RUN_TEST(test_formatPrice_small);
    RUN_TEST(test_formatChange_positive);
    RUN_TEST(test_formatChange_negative);
    RUN_TEST(test_formatChange_zero);
    RUN_TEST(test_formatChange_rounds);
    RUN_TEST(test_formatTicker);
    return UNITY_END();
}
```

- [ ] **Step 2: Create header so tests can link (still failing — no impl)**

Create `src/format.h`:

```cpp
#pragma once
#include <stddef.h>

void formatPrice(char* out, size_t outSize, double usd);
void formatChange(char* out, size_t outSize, double percent);
void formatTicker(char* out, size_t outSize, double usd, double percent);
```

- [ ] **Step 3: Run tests, verify they fail at link time**

Run: `pio test -e native`
Expected: link error mentioning `formatPrice`, `formatChange`, `formatTicker` undefined. Good — tests are wired up but unimplemented.

- [ ] **Step 4: Implement `format.cpp`**

Create `src/format.cpp`:

```cpp
#include "format.h"
#include <stdio.h>
#include <math.h>
#include <string.h>

static void insertCommas(char* buf) {
    // Walks the integer string and inserts ',' every 3 digits from the right.
    int len = (int)strlen(buf);
    int commas = (len - 1) / 3;
    if (commas <= 0) return;
    int newLen = len + commas;
    buf[newLen] = '\0';
    int src = len - 1;
    int dst = newLen - 1;
    int count = 0;
    while (src >= 0) {
        buf[dst--] = buf[src--];
        if (++count == 3 && src >= 0) {
            buf[dst--] = ',';
            count = 0;
        }
    }
}

void formatPrice(char* out, size_t outSize, double usd) {
    long rounded = (long)llround(usd);
    char digits[16];
    snprintf(digits, sizeof(digits), "%ld", rounded);
    insertCommas(digits);
    snprintf(out, outSize, "$%s", digits);
}

void formatChange(char* out, size_t outSize, double percent) {
    // Always show sign, one decimal.
    double rounded = round(percent * 10.0) / 10.0;
    if (rounded == 0.0) rounded = 0.0;  // normalize -0.0 → 0.0
    const char* sign = rounded < 0 ? "-" : "+";
    double abs_ = fabs(rounded);
    snprintf(out, outSize, "%s%.1f%%", sign, abs_);
}

void formatTicker(char* out, size_t outSize, double usd, double percent) {
    char priceBuf[16];
    char changeBuf[16];
    formatPrice(priceBuf, sizeof(priceBuf), usd);
    formatChange(changeBuf, sizeof(changeBuf), percent);
    snprintf(out, outSize, "BTC %s  %s   ", priceBuf, changeBuf);
}
```

- [ ] **Step 5: Run tests, verify pass**

Run: `pio test -e native`
Expected: `10 Tests 0 Failures 0 Ignored OK`.

- [ ] **Step 6: Commit**

```bash
git add src/format.h src/format.cpp test/test_format/test_format.cpp
git commit -m "feat: price/change/ticker string formatters with unit tests"
```

---

## Task 3: `display` module — initialization + Knight Rider sweep

**Files:**
- Create: `src/display.h`
- Create: `src/display.cpp`
- Modify: `src/main.cpp`

- [ ] **Step 1: Write `src/display.h`**

```cpp
#pragma once
#include <stdint.h>

namespace display {

void begin();                          // init MAX7219 chain
void clear();                          // zero framebuffer
void update();                         // push framebuffer to hardware
void setIntensity(uint8_t level);      // 0..15

// Knight Rider sweep: call every loop tick with millis(); advances internally.
void knightRiderStep(uint32_t now);

}  // namespace display
```

- [ ] **Step 2: Write `src/display.cpp`**

```cpp
#include "display.h"
#include <MD_MAX72xx.h>

namespace {

constexpr MD_MAX72XX::moduleType_t HARDWARE_TYPE = MD_MAX72XX::FC16_HW;
constexpr uint8_t NUM_DEVICES = 4;
constexpr uint8_t CS_PIN = 15;          // D8 on NodeMCU
constexpr uint8_t WIDTH = NUM_DEVICES * 8;  // 32 columns

MD_MAX72XX mx(HARDWARE_TYPE, CS_PIN, NUM_DEVICES);

// 32-column framebuffer (one byte per column, bit 0 = top row).
uint8_t fb[WIDTH];

// Knight Rider state
constexpr uint32_t KR_STEP_MS = 50;
uint32_t krLastStep = 0;
int8_t krPos = 0;
int8_t krDir = 1;

}  // namespace

namespace display {

void begin() {
    mx.begin();
    mx.control(MD_MAX72XX::INTENSITY, 3);   // dim default; tweak in main if desired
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
    // The MAX7219 modules in FC16 boards are wired so device 0 is the rightmost
    // physical panel. Column 0 of the LOGICAL framebuffer should appear at the
    // leftmost pixel. Map logical column c → hardware column (WIDTH - 1 - c).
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
    fb[krPos] = 0xFF;   // full 8-pixel column lit

    krPos += krDir;
    if (krPos >= (int8_t)WIDTH - 1) { krPos = WIDTH - 1; krDir = -1; }
    else if (krPos <= 0)            { krPos = 0;         krDir = 1;  }

    update();
}

}  // namespace display
```

> **Note:** The "device 0 is rightmost" mapping is correct for FC16-style 4-in-1 boards. If after flashing the sweep moves right-to-left instead of left-to-right, or appears mirrored, change `HARDWARE_TYPE` to `MD_MAX72XX::GENERIC_HW` or `MD_MAX72XX::PAROLA_HW` and re-test. This is the only knob to tune.

- [ ] **Step 3: Replace `src/main.cpp` to exercise the sweep**

```cpp
#include <Arduino.h>
#include "display.h"

void setup() {
    Serial.begin(115200);
    display::begin();
}

void loop() {
    display::knightRiderStep(millis());
}
```

- [ ] **Step 4: Build and upload**

Run: `pio run -e nodemcuv2 -t upload`
Expected: `SUCCESS`, ESP reboots.

- [ ] **Step 5: Visual check**

Open serial monitor: `pio device monitor` (Ctrl+C to exit).
Visual: a single bright column sweeps left → right → right → left across all 32 columns, ~50 ms per step, smoothly bouncing off both ends. If the column travels in only one direction, or jumps panel-to-panel discontinuously, change `HARDWARE_TYPE` in `display.cpp` and re-flash.

- [ ] **Step 6: Commit**

```bash
git add src/display.h src/display.cpp src/main.cpp
git commit -m "feat: display module with framebuffer and Knight Rider sweep"
```

---

## Task 4: `display` module — text scroll

**Files:**
- Modify: `src/display.h`
- Modify: `src/display.cpp`
- Modify: `src/main.cpp`

- [ ] **Step 1: Add scroll API to `src/display.h`**

Append inside the namespace, before the closing brace:

```cpp
// Set the text to scroll. Copies up to MAX_SCROLL_TEXT chars. Resets scroll
// position to start.
void setScrollText(const char* text);

// Advance scroll by one column at a fixed interval, redraw framebuffer.
void scrollStep(uint32_t now);
```

- [ ] **Step 2: Add scroll implementation to `src/display.cpp`**

In the anonymous namespace, after the Knight Rider state:

```cpp
constexpr uint32_t SCROLL_INTERVAL_MS = 60;
constexpr size_t  MAX_SCROLL_TEXT = 64;
constexpr size_t  MAX_TEXT_COLUMNS = MAX_SCROLL_TEXT * 8;  // generous upper bound

char     scrollText[MAX_SCROLL_TEXT + 1] = {0};
uint8_t  textColumns[MAX_TEXT_COLUMNS];
uint16_t textColumnCount = 0;
uint32_t scrollLastStep = 0;
int16_t  scrollOffset = 0;          // pixel column of textColumns currently at fb[0]

void rebuildTextColumns() {
    textColumnCount = 0;
    uint8_t charBuf[16];
    for (size_t i = 0; scrollText[i] != '\0'; ++i) {
        uint8_t w = mx.getChar((uint8_t)scrollText[i], sizeof(charBuf), charBuf);
        for (uint8_t j = 0; j < w && textColumnCount < MAX_TEXT_COLUMNS; ++j) {
            textColumns[textColumnCount++] = charBuf[j];
        }
        // 1-column space between glyphs
        if (textColumnCount < MAX_TEXT_COLUMNS) textColumns[textColumnCount++] = 0;
    }
}
```

Add to `namespace display` (the public section), after `knightRiderStep`:

```cpp
void setScrollText(const char* text) {
    strncpy(scrollText, text, MAX_SCROLL_TEXT);
    scrollText[MAX_SCROLL_TEXT] = '\0';
    rebuildTextColumns();
    scrollOffset = -WIDTH;   // start fully off-screen on the right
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
```

- [ ] **Step 3: Update `src/main.cpp` to exercise the scroll**

```cpp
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
```

- [ ] **Step 4: Build, upload, monitor**

Run: `pio run -e nodemcuv2 -t upload && pio device monitor`
Visual: the string `BTC $67,234  +2.3%   ` scrolls smoothly right-to-left across all 32 columns and loops continuously. Characters render correctly (no flipped/mirrored glyphs).

If glyphs appear upside-down or mirrored, the font orientation needs adjusting — call `mx.setFont(nullptr)` in `display::begin()` (already the default, so this should not be needed) and verify hardware type from Task 3.

- [ ] **Step 5: Commit**

```bash
git add src/display.h src/display.cpp src/main.cpp
git commit -m "feat: scrolling text on framebuffer"
```

---

## Task 5: `display` module — spinner overlay

**Files:**
- Modify: `src/display.h`
- Modify: `src/display.cpp`
- Modify: `src/main.cpp` (test harness only)

- [ ] **Step 1: Add spinner API to `src/display.h`**

Inside the namespace, after the scroll declarations:

```cpp
// Show/hide the 3x3 inverted-rotating spinner overlay in the top-right corner.
void setSpinnerActive(bool active);

// Advance spinner rotation; safe to call every loop tick. No-op if inactive.
void spinnerStep(uint32_t now);

// Draw spinner pixels onto the current framebuffer (call AFTER scrollStep,
// BEFORE update() if you want the spinner on top — note that scrollStep already
// calls update(); see main.cpp for the corrected ordering).
void drawSpinnerOverlay();
```

> The note above admits a constraint: `scrollStep` currently calls `update()` internally. We need to refactor that so the spinner can be ORed on top before the framebuffer is pushed to hardware. The next step does that refactor.

- [ ] **Step 2: Refactor `scrollStep` and `knightRiderStep` to not call `update()` internally**

In `src/display.cpp`, remove the `update();` line from the end of both `knightRiderStep` and `scrollStep`. The caller (`main.cpp`) is now responsible for calling `display::update()` once per frame after all draw operations.

- [ ] **Step 3: Add spinner state and implementation to `src/display.cpp`**

In the anonymous namespace, after the scroll state:

```cpp
constexpr uint32_t SPINNER_STEP_MS = 100;
constexpr uint8_t  SPINNER_X = WIDTH - 3;   // columns 29..31 (top-right)
constexpr uint8_t  SPINNER_Y = 0;           // rows 0..2 (top)

bool     spinnerActive = false;
uint32_t spinnerLastStep = 0;
uint8_t  spinnerGap = 0;                    // 0..7, position of dark pixel

// Clockwise perimeter positions of a 3x3, starting at top-left:
// 0=TL  1=T   2=TR
// 7=L   .   3=R
// 6=BL  5=B  4=BR
struct Pixel { uint8_t dx; uint8_t dy; };
const Pixel SPIN_PERIMETER[8] = {
    {0,0}, {1,0}, {2,0},
    {2,1},
    {2,2}, {1,2}, {0,2},
    {0,1},
};
```

In `namespace display`, after `scrollStep`:

```cpp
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
    for (uint8_t i = 0; i < 8; ++i) {
        if (i == spinnerGap) continue;  // skip the rotating gap
        uint8_t col = SPINNER_X + SPIN_PERIMETER[i].dx;
        uint8_t row = SPINNER_Y + SPIN_PERIMETER[i].dy;
        fb[col] |= (1 << row);
    }
}
```

- [ ] **Step 4: Update `src/main.cpp` for combined visual check**

```cpp
#include <Arduino.h>
#include "display.h"

void setup() {
    Serial.begin(115200);
    display::begin();
    display::setScrollText("BTC $67,234  +2.3%   ");
    display::setSpinnerActive(true);   // always on for this visual test
}

void loop() {
    uint32_t now = millis();
    display::scrollStep(now);
    display::spinnerStep(now);
    display::drawSpinnerOverlay();
    display::update();
}
```

- [ ] **Step 5: Build, upload, verify**

Run: `pio run -e nodemcuv2 -t upload && pio device monitor`
Visual checks:
- Text still scrolls smoothly across all 32 columns.
- A 3x3 block of lit pixels sits in the top-right corner.
- Within the 3x3 block, a single dark pixel (the "gap") rotates clockwise, advancing one position about every 100 ms.
- The spinner does NOT prevent the scrolling text from passing underneath — at moments when a tall glyph passes through the rightmost 3 columns, you should see it intersect the spinner block.

- [ ] **Step 6: Disable always-on spinner before committing**

Change `setSpinnerActive(true)` → `setSpinnerActive(false)` in `main.cpp` so the next task's main isn't left with a stuck-on spinner.

- [ ] **Step 7: Commit**

```bash
git add src/display.h src/display.cpp src/main.cpp
git commit -m "feat: 3x3 inverted-rotating spinner overlay"
```

---

## Task 6: `wifi_provision` module — Serial-based SSID/password entry

**Files:**
- Create: `src/wifi_provision.h`
- Create: `src/wifi_provision.cpp`
- Modify: `src/main.cpp` (temporary harness)

- [ ] **Step 1: Write `src/wifi_provision.h`**

```cpp
#pragma once
#include <Arduino.h>

namespace wifi_provision {

// Print the SSID prompt header to Serial. Call once when entering provisioning.
void printPrompt();

// Non-blocking. Reads characters from Serial. Returns true exactly once,
// when both SSID and password lines have been received. Writes results into
// the provided String references (caller-owned).
//
// Behaviour:
//   - First line collected → "SSID" captured; echoes characters as typed.
//   - Second line collected → "password" captured; echoes '*' per char.
//   - Lines are terminated by '\n' (CR is ignored).
//   - Backspace handling is intentionally omitted.
bool readCredsNonBlocking(String& ssidOut, String& passOut);

// Reset internal state so the next call starts fresh.
void reset();

}  // namespace wifi_provision
```

- [ ] **Step 2: Write `src/wifi_provision.cpp`**

```cpp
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
            Serial.write(c);    // echo
        } else if (stage == Stage::WAIT_PASS) {
            passBuf += c;
            Serial.write('*');  // masked echo
        }
    }
    return false;
}

}  // namespace wifi_provision
```

- [ ] **Step 3: Update `src/main.cpp` as a temporary harness**

```cpp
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
    display::knightRiderStep(now);  // sweep instead of scroll? - just leave scroll for visibility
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
```

> The two calls `scrollStep` AND `knightRiderStep` will fight each other for the framebuffer — that's fine for this harness; ignore the visual. We only care that Serial I/O works.

- [ ] **Step 4: Build, upload, test interactively**

Run: `pio run -e nodemcuv2 -t upload && pio device monitor`

Expected Serial transcript (your input shown in `<>`):

```
[WiFi] No saved credentials or saved network not reachable.
SSID: <MyNetwork><Enter>
Pass: <secret123><Enter>
Got SSID: 'MyNetwork'
Got Pass: 'secret123'
[WiFi] No saved credentials or saved network not reachable.
SSID:
```

(The prompt re-fires because `promptShown` is reset.) Verify:
- SSID characters echo as typed.
- Password characters echo as `*`.
- After Enter on password line, both captured strings are printed correctly.
- The display continues animating without freezing during input.

- [ ] **Step 5: Commit**

```bash
git add src/wifi_provision.h src/wifi_provision.cpp src/main.cpp
git commit -m "feat: serial-based wifi credential provisioning"
```

---

## Task 7: `api` module — CoinGecko HTTPS fetch

**Files:**
- Create: `src/api.h`
- Create: `src/api.cpp`
- Modify: `src/main.cpp` (temporary harness)

- [ ] **Step 1: Write `src/api.h`**

```cpp
#pragma once

namespace api {

// Fetches BTC/USD price and 24h change percent from CoinGecko.
// Returns true on success, writing into the output parameters.
// Returns false on any error (HTTP, JSON, TLS); outputs are unchanged on failure.
// Blocking call: typically 200-800ms.
bool fetchPrice(float& usdOut, float& change24hOut);

}  // namespace api
```

- [ ] **Step 2: Write `src/api.cpp`**

```cpp
#include "api.h"
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <ArduinoJson.h>

namespace {

constexpr char URL[] =
    "https://api.coingecko.com/api/v3/simple/price"
    "?ids=bitcoin&vs_currencies=usd&include_24hr_change=true";
constexpr uint16_t HTTP_TIMEOUT_MS = 8000;

}  // namespace

namespace api {

bool fetchPrice(float& usdOut, float& change24hOut) {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println(F("[api] wifi not connected"));
        return false;
    }

    std::unique_ptr<BearSSL::WiFiClientSecure> client(new BearSSL::WiFiClientSecure);
    client->setInsecure();    // skip cert validation (hobby project, public data)

    HTTPClient http;
    http.setTimeout(HTTP_TIMEOUT_MS);
    if (!http.begin(*client, URL)) {
        Serial.println(F("[api] http.begin failed"));
        return false;
    }

    int status = http.GET();
    if (status != 200) {
        Serial.print(F("[api] HTTP status: "));
        Serial.println(status);
        http.end();
        return false;
    }

    String payload = http.getString();
    http.end();

    // Expected: {"bitcoin":{"usd":67234.0,"usd_24h_change":2.3}}
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, payload);
    if (err) {
        Serial.print(F("[api] JSON parse error: "));
        Serial.println(err.c_str());
        return false;
    }

    JsonVariant usd    = doc["bitcoin"]["usd"];
    JsonVariant change = doc["bitcoin"]["usd_24h_change"];
    if (!usd.is<float>() && !usd.is<double>() && !usd.is<int>()) {
        Serial.println(F("[api] missing 'bitcoin.usd'"));
        return false;
    }
    if (!change.is<float>() && !change.is<double>() && !change.is<int>()) {
        Serial.println(F("[api] missing 'bitcoin.usd_24h_change'"));
        return false;
    }

    usdOut       = usd.as<float>();
    change24hOut = change.as<float>();
    return true;
}

}  // namespace api
```

- [ ] **Step 3: Update `src/main.cpp` as a temporary fetch harness**

This harness assumes credentials are already saved in flash from Task 6. If they aren't, the harness will block on WiFi forever — flash Task 6's main again first if needed to re-provision.

```cpp
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include "api.h"

uint32_t lastFetch = 0;

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println();
    Serial.println(F("[harness] connecting with saved creds..."));
    WiFi.mode(WIFI_STA);
    WiFi.begin();
    while (WiFi.status() != WL_CONNECTED) {
        delay(200);
        Serial.print('.');
    }
    Serial.println();
    Serial.print(F("[harness] connected, IP: "));
    Serial.println(WiFi.localIP());
}

void loop() {
    if (millis() - lastFetch < 60000 && lastFetch != 0) return;
    lastFetch = millis();

    float usd = 0, change = 0;
    if (api::fetchPrice(usd, change)) {
        Serial.print(F("[harness] BTC/USD: "));
        Serial.print(usd);
        Serial.print(F("  24h: "));
        Serial.print(change);
        Serial.println('%');
    } else {
        Serial.println(F("[harness] fetch failed"));
    }
}
```

- [ ] **Step 4: Build, upload, watch Serial**

Run: `pio run -e nodemcuv2 -t upload && pio device monitor`

Expected (after ~5 s for WiFi association):
```
[harness] connecting with saved creds.....
[harness] connected, IP: 192.168.x.x
[harness] BTC/USD: 67234.00  24h: 2.30%
```
…and another fetch about 60 seconds later.

Failure cases to also verify (manually):
- Unplug router → `[harness] fetch failed` in Serial, no reboot.
- Reconnect router → next fetch succeeds.

- [ ] **Step 5: Commit**

```bash
git add src/api.h src/api.cpp src/main.cpp
git commit -m "feat: coingecko HTTPS fetch + JSON parse"
```

---

## Task 8: `main.cpp` — full state machine

**Files:**
- Modify: `src/main.cpp` (final version, replacing all harness code)

- [ ] **Step 1: Write the final `src/main.cpp`**

```cpp
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include "display.h"
#include "wifi_provision.h"
#include "api.h"
#include "format.h"

namespace {

enum class State { CONNECTING, PROVISIONING, TICKER };

constexpr uint32_t PROVISIONING_TIMEOUT_MS = 15000;
constexpr uint32_t FETCH_INTERVAL_MS       = 60000;
constexpr uint32_t SPINNER_TAIL_MS         = 300;

State    state               = State::CONNECTING;
uint32_t connectStarted      = 0;
uint32_t lastFetchStart      = 0;
uint32_t fetchEndedAt        = 0;
bool     hasFetchedOnce      = false;
char     scrollBuf[48]       = "BTC  --     ";

void enterConnecting(uint32_t now) {
    state = State::CONNECTING;
    connectStarted = now;
    WiFi.mode(WIFI_STA);
    WiFi.begin();   // use saved credentials, if any
}

void enterProvisioning() {
    state = State::PROVISIONING;
    wifi_provision::printPrompt();
}

void enterTicker(uint32_t now) {
    state = State::TICKER;
    display::setScrollText(scrollBuf);
    // Force immediate fetch by setting lastFetchStart in the past.
    lastFetchStart = now - FETCH_INTERVAL_MS;
}

void doFetch(uint32_t now) {
    lastFetchStart = now;
    display::setSpinnerActive(true);
    display::update();   // make spinner visible BEFORE the blocking call

    float usd = 0, change = 0;
    bool ok = api::fetchPrice(usd, change);

    if (ok) {
        formatTicker(scrollBuf, sizeof(scrollBuf), usd, change);
        display::setScrollText(scrollBuf);
        hasFetchedOnce = true;
    }
    fetchEndedAt = millis();
    // spinner stays active for the tail; loop() turns it off
}

}  // namespace

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println();
    Serial.println(F("[btc-ticker] boot"));

    display::begin();
    display::setIntensity(3);
    enterConnecting(millis());
}

void loop() {
    uint32_t now = millis();

    switch (state) {
        case State::CONNECTING:
            display::knightRiderStep(now);
            display::update();
            if (WiFi.status() == WL_CONNECTED) {
                Serial.print(F("[btc-ticker] wifi up, IP: "));
                Serial.println(WiFi.localIP());
                enterTicker(now);
            } else if (now - connectStarted >= PROVISIONING_TIMEOUT_MS) {
                enterProvisioning();
            }
            break;

        case State::PROVISIONING:
            display::knightRiderStep(now);
            display::update();
            {
                String ssid, pass;
                if (wifi_provision::readCredsNonBlocking(ssid, pass)) {
                    Serial.print(F("[btc-ticker] saving creds for SSID: "));
                    Serial.println(ssid);
                    WiFi.begin(ssid.c_str(), pass.c_str());  // persists to flash
                    wifi_provision::reset();
                    enterConnecting(now);
                }
            }
            break;

        case State::TICKER:
            if (WiFi.status() != WL_CONNECTED) {
                Serial.println(F("[btc-ticker] wifi dropped"));
                enterConnecting(now);
                break;
            }
            if (now - lastFetchStart >= FETCH_INTERVAL_MS) {
                doFetch(now);
            }
            // Spinner tail: turn off SPINNER_TAIL_MS after fetch ended.
            if (fetchEndedAt != 0 && now - fetchEndedAt >= SPINNER_TAIL_MS) {
                display::setSpinnerActive(false);
            }
            display::scrollStep(now);
            display::spinnerStep(now);
            display::drawSpinnerOverlay();
            display::update();
            break;
    }
}
```

- [ ] **Step 2: Build**

Run: `pio run -e nodemcuv2`
Expected: `SUCCESS`.

- [ ] **Step 3: Upload**

Run: `pio run -e nodemcuv2 -t upload`

- [ ] **Step 4: Full integration check**

Run: `pio device monitor`

Walk through these scenarios:

1. **Cold boot with saved creds (normal case):**
   Serial: `[btc-ticker] boot` → `[btc-ticker] wifi up, IP: ...` within ~5 s.
   Display: Knight Rider sweep visible during connect → switches to scrolling `BTC $... +...%` once a fetch completes.
   Spinner appears in the top-right for ~200-800 ms during each fetch and again 60 s later.

2. **First-ever boot or wrong saved creds:**
   Serial: after 15 s without connect, prints `[WiFi] No saved credentials...` and `SSID:`.
   Type SSID and Enter, password and Enter.
   Serial confirms saved; sweep continues; WiFi connects within seconds; ticker starts.

3. **Mid-run WiFi drop:**
   Unplug router. Within a few seconds Serial logs `[btc-ticker] wifi dropped`. Display reverts to Knight Rider sweep.
   Plug router back. Display returns to ticker. Last known price scrolls; next fetch succeeds.

4. **API failure:**
   Block `api.coingecko.com` in your router DNS (or pull internet but leave WiFi up). Serial logs `[api] HTTP status:` or similar every 60 s. Display continues showing the last good price; spinner still appears briefly per fetch attempt; no crash; no reboot.

5. **Soak test:**
   Leave running for 30+ minutes. Expect zero resets, stable memory (no observable degradation in Serial output).

- [ ] **Step 5: Commit**

```bash
git add src/main.cpp
git commit -m "feat: full state machine - connecting/provisioning/ticker"
```

---

## Task 9: README

**Files:**
- Create: `README.md`

- [ ] **Step 1: Write `README.md`**

```markdown
# btc-ticker

ESP8266 firmware that displays the current BTC/USD price and 24h change on a 4-panel MAX7219 8x8 LED matrix (32x8 total) as a scrolling ticker.

## Hardware

- **MCU:** ESP-12E module ("ESP8266mod" by AI-Thinker) on a NodeMCU v1.0 development board.
- **Display:** 4× MAX7219-driven 8x8 LED matrix modules (1088AS panels), daisy-chained, FC16 "4-in-1" form factor.

### Wiring

| Display pin | NodeMCU label | GPIO |
|-------------|---------------|------|
| VCC         | VIN (5V)      | —    |
| GND         | GND           | —    |
| DIN         | D7            | 13   |
| CS          | D8            | 15   |
| CLK         | D5            | 14   |

USB power is sufficient at the default brightness (3/15). For higher brightness, use a 5V supply rated for at least 1A.

## Build

Requires [PlatformIO Core](https://platformio.org/install/cli).

```bash
pio run                         # build hardware firmware
pio run -t upload               # flash via USB
pio device monitor              # serial monitor (115200 baud)
pio test -e native              # run unit tests for the formatter on the host
```

## First-boot setup

The firmware does not contain WiFi credentials. On first boot:

1. Flash the firmware.
2. Open the serial monitor.
3. After ~15 s the device prints:
   ```
   [WiFi] No saved credentials or saved network not reachable.
   SSID:
   ```
4. Type your SSID and press Enter, then your password and press Enter.
5. Credentials are saved to the ESP's flash and survive re-flashing the sketch. Subsequent boots connect automatically.

If you need to change networks, either flash a fresh ESP, or run `WiFi.disconnect(true, true)` in a one-off sketch to wipe the saved creds.

## Display behaviour

- Boot / WiFi reconnect: a single column sweeps left↔right across all 32 columns ("Knight Rider").
- Ticker: `BTC $67,234  +2.3%` scrolls right-to-left, looping forever.
- During each 60 s price refresh, a 3x3 "rotating gap" spinner appears in the top-right corner overlaying the ticker.
```

- [ ] **Step 2: Commit**

```bash
git add README.md
git commit -m "docs: README with wiring, build, first-boot instructions"
```

---

## Done

- All spec sections covered: hardware, software stack, wiring, display modes (CONNECTING / PROVISIONING / TICKER), spinner overlay, control flow, error handling, file layout, testing.
- Unit tests exist for the only pure module (`format`).
- Hardware-in-loop checks are explicit, with expected Serial output and visual outcomes for each.
- Each task ends in a commit; ten focused commits in total.
