// =============================================================================
//  Ticker.h — Price fetching and grid-level management
// =============================================================================
#pragma once

#include "config.h"

class Ticker {
public:
  // ── State ────────────────────────────────────────────────────────────────
  float homePrice         = 0.0f;
  float currentPrice      = 0.0f;
  float lastExecPrice     = 0.0f;    // anti-wash-trade guard
  bool  homePriceSet      = false;
  bool  safeMode          = false;
  bool  pendingSellAbove  = false;   // armed after a buy fills
  float pendingSellPrice  = 0.0f;

  float buyLevels [GRID_LEVELS];     // prices below home
  float sellLevels[GRID_LEVELS];     // prices above home

  // ── Methods ──────────────────────────────────────────────────────────────

  // Fetches current BTC/USDT price from Binance; returns false on failure
  bool  fetchPrice();

  // Seeds homePrice and computes all grid levels
  void  initHome();

  // Sets safeMode flag if deviation from home >= SAFE_MODE_PCT
  void  checkSafeMode();

  // Returns grid level index (0-based) if a buy level is hit, else -1
  int   hitBuyLevel();

  // Returns true if currentPrice reached the pending sell target
  bool  hitSellTarget();

  // Resets home price state (used after manual Safe Mode exit)
  void  resetHome();
};