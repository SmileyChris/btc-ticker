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
bool     firstFetchDone      = false;
char     scrollBuf[48]       = {0};

void enterConnecting(uint32_t now) {
    state = State::CONNECTING;
    connectStarted = now;
    WiFi.mode(WIFI_STA);
    WiFi.begin();
}

void enterProvisioning() {
    state = State::PROVISIONING;
    wifi_provision::printPrompt();
}

bool doFetch(uint32_t now) {
    lastFetchStart = now;
    display::setSpinnerActive(true);
    display::drawSpinnerOverlay();   // overlay spinner onto current fb before blocking call
    display::update();

    float nzd = 0, change = 0;
    bool ok = api::fetchPrice(nzd, change);

    if (ok) {
        formatTicker(scrollBuf, sizeof(scrollBuf), nzd, change);
        display::queueScrollText(scrollBuf);
    }
    fetchEndedAt = millis();
    return ok;
}

void maybeClearSpinner(uint32_t now) {
    if (fetchEndedAt != 0 && now - fetchEndedAt >= SPINNER_TAIL_MS) {
        display::setSpinnerActive(false);
    }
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

            if (WiFi.status() == WL_CONNECTED) {
                if (firstFetchDone) {
                    // Reconnect after a drop; price text is still in memory.
                    state = State::TICKER;
                } else if (lastFetchStart == 0 || now - lastFetchStart >= FETCH_INTERVAL_MS) {
                    bool ok = doFetch(now);
                    now = millis();
                    if (ok) {
                        firstFetchDone = true;
                        Serial.print(F("[btc-ticker] data ready, IP: "));
                        Serial.println(WiFi.localIP());
                        state = State::TICKER;
                    }
                }
            } else if (now - connectStarted >= PROVISIONING_TIMEOUT_MS) {
                enterProvisioning();
            }

            maybeClearSpinner(now);
            display::spinnerStep(now);
            display::drawSpinnerOverlay();
            display::update();
            break;

        case State::PROVISIONING:
            display::knightRiderStep(now);
            display::update();
            {
                String ssid, pass;
                if (wifi_provision::readCredsNonBlocking(ssid, pass)) {
                    Serial.print(F("[btc-ticker] saving creds for SSID: "));
                    Serial.println(ssid);
                    WiFi.begin(ssid.c_str(), pass.c_str());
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
                now = millis();   // refresh after blocking HTTPS call
            }
            maybeClearSpinner(now);
            display::scrollStep(now);
            display::spinnerStep(now);
            display::drawSpinnerOverlay();
            display::update();
            break;
    }
}
