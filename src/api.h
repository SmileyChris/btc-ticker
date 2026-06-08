#pragma once
#include <stdint.h>

namespace api {

// Fetches BTC price in NZD and USD plus 24h change percent (vs NZD) from CoinGecko.
// Returns true on success, writing into the output parameters.
// Returns false on any error (HTTP, JSON, TLS); outputs are unchanged on failure.
// Blocking call: typically 200-800ms (first), 50-150ms thereafter with TLS resumption.
bool fetchPrice(float& nzdOut, float& usdOut, float& change24hOut);

// Backfill 7-day sparkline buffer from CoinGecko's market_chart endpoint.
// Fetches hourly historical NZD prices for the past 7 days, samples
// maxCount evenly-spaced points, oldest-first. Writes into outPrices.
// Returns the number of samples written (0 on failure).
// Blocking call: typically 300-600ms. Call once at startup only.
uint8_t fetchSparklineHistory(float* outPrices, uint8_t maxCount);

}  // namespace api
