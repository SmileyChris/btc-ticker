#pragma once

namespace api {

// Fetches BTC/USD price and 24h change percent from CoinGecko.
// Returns true on success, writing into the output parameters.
// Returns false on any error (HTTP, JSON, TLS); outputs are unchanged on failure.
// Blocking call: typically 200-800ms.
bool fetchPrice(float& usdOut, float& change24hOut);

}  // namespace api
