#pragma once

namespace api {

// Fetches BTC price in NZD and USD plus 24h change percent (vs NZD) from CoinGecko.
// Returns true on success, writing into the output parameters.
// Returns false on any error (HTTP, JSON, TLS); outputs are unchanged on failure.
// Blocking call: typically 200-800ms (first), 50-150ms thereafter with TLS resumption.
bool fetchPrice(float& nzdOut, float& usdOut, float& change24hOut);

}  // namespace api
