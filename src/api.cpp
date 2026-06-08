#include "api.h"
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <ArduinoJson.h>

namespace {

constexpr char URL[] =
    "https://api.coingecko.com/api/v3/simple/price"
    "?ids=bitcoin&vs_currencies=nzd,usd&include_24hr_change=true";
constexpr char SPARKLINE_URL[] =
    "https://api.coingecko.com/api/v3/coins/bitcoin/market_chart"
    "?vs_currency=nzd&days=7";
constexpr uint16_t HTTP_TIMEOUT_MS = 8000;

// Persisted across calls. BearSSL fills this in after the first successful
// handshake; subsequent connects skip key exchange and resume the session,
// cutting fetch time from ~500ms to ~50-150ms.
BearSSL::Session tlsSession;

}  // namespace

namespace api {

static bool isNumeric(JsonVariant v) {
    return v.is<float>() || v.is<double>() || v.is<int>();
}

bool fetchPrice(float& nzdOut, float& usdOut, float& change24hOut) {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println(F("[api] wifi not connected"));
        return false;
    }

    std::unique_ptr<BearSSL::WiFiClientSecure> client(new BearSSL::WiFiClientSecure);
    client->setInsecure();
    client->setSession(&tlsSession);   // resume previous TLS session if available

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

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, payload);
    if (err) {
        Serial.print(F("[api] JSON parse error: "));
        Serial.println(err.c_str());
        return false;
    }

    JsonVariant nzd    = doc["bitcoin"]["nzd"];
    JsonVariant usd    = doc["bitcoin"]["usd"];
    JsonVariant change = doc["bitcoin"]["nzd_24h_change"];
    if (!isNumeric(nzd) || !isNumeric(usd) || !isNumeric(change)) {
        Serial.println(F("[api] missing required fields in response"));
        return false;
    }

    nzdOut       = nzd.as<float>();
    usdOut       = usd.as<float>();
    change24hOut = change.as<float>();
    return true;
}

uint8_t fetchSparklineHistory(float* outPrices, uint8_t maxCount) {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println(F("[api] fetchSparklineHistory: wifi not connected"));
        return 0;
    }

    std::unique_ptr<BearSSL::WiFiClientSecure> client(new BearSSL::WiFiClientSecure);
    client->setInsecure();
    client->setSession(&tlsSession);

    HTTPClient http;
    http.setTimeout(HTTP_TIMEOUT_MS);
    if (!http.begin(*client, SPARKLINE_URL)) {
        Serial.println(F("[api] fetchSparklineHistory: http.begin failed"));
        return 0;
    }

    int status = http.GET();
    if (status != 200) {
        Serial.print(F("[api] fetchSparklineHistory: HTTP "));
        Serial.println(status);
        http.end();
        return 0;
    }

    String payload = http.getString();
    http.end();

    // Find "prices" array bounds via bracket-depth tracking, then sample
    // every Nth entry.  Uses Arduino String methods only to avoid C-string
    // quirks and ArduinoJson heap pressure on ESP8266.
    int idx = payload.indexOf(F("\"prices\""));
    if (idx < 0) {
        Serial.println(F("[api] sparkline: prices key not found"));
        return 0;
    }

    idx = payload.indexOf('[', idx);          // opening [ of prices array
    if (idx < 0) return 0;
    const int arrayStart = idx;

    // Find matching closing ]
    int depth = 0, endIdx = -1;
    for (int i = idx; i < payload.length(); i++) {
        if (payload[i] == '[') depth++;
        else if (payload[i] == ']') {
            depth--;
            if (depth == 0) { endIdx = i; break; }
        }
    }
    if (endIdx < 0) return 0;

    // Count entries
    int total = 0;
    idx = arrayStart + 1;  // skip enclosing '['
    while ((idx = payload.indexOf('[', idx)) >= 0 && idx < endIdx) {
        total++;
        idx++;
    }
    if (total <= 0) return 0;

    int stride = total / (int)maxCount;
    if (stride < 1) stride = 1;

    // Extract every Nth entry
    uint8_t outIdx = 0;
    int entry = 0;
    idx = arrayStart + 1;
    while (idx < endIdx && outIdx < maxCount) {
        idx = payload.indexOf('[', idx);
        if (idx < 0 || idx >= endIdx) break;
        if (entry % stride == 0) {
            int comma = payload.indexOf(',', idx);
            if (comma < 0) break;
            int rbracket = payload.indexOf(']', comma);
            if (rbracket < 0) break;
            outPrices[outIdx++] = payload.substring(comma + 1, rbracket).toFloat();
        }
        entry++;
        idx++;
    }

    Serial.print(F("[api] sparkline: "));
    Serial.print(outIdx);
    Serial.print('/');
    Serial.print(total);
    Serial.print(F(" stride="));
    Serial.println(stride);

    // Ensure oldest-first (left = oldest, right = newest).
    if (outIdx >= 2 && outPrices[0] < outPrices[outIdx - 1]) {
        Serial.println(F("[api] sparkline: reversing"));
        for (uint8_t i = 0; i < outIdx / 2; i++) {
            float tmp = outPrices[i];
            outPrices[i] = outPrices[outIdx - 1 - i];
            outPrices[outIdx - 1 - i] = tmp;
        }
    }

    if (outIdx >= 6) {
        Serial.print(F("[api] sparkline head: "));
        Serial.print(outPrices[0]); Serial.print(' ');
        Serial.print(outPrices[1]); Serial.print(' ');
        Serial.println(outPrices[2]);
        Serial.print(F("[api] sparkline tail: "));
        Serial.print(outPrices[outIdx-3]); Serial.print(' ');
        Serial.print(outPrices[outIdx-2]); Serial.print(' ');
        Serial.println(outPrices[outIdx-1]);
    }
    return outIdx;
}

}  // namespace api
