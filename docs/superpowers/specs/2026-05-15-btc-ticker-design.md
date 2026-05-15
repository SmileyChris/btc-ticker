# ESP8266 Bitcoin Ticker — Design

**Date:** 2026-05-15
**Status:** Draft

## Goal

Build a Bitcoin price ticker that scrolls the current BTC/USD price and 24h change across a 32x8 LED matrix display driven by an ESP8266. A small spinner overlays the scrolling text while a price refresh is in flight.

## Hardware

- **MCU:** ESP-12E module (AI-Thinker "ESP8266mod") on a NodeMCU-style development board.
- **Display:** 4× MAX7219-driven 8x8 LED matrix modules (1088AS panels), daisy-chained to form a single 32x8 display. Hardware type assumed `FC16_HW` (most common variant of the 4-in-1 module); confirmed empirically on first flash — if mirrored/rotated, switch to `GENERIC_HW` or `PAROLA_HW`.

### Wiring

| Display pin | NodeMCU pin | GPIO |
|-------------|-------------|------|
| VCC         | VIN (5V)    | —    |
| GND         | GND         | —    |
| DIN         | D7          | 13 (HSPI MOSI) |
| CS          | D8          | 15           |
| CLK         | D5          | 14 (HSPI SCK)  |

Power: 4 matrices at full brightness can exceed 1A. USB from a laptop is sufficient for default brightness (~3/15). External 5V supply recommended for sustained max brightness.

## Software stack

- **Build:** PlatformIO CLI. `platformio.ini` pins board, framework, and library versions.
- **Framework:** Arduino for ESP8266 (`platform = espressif8266`).
- **Libraries:**
  - `MD_MAX72XX` — low-level MAX7219 driver and framebuffer.
  - `Adafruit GFX` (optional — used only if convenient for text rendering; otherwise rely on `MD_MAX72XX`'s built-in font).
  - `ArduinoJson` v7 — parse CoinGecko response.
  - `ESP8266WiFi`, `ESP8266HTTPClient`, `WiFiClientSecure` — bundled with the Arduino-ESP8266 core.

MD_Parola is **not** used. We need to overlay the spinner on top of the scrolling text, and Parola's zone model gives non-overlapping regions. Direct framebuffer control via `MD_MAX72XX` is simpler than fighting the abstraction.

## Display behavior

The display has four states: CONNECTING, PROVISIONING, TICKER, and (transient) refresh overlay drawn on top of TICKER. Visually, CONNECTING and PROVISIONING look the same — the Knight Rider sweep — but they differ in what the loop is doing in the background.

### 1. Boot / connecting

Active from power-on. Knight Rider sweep: a single bright column moves left → right → left across all 32 columns at ~50 ms/step. Other pixels off. The sweep keeps running while WiFi attempts to associate using saved credentials. Transitions to TICKER mode the moment `WiFi.status() == WL_CONNECTED`. If `PROVISIONING_TIMEOUT_MS` (15 s) elapses with no connection, transitions to PROVISIONING — the sweep continues but the loop now also reads from Serial.

### 1b. Provisioning

Entered when CONNECTING times out. The display continues the Knight Rider sweep. On Serial:

```
[WiFi] No saved credentials or saved network not reachable.
SSID: _
Pass: _
```

Input is read with non-blocking `Serial.available()` polling between sweep frames so the animation never stalls. Password input is echoed as `*` per character. After both lines are received, the loop calls `WiFi.begin(ssid, pass)` and returns to CONNECTING. If the new credentials also fail, the cycle repeats.

### 2. Ticker (steady state)

Continuously scrolling text across the full 32x8 display, right → left, at one pixel per `SCROLL_INTERVAL_MS` (default 60 ms). When the rightmost character has scrolled fully off-screen on the left, the buffer wraps and the loop continues.

Text format: `BTC $67,234  +2.3%   ` (trailing spaces give breathing room before the message repeats). The change sign is `+` or `-`; no Unicode arrows (5x7 ASCII font only).

Number formatting:
- Integer USD with thousands separator: `$67,234`.
- Percent with one decimal: `+2.3%`, `-0.4%`.

### 3. Refresh spinner overlay

A 3x3 spinner is rendered on top of the scrolling text in the top-right corner of the display — rows 0–2, columns 29–31. 7 of the 8 perimeter pixels are lit at any time; the single *unlit* pixel (the "gap") rotates clockwise around the perimeter, advancing one position every ~100 ms. The center pixel stays off. The effect is a near-solid 3x3 block with a chasing dark gap, visually brighter than a single-dot spinner.

The spinner is drawn only while a fetch is in flight, plus a brief ~300 ms tail after the fetch returns so a fast response is still visible. The underlying scroll buffer is unmodified; the spinner pixels are ORed on top after the text is drawn each frame.

## Network and data

- **WiFi credentials:** no credentials in source or build environment. The ESP8266 Arduino core persists the last successful SSID/password to a dedicated flash region (`WiFi.persistent(true)` is the default), and these survive re-flashing the sketch. On boot the firmware calls `WiFi.begin()` with no arguments to use saved credentials. If no connection is established within `PROVISIONING_TIMEOUT_MS` (15 s), the firmware enters a Serial provisioning prompt: it asks for SSID, then password (echoed as `*`), over the USB serial console (115200 baud) and calls `WiFi.begin(ssid, pass)`, which saves them to flash. Provisioning re-prompts on every boot until a connection succeeds — once a network is reachable, the device starts in CONNECTING and proceeds straight to TICKER without ever entering PROVISIONING again.
- **API:** CoinGecko `GET https://api.coingecko.com/api/v3/simple/price?ids=bitcoin&vs_currencies=usd&include_24hr_change=true`.
- **TLS:** `WiFiClientSecure` with `setInsecure()`. We do not pin certificates — acceptable for a hobby project displaying public data; avoids the maintenance burden of rotating root CAs.
- **Refresh interval:** 60 seconds between fetches (`FETCH_INTERVAL_MS = 60000`). Measured from the start of the previous successful fetch.
- **Parse:** ArduinoJson extracts `bitcoin.usd` (number) and `bitcoin.usd_24h_change` (number). Both are required; missing either is treated as a fetch failure.

## Control flow

```
setup():
  Serial.begin(115200)
  display.begin(); set intensity
  state = CONNECTING
  connectStarted = millis()
  WiFi.begin()                     // uses saved creds from flash
  // loop() handles the rest

loop():
  now = millis()

  switch (state):
    CONNECTING:
      knightRiderStep(now)
      if WiFi.status() == WL_CONNECTED:
        state = TICKER
        scheduleFetchNow()
      else if now - connectStarted >= PROVISIONING_TIMEOUT_MS:
        state = PROVISIONING
        printProvisioningPrompt()

    PROVISIONING:
      knightRiderStep(now)
      if readSerialCredsNonBlocking(&ssid, &pass):   // returns true once both lines complete
        WiFi.begin(ssid, pass)      // persists to flash automatically
        state = CONNECTING
        connectStarted = now

    TICKER:
      if now - lastFetchStart >= FETCH_INTERVAL_MS:
        startFetch()               // sets fetchInProgress = true
        fetchPrice()               // blocking HTTPS call (200–800 ms)
        endFetch()                 // updates displayText or keeps prior; clears spinner-tail timer

      if WiFi.status() != WL_CONNECTED:
        state = CONNECTING
        WiFi.reconnect()

      scrollStep(now)              // advance scroll offset, redraw text
      if fetchInProgress || now - fetchEnded < SPINNER_TAIL_MS:
        drawSpinner(now)           // OR spinner pixels on top
      display.update()
```

The scroll animation pauses for the duration of the HTTP call (call blocks the loop). The spinner is drawn before and after the call but not during — the user sees the spinner appear, then the next scroll frame includes the new price. This is acceptable: HTTP latency is small relative to the 60 s cadence.

## Error handling

| Condition | Behavior |
|-----------|----------|
| No saved credentials, or saved network unreachable | After 15 s in CONNECTING, transition to PROVISIONING. Knight Rider continues; Serial prompts for SSID/pass. |
| User enters wrong credentials at Serial prompt | `WiFi.begin(ssid, pass)` still saves them; CONNECTING times out again; PROVISIONING re-prompts. |
| WiFi drops mid-run | State returns to CONNECTING; sweep resumes; `WiFi.begin()` (no args) re-attempts with saved creds. Last `displayText` is preserved and reused when WiFi returns. |
| HTTP non-200, timeout, or TLS error | Log to Serial. Keep prior `displayText`. Next fetch attempted at the regular interval. |
| JSON parse fail / missing fields | Same as HTTP fail. |
| First fetch fails | `displayText` stays at its initial value: `"BTC  --     "`. Subsequent fetches retry. |

No retry-with-backoff. The 60 s interval is itself slow enough to be polite to the API. No on-display error indicator beyond the absence of a price update — keeps the visual simple.

## File layout

```
btc-ticker/
  platformio.ini
  src/
    main.cpp              # setup, loop, state machine
    display.cpp / .h      # framebuffer, scroll, spinner, knight-rider
    api.cpp / .h          # fetchPrice(), JSON parse
    wifi_provision.cpp / .h  # Serial-based SSID/pass entry
    format.cpp / .h       # price/percent formatting (pure, testable on host)
  test/
    test_format/          # PlatformIO native unit tests for format.cpp
  .gitignore
  README.md
```

Splitting into `display`, `api`, `format` modules keeps `main.cpp` small and lets `format.cpp` be unit-tested on the host without hardware.

## Testing

- **Unit (host):** `format.cpp` is pure — given a float USD and float percent, returns a `String`. PlatformIO `[env:native]` runs these without flashing. Cases: large numbers (`$100,000`), zero, negative change, fractional cents (rounded).
- **Hardware-in-loop (manual):**
  1. Flash → Knight Rider sweep visible, price appears within ~10 s and scrolls.
  2. Spinner visible in top-right corner during refresh (every 60 s).
  3. Pull WiFi → display returns to Knight Rider within ~5 s.
  4. Block `api.coingecko.com` (router DNS rule) → last price persists, no crash, no reboot. Watch Serial for repeated failure logs.
  5. Leave running 24 h → no memory leaks, no watchdog resets.

## Out of scope (deliberate YAGNI)

- Captive portal / WiFiManager — Serial provisioning chosen for simplicity.
- Multiple currencies or coins — BTC/USD only.
- OTA updates.
- Brightness auto-adjust from ambient light.
- Web UI for config.
- Persistent storage of last price across reboots.

These can be added later without restructuring the state machine.
