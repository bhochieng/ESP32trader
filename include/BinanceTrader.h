// // =============================================================================
// //  BinanceTrader.h — HMAC-SHA256 signing and Binance REST order execution
// // =============================================================================
// #pragma once

// #include <Arduino.h>
// #include "config.h"

// class BinanceTrader {
// public:
//   // Places a MARKET BUY using quoteOrderQty (USDT amount)
//   // Returns HTTP status code; fills responseBody with raw JSON
//   int placeMarketBuy (const String& symbol, const String& quoteQty,
//                       String& responseBody);

//   // Places a MARKET SELL using base asset quantity (BTC amount)
//   int placeMarketSell(const String& symbol, const String& qty,
//                       String& responseBody);

// private:
//   // Core signed POST dispatcher
//   int sendOrder(const String& symbol, const String& side,
//                 const String& type,   const String& qty,
//                 const String& quoteQty, String& responseBody);

//   // HMAC-SHA256 via mbedtls (built-in ESP-IDF)
//   String sign(const String& payload);

//   // Returns current Unix epoch in milliseconds (requires NTP sync)
//   unsigned long long timestamp();
// };

// =============================================================================
//  BinanceTrader.h — HMAC-SHA256 signing and Binance REST order execution
// =============================================================================
#pragma once

#include <Arduino.h>
#include "config.h"

// Holds the two balances we care about
struct AccountBalance {
  float btc  = 0.0f;
  float usdt = 0.0f;
  bool  valid = false;   // false if the API call failed
};

class BinanceTrader {
public:
  // Places a MARKET BUY using quoteOrderQty (USDT amount)
  // Returns HTTP status code; fills responseBody with raw JSON
  int placeMarketBuy (const String& symbol, const String& quoteQty,
                      String& responseBody);

  // Places a MARKET SELL using base asset quantity (BTC amount)
  int placeMarketSell(const String& symbol, const String& qty,
                      String& responseBody);

  // Fetches BTC and USDT free balances from GET /api/v3/account
  // Prints a formatted summary to Serial and returns an AccountBalance struct
  AccountBalance getAccountBalance();

private:
  // Core signed POST dispatcher
  int sendOrder(const String& symbol, const String& side,
                const String& type,   const String& qty,
                const String& quoteQty, String& responseBody);

  // HMAC-SHA256 via mbedtls (built-in ESP-IDF)
  String sign(const String& payload);

  // Returns current Unix epoch in milliseconds (requires NTP sync)
  unsigned long long timestamp();
};