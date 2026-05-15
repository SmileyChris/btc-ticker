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
    client->setInsecure();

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
