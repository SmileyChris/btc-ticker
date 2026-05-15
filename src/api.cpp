#include "api.h"
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <ArduinoJson.h>

namespace {

constexpr char URL[] =
    "https://api.coingecko.com/api/v3/simple/price"
    "?ids=bitcoin&vs_currencies=nzd&include_24hr_change=true";
constexpr uint16_t HTTP_TIMEOUT_MS = 8000;

// Persisted across calls. BearSSL fills this in after the first successful
// handshake; subsequent connects skip key exchange and resume the session,
// cutting fetch time from ~500ms to ~50-150ms.
BearSSL::Session tlsSession;

}  // namespace

namespace api {

bool fetchPrice(float& nzdOut, float& change24hOut) {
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
    JsonVariant change = doc["bitcoin"]["nzd_24h_change"];
    if (!nzd.is<float>() && !nzd.is<double>() && !nzd.is<int>()) {
        Serial.println(F("[api] missing 'bitcoin.nzd'"));
        return false;
    }
    if (!change.is<float>() && !change.is<double>() && !change.is<int>()) {
        Serial.println(F("[api] missing 'bitcoin.nzd_24h_change'"));
        return false;
    }

    nzdOut       = nzd.as<float>();
    change24hOut = change.as<float>();
    return true;
}

}  // namespace api
