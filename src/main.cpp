// // =============================================================================
// //  main.cpp — State machine orchestrator
// //  Board   : ESP32-S3
// //  Depends : config.h | LedFX | Ticker | BinanceTrader
// // =============================================================================
// #include <Arduino.h>
// #include <WiFi.h>
// #include <time.h>

// #include "config.h"
// #include "LedFX.h"
// #include "Ticker.h"
// #include "BinanceTrader.h"
// #include <ArduinoJson.h>

// // ---------------------------------------------------------------------------
// //  State machine
// // ---------------------------------------------------------------------------
// enum class BotState {
//   INIT,
//   MONITORING,
//   EVALUATING,
//   TRADING,
//   WAITING,
//   SAFE_MODE,
//   ERROR
// };

// // ---------------------------------------------------------------------------
// //  Globals
// // ---------------------------------------------------------------------------
// static Ticker        ticker;
// static BinanceTrader trader;
// static BotState      state      = BotState::INIT;
// static unsigned long lastPoll   = 0;
// static unsigned long waitUntil  = 0;
// static float         btcHolding = 0.0f;   // BTC qty from last filled buy

// // ---------------------------------------------------------------------------
// //  Network helpers
// // ---------------------------------------------------------------------------
// static void syncNTP() {
//   configTime(0, 0, "pool.ntp.org", "time.nist.gov");
//   Serial.print("[NTP] Syncing");
//   unsigned long t = millis();
//   while (time(nullptr) < 1000000000UL && millis() - t < 10000) {
//     ledUpdate(); delay(200); Serial.print('.'); yield();
//   }
//   Serial.println(time(nullptr) > 1000000000UL ? " OK" : " TIMEOUT");
// }

// static bool ensureWiFi() {
//   if (WiFi.status() == WL_CONNECTED) return true;
//   Serial.println("[WiFi] Reconnecting…");
//   WiFi.reconnect();
//   unsigned long t = millis();
//   while (WiFi.status() != WL_CONNECTED && millis() - t < 10000) {
//     ledUpdate(); delay(300); yield();
//   }
//   return WiFi.status() == WL_CONNECTED;
// }

// // ---------------------------------------------------------------------------
// //  setup()
// // ---------------------------------------------------------------------------
// void setup() {
//   Serial.begin(115200);
//   ledInit();
//   ledSetMode(LedMode::BREATHE_YELLOW);

//   Serial.println("\n[BOOT] ESP32-S3 Binance Grid Bot");

//   WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
//   Serial.print("[WiFi] Connecting");
//   while (WiFi.status() != WL_CONNECTED) {
//     ledUpdate(); delay(100); Serial.print('.'); yield();
//   }
//   Serial.println("\n[WiFi] IP: " + WiFi.localIP().toString());

//   syncNTP();

//   state = BotState::MONITORING;
//   ledSetMode(LedMode::HEARTBEAT_WHITE);
//   Serial.println("[BOT] State → MONITORING");
// }

// // ---------------------------------------------------------------------------
// //  loop()
// // ---------------------------------------------------------------------------
// void loop() {
//   ledUpdate();
//   yield();

//   // ── WAITING — post-trade cooldown ────────────────────────────────────────
//   if (state == BotState::WAITING) {
//     if (millis() >= waitUntil) {
//       state = BotState::MONITORING;
//       ledSetMode(LedMode::HEARTBEAT_WHITE);
//       Serial.println("[BOT] Cooldown done → MONITORING");
//     }
//     return;
//   }

//   // ── SAFE MODE — halt all trading ─────────────────────────────────────────
//   if (state == BotState::SAFE_MODE) {
//     ledSetMode(LedMode::PULSE_RED);
//     // Serial 'R' triggers a manual reset + home price re-seed
//     if (Serial.available() && Serial.read() == 'R') {
//       Serial.println("[BOT] Manual reset → re-seeding home price.");
//       ticker.resetHome();
//       state = BotState::MONITORING;
//       ledSetMode(LedMode::HEARTBEAT_WHITE);
//     }
//     return;
//   }

//   // ── ERROR — WiFi lost or API failure ─────────────────────────────────────
//   if (state == BotState::ERROR) {
//     ledSetMode(LedMode::PULSE_RED);
//     if (!ensureWiFi()) { delay(5000); return; }
//     Serial.println("[BOT] WiFi recovered → MONITORING");
//     state = BotState::MONITORING;
//     ledSetMode(LedMode::HEARTBEAT_WHITE);
//     return;
//   }

//   // ── Polling gate (millis-based, non-blocking) ────────────────────────────
//   if (millis() - lastPoll < POLL_INTERVAL_MS) return;
//   lastPoll = millis();

//   // ── MONITORING — fetch price ──────────────────────────────────────────────
//   if (state == BotState::MONITORING) {
//     if (!ensureWiFi()) { state = BotState::ERROR; return; }

//     Serial.print("[TICK] Fetching BTC/USDT… ");
//     if (!ticker.fetchPrice()) {
//       Serial.println("FAILED");
//       state = BotState::ERROR;
//       return;
//     }
//     Serial.printf("%.2f\n", ticker.currentPrice);

//     if (!ticker.homePriceSet) ticker.initHome();

//     ticker.checkSafeMode();
//     if (ticker.safeMode) {
//       Serial.printf("[SAFE] >5%% deviation from home %.2f — halting.\n",
//                     ticker.homePrice);
//       state = BotState::SAFE_MODE;
//       return;
//     }
//     state = BotState::EVALUATING;
//   }

//   // ── EVALUATING — check grid levels ───────────────────────────────────────
//   if (state == BotState::EVALUATING) {
//     // Pending sell target takes priority
//     if (ticker.hitSellTarget()) {
//       Serial.printf("[EVAL] Sell target %.2f hit → TRADING (SELL)\n",
//                     ticker.pendingSellPrice);
//       state = BotState::TRADING;
//       return;
//     }

//     int lvl = ticker.hitBuyLevel();
//     if (lvl >= 0) {
//       Serial.printf("[EVAL] Buy level %d (%.2f) hit → TRADING (BUY)\n",
//                     lvl, ticker.buyLevels[lvl]);
//       state = BotState::TRADING;
//       return;
//     }

//     Serial.println("[EVAL] No grid level triggered.");
//     state = BotState::MONITORING;
//     return;
//   }

//   // ── TRADING — execute order ───────────────────────────────────────────────
//   if (state == BotState::TRADING) {
//     String resp;

//     // --- SELL ---
//     if (ticker.pendingSellAbove && ticker.hitSellTarget()) {
//       String qtyStr = String(btcHolding, 5);
//       Serial.printf("[TRADE] SELL MARKET qty=%s BTC\n", qtyStr.c_str());

//       int code = trader.placeMarketSell("BTCUSDT", qtyStr, resp);
//       Serial.printf("[API] %d | %s\n", code, resp.c_str());

//       if (code == 200) {
//         ledBlink(0, 180, 0, 5);                // Green ×5
//         ticker.lastExecPrice    = ticker.currentPrice;
//         ticker.pendingSellAbove = false;
//         btcHolding              = 0.0f;
//         Serial.println("[TRADE] Sell filled ✓");
//         ledSetMode(LedMode::HEARTBEAT_WHITE);
//       } else {
//         Serial.println("[TRADE] Sell FAILED — retrying next poll.");
//         ledSetMode(LedMode::PULSE_RED);
//       }

//     // --- BUY ---
//     } else {
//       Serial.printf("[TRADE] BUY MARKET quoteQty=%s USDT\n", TRADE_QUOTE_QTY);
//       int code = trader.placeMarketBuy("BTCUSDT", TRADE_QUOTE_QTY, resp);
//       Serial.printf("[API] %d | %s\n", code, resp.c_str());

//       if (code == 200) {
//         ledBlink(0, 0, 180, 5);               // Blue ×5

//         // Parse executedQty for use in the follow-on sell
//         JsonDocument doc;
//         if (deserializeJson(doc, resp) == DeserializationError::Ok) {
//           btcHolding = String(doc["executedQty"] | "0").toFloat();
//           doc.shrinkToFit();
//         }

//         ticker.lastExecPrice    = ticker.currentPrice;
//         ticker.pendingSellAbove = true;
//         ticker.pendingSellPrice = ticker.currentPrice * (1.0f + GRID_STEP_PCT);

//         Serial.printf("[TRADE] Buy filled ✓  BTC=%.5f | SellTarget=%.2f\n",
//                       btcHolding, ticker.pendingSellPrice);
//         ledSetMode(LedMode::HEARTBEAT_WHITE);
//       } else {
//         Serial.println("[TRADE] Buy FAILED — retrying next poll.");
//         ledSetMode(LedMode::PULSE_RED);
//       }
//     }

//     // 10-second cooldown regardless of outcome
//     waitUntil = millis() + 10000UL;
//     state     = BotState::WAITING;
//   }
// }
// // =============================================================================
// //  END OF FILE
// // =============================================================================

// =============================================================================
//  main.cpp — State machine orchestrator
//  Board   : ESP32-S3
//  Depends : config.h | LedFX | Ticker | BinanceTrader
// =============================================================================
#include <Arduino.h>
#include <WiFi.h>
#include <time.h>

#include "config.h"
#include "LedFX.h"
#include "Ticker.h"
#include "BinanceTrader.h"
#include <ArduinoJson.h>

// ---------------------------------------------------------------------------
//  State machine
// ---------------------------------------------------------------------------
enum class BotState {
  INIT,
  MONITORING,
  EVALUATING,
  TRADING,
  WAITING,
  SAFE_MODE,
  ERROR
};

// ---------------------------------------------------------------------------
//  Globals
// ---------------------------------------------------------------------------
static Ticker        ticker;
static BinanceTrader trader;
static BotState      state      = BotState::INIT;
static unsigned long lastPoll   = 0;
static unsigned long waitUntil  = 0;
static float         btcHolding = 0.0f;   // BTC qty from last filled buy

// ---------------------------------------------------------------------------
//  Network helpers
// ---------------------------------------------------------------------------
static void syncNTP() {
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  Serial.print("[NTP] Syncing");
  unsigned long t = millis();
  while (time(nullptr) < 1000000000UL && millis() - t < 10000) {
    ledUpdate(); delay(200); Serial.print('.'); yield();
  }
  Serial.println(time(nullptr) > 1000000000UL ? " OK" : " TIMEOUT");
}

static bool ensureWiFi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  Serial.println("[WiFi] Reconnecting…");
  WiFi.reconnect();
  unsigned long t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < 10000) {
    ledUpdate(); delay(300); yield();
  }
  return WiFi.status() == WL_CONNECTED;
}

// ---------------------------------------------------------------------------
//  setup()
// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  ledInit();
  ledSetMode(LedMode::BREATHE_YELLOW);

  Serial.println("\n[BOOT] ESP32-S3 Binance Grid Bot");

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("[WiFi] Connecting");
  while (WiFi.status() != WL_CONNECTED) {
    ledUpdate(); delay(100); Serial.print('.'); yield();
  }
  Serial.println("\n[WiFi] IP: " + WiFi.localIP().toString());

  syncNTP();

  // Print opening balance before the bot starts trading
  Serial.println("[BOOT] Fetching initial account balance…");
  trader.getAccountBalance();

  state = BotState::MONITORING;
  ledSetMode(LedMode::HEARTBEAT_WHITE);
  Serial.println("[BOT] State → MONITORING");
}

// ---------------------------------------------------------------------------
//  loop()
// ---------------------------------------------------------------------------
void loop() {
  ledUpdate();
  yield();

  // ── WAITING — post-trade cooldown ────────────────────────────────────────
  if (state == BotState::WAITING) {
    if (millis() >= waitUntil) {
      state = BotState::MONITORING;
      ledSetMode(LedMode::HEARTBEAT_WHITE);
      Serial.println("[BOT] Cooldown done → MONITORING");
    }
    return;
  }

  // ── SAFE MODE — halt all trading ─────────────────────────────────────────
  if (state == BotState::SAFE_MODE) {
    ledSetMode(LedMode::PULSE_RED);
    // Serial 'R' triggers a manual reset + home price re-seed
    if (Serial.available() && Serial.read() == 'R') {
      Serial.println("[BOT] Manual reset → re-seeding home price.");
      ticker.resetHome();
      state = BotState::MONITORING;
      ledSetMode(LedMode::HEARTBEAT_WHITE);
    }
    return;
  }

  // ── ERROR — WiFi lost or API failure ─────────────────────────────────────
  if (state == BotState::ERROR) {
    ledSetMode(LedMode::PULSE_RED);
    if (!ensureWiFi()) { delay(5000); return; }
    Serial.println("[BOT] WiFi recovered → MONITORING");
    state = BotState::MONITORING;
    ledSetMode(LedMode::HEARTBEAT_WHITE);
    return;
  }

  // ── Polling gate (millis-based, non-blocking) ────────────────────────────
  if (millis() - lastPoll < POLL_INTERVAL_MS) return;
  lastPoll = millis();

  // ── MONITORING — fetch price ──────────────────────────────────────────────
  if (state == BotState::MONITORING) {
    if (!ensureWiFi()) { state = BotState::ERROR; return; }

    Serial.print("[TICK] Fetching BTC/USDT… ");
    if (!ticker.fetchPrice()) {
      Serial.println("FAILED");
      state = BotState::ERROR;
      return;
    }
    Serial.printf("%.2f\n", ticker.currentPrice);

    if (!ticker.homePriceSet) ticker.initHome();

    ticker.checkSafeMode();
    if (ticker.safeMode) {
      Serial.printf("[SAFE] >5%% deviation from home %.2f — halting.\n",
                    ticker.homePrice);
      state = BotState::SAFE_MODE;
      return;
    }
    state = BotState::EVALUATING;
  }

  // ── EVALUATING — check grid levels ───────────────────────────────────────
  if (state == BotState::EVALUATING) {
    // Pending sell target takes priority
    if (ticker.hitSellTarget()) {
      Serial.printf("[EVAL] Sell target %.2f hit → TRADING (SELL)\n",
                    ticker.pendingSellPrice);
      state = BotState::TRADING;
      return;
    }

    int lvl = ticker.hitBuyLevel();
    if (lvl >= 0) {
      Serial.printf("[EVAL] Buy level %d (%.2f) hit → TRADING (BUY)\n",
                    lvl, ticker.buyLevels[lvl]);
      state = BotState::TRADING;
      return;
    }

    Serial.println("[EVAL] No grid level triggered.");
    state = BotState::MONITORING;
    return;
  }

  // ── TRADING — execute order ───────────────────────────────────────────────
  if (state == BotState::TRADING) {
    String resp;

    // --- SELL ---
    if (ticker.pendingSellAbove && ticker.hitSellTarget()) {
      String qtyStr = String(btcHolding, 5);
      Serial.printf("[TRADE] SELL MARKET qty=%s BTC\n", qtyStr.c_str());

      int code = trader.placeMarketSell("BTCUSDT", qtyStr, resp);
      Serial.printf("[API] %d | %s\n", code, resp.c_str());

      if (code == 200) {
        ledBlink(0, 180, 0, 5);               // Green ×5
        ticker.lastExecPrice    = ticker.currentPrice;
        ticker.pendingSellAbove = false;
        btcHolding              = 0.0f;
        Serial.println("[TRADE] Sell filled ✓");
        ledSetMode(LedMode::HEARTBEAT_WHITE);

        // Print updated balance after sell
        Serial.println("[BALANCE] Post-sell balance:");
        trader.getAccountBalance();

      } else {
        Serial.println("[TRADE] Sell FAILED — retrying next poll.");
        ledSetMode(LedMode::PULSE_RED);
      }

    // --- BUY ---
    } else {
      Serial.printf("[TRADE] BUY MARKET quoteQty=%s USDT\n", TRADE_QUOTE_QTY);
      int code = trader.placeMarketBuy("BTCUSDT", TRADE_QUOTE_QTY, resp);
      Serial.printf("[API] %d | %s\n", code, resp.c_str());

      if (code == 200) {
        ledBlink(0, 0, 180, 5);               // Blue ×5

        // Parse executedQty for use in the follow-on sell
        JsonDocument doc;
        if (deserializeJson(doc, resp) == DeserializationError::Ok) {
          btcHolding = String(doc["executedQty"] | "0").toFloat();
          doc.shrinkToFit();
        }

        ticker.lastExecPrice    = ticker.currentPrice;
        ticker.pendingSellAbove = true;
        ticker.pendingSellPrice = ticker.currentPrice * (1.0f + GRID_STEP_PCT);

        Serial.printf("[TRADE] Buy filled ✓  BTC=%.5f | SellTarget=%.2f\n",
                      btcHolding, ticker.pendingSellPrice);
        ledSetMode(LedMode::HEARTBEAT_WHITE);

        // Print updated balance after buy
        Serial.println("[BALANCE] Post-buy balance:");
        trader.getAccountBalance();

      } else {
        Serial.println("[TRADE] Buy FAILED — retrying next poll.");
        ledSetMode(LedMode::PULSE_RED);
      }
    }

    // 10-second cooldown regardless of outcome
    waitUntil = millis() + 10000UL;
    state     = BotState::WAITING;
  }
}
// =============================================================================
//  END OF FILE
// =============================================================================