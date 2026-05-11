// // =============================================================================
// //  BinanceTrader.cpp — HMAC-SHA256 signing and Binance REST implementation
// // =============================================================================
// #include "BinanceTrader.h"
// #include <WiFiClientSecure.h>
// #include <HTTPClient.h>
// #include <mbedtls/md.h>
// #include <time.h>

// // ---------------------------------------------------------------------------
// //  Public
// // ---------------------------------------------------------------------------
// int BinanceTrader::placeMarketBuy(const String& symbol,
//                                    const String& quoteQty,
//                                    String& responseBody) {
//   return sendOrder(symbol, "BUY", "MARKET", "", quoteQty, responseBody);
// }

// int BinanceTrader::placeMarketSell(const String& symbol,
//                                     const String& qty,
//                                     String& responseBody) {
//   return sendOrder(symbol, "SELL", "MARKET", qty, "", responseBody);
// }

// // ---------------------------------------------------------------------------
// //  Private — core dispatcher
// // ---------------------------------------------------------------------------
// int BinanceTrader::sendOrder(const String& symbol, const String& side,
//                               const String& type,   const String& qty,
//                               const String& quoteQty, String& responseBody) {
//   unsigned long long ts = timestamp();
//   if (ts == 0) { responseBody = "NTP_FAIL"; return -1; }

//   // Build canonical parameter string (must be signed in full)
//   String params = "symbol="     + symbol
//                 + "&side="      + side
//                 + "&type="      + type
//                 + "&recvWindow=" + RECV_WINDOW
//                 + "&timestamp=" + String((uint64_t)ts);

//   if (side == "BUY"  && type == "MARKET") params += "&quoteOrderQty=" + quoteQty;
//   if (side == "SELL" && type == "MARKET") params += "&quantity="       + qty;

//   params += "&signature=" + sign(params);

//   WiFiClientSecure client;
//   client.setInsecure();   // skip cert validation — avoids WDT-killing handshake
//   client.setTimeout(10);

//   HTTPClient http;
//   http.begin(client, ORDER_URL);
//   http.addHeader("Content-Type", "application/x-www-form-urlencoded");
//   http.addHeader("X-MBX-APIKEY", API_KEY);

//   int code     = http.POST(params);
//   responseBody = http.getString();
//   http.end();
//   client.stop();

//   return code;
// }

// // ---------------------------------------------------------------------------
// //  Private — HMAC-SHA256 via mbedtls
// // ---------------------------------------------------------------------------
// String BinanceTrader::sign(const String& payload) {
//   uint8_t digest[32];
//   mbedtls_md_context_t ctx;
//   mbedtls_md_init(&ctx);
//   mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1);
//   mbedtls_md_hmac_starts(&ctx,
//     (const uint8_t*)API_SECRET, strlen(API_SECRET));
//   mbedtls_md_hmac_update(&ctx,
//     (const uint8_t*)payload.c_str(), payload.length());
//   mbedtls_md_hmac_finish(&ctx, digest);
//   mbedtls_md_free(&ctx);

//   String hex;
//   hex.reserve(64);
//   for (int i = 0; i < 32; i++) {
//     if (digest[i] < 0x10) hex += '0';
//     hex += String(digest[i], HEX);
//   }
//   return hex;
// }

// // ---------------------------------------------------------------------------
// //  Private — NTP-backed millisecond timestamp
// // ---------------------------------------------------------------------------
// unsigned long long BinanceTrader::timestamp() {
//   time_t now = time(nullptr);
//   if (now < 1000000000UL) return 0;   // NTP not yet synced
//   return (unsigned long long)now * 1000ULL;
// }
// =============================================================================
//  BinanceTrader.cpp — HMAC-SHA256 signing and Binance REST implementation
// =============================================================================
#include "BinanceTrader.h"
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <mbedtls/md.h>
#include <time.h>

#define ACCOUNT_URL "https://api.binance.com/api/v3/account"

// ---------------------------------------------------------------------------
//  Public — order placement
// ---------------------------------------------------------------------------
int BinanceTrader::placeMarketBuy(const String& symbol,
                                   const String& quoteQty,
                                   String& responseBody) {
  return sendOrder(symbol, "BUY", "MARKET", "", quoteQty, responseBody);
}

int BinanceTrader::placeMarketSell(const String& symbol,
                                    const String& qty,
                                    String& responseBody) {
  return sendOrder(symbol, "SELL", "MARKET", qty, "", responseBody);
}

// ---------------------------------------------------------------------------
//  Public — account balance
// ---------------------------------------------------------------------------
AccountBalance BinanceTrader::getAccountBalance() {
  AccountBalance result;

  unsigned long long ts = timestamp();
  if (ts == 0) {
    Serial.println("[Balance] NTP not synced — skipping balance fetch.");
    return result;
  }

  // Build signed query string
  String params = "recvWindow=" + String(RECV_WINDOW)
                + "&timestamp=" + String((uint64_t)ts);
  params += "&signature=" + sign(params);

  WiFiClientSecure client;
  client.setInsecure();
  client.setTimeout(10);

  HTTPClient http;
  http.begin(client, String(ACCOUNT_URL) + "?" + params);
  http.addHeader("X-MBX-APIKEY", API_KEY);

  int code = http.GET();
  String body = http.getString();
  http.end();
  client.stop();

  if (code != 200) {
    Serial.printf("[Balance] API error HTTP %d: %s\n", code, body.c_str());
    return result;
  }

  // Parse — balances array can be large; use a filter to keep heap usage low
  JsonDocument filter;
  filter["balances"][0]["asset"]  = true;
  filter["balances"][0]["free"]   = true;

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, body,
                               DeserializationOption::Filter(filter));
  doc.shrinkToFit();

  if (err) {
    Serial.printf("[Balance] JSON parse error: %s\n", err.c_str());
    return result;
  }

  JsonArray balances = doc["balances"].as<JsonArray>();
  for (JsonObject asset : balances) {
    String name = asset["asset"].as<String>();
    float  free = asset["free"].as<String>().toFloat();
    if (name == "BTC")  result.btc  = free;
    if (name == "USDT") result.usdt = free;
  }

  result.valid = true;

  // Pretty-print to Serial
  Serial.println("┌─────────────────────────────────┐");
  Serial.println("│       BINANCE SPOT BALANCE       │");
  Serial.printf( "│  BTC  : %-8.5f                 │\n", result.btc);
  Serial.printf( "│  USDT : %-10.2f               │\n", result.usdt);
  Serial.println("└─────────────────────────────────┘");

  return result;
}

// ---------------------------------------------------------------------------
//  Private — core POST dispatcher
// ---------------------------------------------------------------------------
int BinanceTrader::sendOrder(const String& symbol, const String& side,
                              const String& type,   const String& qty,
                              const String& quoteQty, String& responseBody) {
  unsigned long long ts = timestamp();
  if (ts == 0) { responseBody = "NTP_FAIL"; return -1; }

  String params = "symbol="      + symbol
                + "&side="       + side
                + "&type="       + type
                + "&recvWindow=" + RECV_WINDOW
                + "&timestamp="  + String((uint64_t)ts);

  if (side == "BUY"  && type == "MARKET") params += "&quoteOrderQty=" + quoteQty;
  if (side == "SELL" && type == "MARKET") params += "&quantity="       + qty;

  params += "&signature=" + sign(params);

  WiFiClientSecure client;
  client.setInsecure();
  client.setTimeout(10);

  HTTPClient http;
  http.begin(client, ORDER_URL);
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  http.addHeader("X-MBX-APIKEY", API_KEY);

  int code     = http.POST(params);
  responseBody = http.getString();
  http.end();
  client.stop();

  return code;
}

// ---------------------------------------------------------------------------
//  Private — HMAC-SHA256 via mbedtls
// ---------------------------------------------------------------------------
String BinanceTrader::sign(const String& payload) {
  uint8_t digest[32];
  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1);
  mbedtls_md_hmac_starts(&ctx,
    (const uint8_t*)API_SECRET, strlen(API_SECRET));
  mbedtls_md_hmac_update(&ctx,
    (const uint8_t*)payload.c_str(), payload.length());
  mbedtls_md_hmac_finish(&ctx, digest);
  mbedtls_md_free(&ctx);

  String hex;
  hex.reserve(64);
  for (int i = 0; i < 32; i++) {
    if (digest[i] < 0x10) hex += '0';
    hex += String(digest[i], HEX);
  }
  return hex;
}

// ---------------------------------------------------------------------------
//  Private — NTP-backed millisecond timestamp
// ---------------------------------------------------------------------------
unsigned long long BinanceTrader::timestamp() {
  time_t now = time(nullptr);
  if (now < 1000000000UL) return 0;
  return (unsigned long long)now * 1000ULL;
}