// =============================================================================
//  Ticker.cpp — Price fetching and grid-level management implementation
// =============================================================================
#include "Ticker.h"
#include <Arduino.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// ---------------------------------------------------------------------------
bool Ticker::fetchPrice() {
  WiFiClientSecure client;
  client.setInsecure();       // bypass cert chain — avoids handshake timeout
  client.setTimeout(10);

  HTTPClient http;
  http.begin(client, PRICE_URL);
  int code = http.GET();

  if (code != 200) {
    Serial.printf("[Ticker] HTTP error %d\n", code);
    http.end(); client.stop();
    return false;
  }

  String body = http.getString();
  http.end();
  client.stop();

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, body);
  doc.shrinkToFit();          // release over-allocated pool back to heap
  if (err) {
    Serial.printf("[Ticker] JSON parse error: %s\n", err.c_str());
    return false;
  }

  currentPrice = doc["price"].as<String>().toFloat();
  return (currentPrice > 0.0f);
}

// ---------------------------------------------------------------------------
void Ticker::initHome() {
  homePrice    = currentPrice;
  homePriceSet = true;
  for (int i = 0; i < GRID_LEVELS; i++) {
    buyLevels [i] = homePrice * (1.0f - GRID_STEP_PCT * (i + 1));
    sellLevels[i] = homePrice * (1.0f + GRID_STEP_PCT * (i + 1));
  }
  Serial.printf("[Ticker] Home=%.2f | Buy[0]=%.2f Sell[0]=%.2f\n",
                homePrice, buyLevels[0], sellLevels[0]);
}

// ---------------------------------------------------------------------------
void Ticker::checkSafeMode() {
  if (!homePriceSet) return;
  float dev = fabsf(currentPrice - homePrice) / homePrice;
  safeMode   = (dev >= SAFE_MODE_PCT);
}

// ---------------------------------------------------------------------------
int Ticker::hitBuyLevel() {
  for (int i = 0; i < GRID_LEVELS; i++) {
    if (currentPrice <= buyLevels[i]) {
      // Anti-wash: ignore if within 0.1% of last executed price
      if (lastExecPrice > 0.0f &&
          fabsf(currentPrice - lastExecPrice) / currentPrice < 0.001f)
        return -1;
      return i;
    }
  }
  return -1;
}

// ---------------------------------------------------------------------------
bool Ticker::hitSellTarget() {
  return pendingSellAbove && (currentPrice >= pendingSellPrice);
}

// ---------------------------------------------------------------------------
void Ticker::resetHome() {
  homePriceSet    = false;
  safeMode        = false;
  pendingSellAbove = false;
  pendingSellPrice = 0.0f;
  lastExecPrice    = 0.0f;
}