#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <Ticker.h>
#include "display.h"
#include "wifi_provision.h"
#include "api.h"
#include "format.h"

// Glyph showcase mode: when defined, scrolls every custom glyph and skips all
// network work. Useful for visual font debugging.
// #define GLYPH_TEST 1

namespace {

enum class State { CONNECTING, PROVISIONING, TICKER };

constexpr uint32_t PROVISIONING_TIMEOUT_MS       = 30000;
constexpr uint32_t PROVISIONING_RETRY_INTERVAL_MS = 30000;
constexpr uint32_t FETCH_INTERVAL_MS              = 60000;
constexpr uint32_t SPINNER_TAIL_MS                = 300;
constexpr uint32_t DISPLAY_TICK_MS                = 100;
constexpr uint32_t SPARKLINE_SAMPLE_INTERVAL_MS   = 21600000;  // 6 h
constexpr uint8_t  SPARKLINE_MAX_SAMPLES          = 28;        // 7 d × 4/d

State    state               = State::CONNECTING;
uint32_t connectStarted      = 0;
uint32_t provisioningStarted = 0;
uint32_t lastFetchStart      = 0;
uint32_t fetchEndedAt        = 0;
bool     firstFetchDone      = false;
char     scrollBuf[48]       = {0};

float    sparklinePrices[SPARKLINE_MAX_SAMPLES] = {0};
uint8_t  sparklineCount = 0;
uint8_t  sparklineIndex = 0;
uint32_t lastSparklineSample = 0;

void sampleSparkline(float nzd) {
    uint32_t now = millis();
    if (lastSparklineSample != 0
        && now - lastSparklineSample < SPARKLINE_SAMPLE_INTERVAL_MS)
        return;
    lastSparklineSample = now;
    sparklinePrices[sparklineIndex] = nzd;
    sparklineIndex = (sparklineIndex + 1) % SPARKLINE_MAX_SAMPLES;
    if (sparklineCount < SPARKLINE_MAX_SAMPLES) sparklineCount++;
}

Ticker displayTicker;

void enterConnecting(uint32_t now) {
    state = State::CONNECTING;
    connectStarted = now;
    WiFi.mode(WIFI_STA);
    WiFi.begin();
}

void enterProvisioning(uint32_t now) {
    state = State::PROVISIONING;
    provisioningStarted = now;
    wifi_provision::printPrompt();
}

bool doFetch(uint32_t now) {
    lastFetchStart = now;
    fetchEndedAt = 0;                 // mark "fetch in progress" so auto-clear can't fire mid-fetch
    // During the first fetch (CONNECTING state), the Knight Rider sweep is
    // already the loading indicator — no spinner needed. Only show the
    // spinner during periodic refreshes in TICKER state.
    if (state == State::TICKER) {
        display::setSpinnerActive(true);
    }

    float nzd = 0, usd = 0, change = 0;
    bool ok = api::fetchPrice(nzd, usd, change);

    if (ok) {
        formatTicker(scrollBuf, sizeof(scrollBuf), nzd, usd, change);
        sampleSparkline(nzd);
        display::queueTickerText(scrollBuf, sparklinePrices, sparklineCount);
    }
    fetchEndedAt = millis();
    return ok;
}

// Driven by Ticker every DISPLAY_TICK_MS. Also fires during blocking HTTPS
// calls (via BearSSL's internal optimistic_yield), so animations don't freeze.
void displayTick() {
    uint32_t now = millis();

    switch (state) {
        case State::CONNECTING:
        case State::PROVISIONING:
            display::knightRiderStep(now);
            break;
        case State::TICKER:
            display::scrollStep(now);
            break;
    }

    // Spinner clears after the post-fetch tail elapses AND either:
    //   - there's no pending swap (first fetch / steady state), or
    //   - the queued swap is well underway: current text's first half has
    //     scrolled off, so the user has clearly seen the spinner.
    if (fetchEndedAt != 0
        && now - fetchEndedAt >= SPINNER_TAIL_MS
        && (!display::hasPendingSwap() || display::pendingPastHalf())) {
        display::setSpinnerActive(false);
    }

    display::spinnerStep(now);
    display::drawSpinnerOverlay();
    display::update();
}

}  // namespace

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println();
    Serial.println(F("[btc-ticker] boot"));

    display::begin();
    display::setIntensity(3);

#ifdef GLYPH_TEST
    display::setScrollText("B T C N Z U S D 0 1 2 3 4 5 6 7 8 9 . % ( ) k $ \x80 \x81");
    state = State::TICKER;
    firstFetchDone = true;
#else
    enterConnecting(millis());
#endif

    displayTicker.attach_ms(DISPLAY_TICK_MS, displayTick);
}

void loop() {
#ifdef GLYPH_TEST
    yield();
    return;
#endif

    uint32_t now = millis();

    switch (state) {
        case State::CONNECTING:
            if (WiFi.status() == WL_CONNECTED) {
                if (firstFetchDone) {
                    state = State::TICKER;
                } else if (lastFetchStart == 0 || now - lastFetchStart >= FETCH_INTERVAL_MS) {
                    bool ok = doFetch(now);
                    if (ok) {
                        firstFetchDone = true;

                        // Replace the flat single-sample buffer with real
                        // 7-day historical data from CoinGecko.
                        uint8_t histCount = api::fetchSparklineHistory(
                            sparklinePrices, SPARKLINE_MAX_SAMPLES);
                        if (histCount > 0) {
                            sparklineCount = histCount;
                            sparklineIndex = 0;
                            lastSparklineSample = now;
                            // Rebuild scroll buffer to include the sparkline.
                            display::setTickerText(scrollBuf,
                                                   sparklinePrices,
                                                   sparklineCount);
                        }

                        Serial.print(F("[btc-ticker] data ready, IP: "));
                        Serial.println(WiFi.localIP());
                        state = State::TICKER;
                    }
                }
            } else if (now - connectStarted >= PROVISIONING_TIMEOUT_MS) {
                enterProvisioning(now);
            }
            break;

        case State::PROVISIONING: {
            // If WiFi came back on its own, recover automatically.
            if (WiFi.status() == WL_CONNECTED) {
                Serial.println(F("[btc-ticker] WiFi recovered, leaving provisioning"));
                wifi_provision::reset();
                if (firstFetchDone) {
                    state = State::TICKER;
                } else {
                    enterConnecting(now);
                }
                break;
            }

            String ssid, pass;
            if (wifi_provision::readCredsNonBlocking(ssid, pass)) {
                Serial.print(F("[btc-ticker] saving creds for SSID: "));
                Serial.println(ssid);
                WiFi.begin(ssid.c_str(), pass.c_str());
                wifi_provision::reset();
                enterConnecting(now);
                break;
            }

            // Periodically retry saved credentials while waiting for Serial.
            if (now - provisioningStarted >= PROVISIONING_RETRY_INTERVAL_MS) {
                Serial.println(F("[btc-ticker] retrying saved WiFi credentials..."));
                provisioningStarted = now;
                WiFi.begin();
            }
            break;
        }

        case State::TICKER:
            if (WiFi.status() != WL_CONNECTED) {
                Serial.println(F("[btc-ticker] wifi dropped"));
                enterConnecting(now);
                break;
            }
            if (now - lastFetchStart >= FETCH_INTERVAL_MS) {
                doFetch(now);
            }
            break;
    }
}
