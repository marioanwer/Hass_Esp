#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <time.h>
#include <LiquidCrystal_I2C.h>
#include "Config.h"
#include "Display.h"
#include "Buttons.h"
#include "RelayControl.h"
#include "ACS712.h"
#include "WiFiManager.h"

// ===================== LCD =====================
#define LCD_ADDR_1          0x27
#define LCD_ADDR_2          0x3F
#define LCD_COLS            20
#define LCD_ROWS            4
#define LCD_RETRY_MS        3000

// ===================== Navigation / timing =====================
// Default screen (clock + total)
// Page 1 -> Page 1.1 / 1.2 / 1.3 (Page N = device N = relay N)
//
// NEXT click      : next page (inside sub-pages: next sub-page)
// PREV click      : previous page (inside sub-pages: previous sub-page)
// NEXT hold 2 s   : enter the sub-pages of the current page
// PREV hold 2 s   : back from the sub-pages to the main page
// NEXT + PREV     : toggle the current device
// 10 s idle       : back to the default screen
#define NUM_PAGES           RELAY_COUNT
#define NUM_SUBPAGES        3
#define IDLE_TIMEOUT_MS     10000
#define DEBOUNCE_MS         40
#define HOLD_HINT_MS        500
#define SUB_HOLD_MS         2000
#define CHORD_MS            400
#define RENDER_INTERVAL_MS  100
#define CLICK_MAX_MS        500

// Any epoch after 2025-01-01 means the clock was really synced
#define MIN_VALID_EPOCH     1735689600

// ===== Clock icon (5x8 pixels) =====
static const uint8_t ICON_CLOCK = 0;
static uint8_t clockIcon[8] = {
  0b01110,
  0b10101,
  0b10101,
  0b10111,
  0b10001,
  0b10001,
  0b01110,
  0b00000
};

// ===== Frame Buffer (anti-flicker) =====
static uint8_t frame[LCD_ROWS][LCD_COLS];
static uint8_t shown[LCD_ROWS][LCD_COLS];

// ===== Navigation state =====
static int page = 0;
static int subPage = 0;
static bool inSub = false;
static bool showingDefault = true;
static unsigned long lastInteraction = 0;
static unsigned long lastRender = 0;

// ===== Button state (copied from pasted code for chord detection) =====
struct Button {
  uint8_t pin;
  int lastReading;
  int stableState;
  unsigned long changedAt;
  unsigned long downAt;
  bool fell;
  bool rose;
  bool consumed;

  void begin(uint8_t p) {
    pin = p;
    pinMode(pin, INPUT_PULLUP);
    lastReading = stableState = digitalRead(pin);
    changedAt = millis();
    downAt = 0;
    fell = rose = false;
    consumed = false;
  }

  bool down() const { return stableState == LOW; }

  void update(unsigned long now) {
    fell = false;
    rose = false;

    int reading = digitalRead(pin);
    if (reading != lastReading) {
      lastReading = reading;
      changedAt = now;
    }

    if ((now - changedAt) >= DEBOUNCE_MS && reading != stableState) {
      stableState = reading;
      if (stableState == LOW) {
        fell = true;
        downAt = now;
        consumed = false;
      } else {
        rose = true;
      }
    }
  }
};

static Button btnNext;
static Button btnPrev;

// Both-buttons (chord) state
static bool chordActive = false;
static bool chordDone = false;
static unsigned long chordStart = 0;

static LiquidCrystal_I2C* lcd = nullptr;
static bool lcdOk = false;
static unsigned long lastDetect = 0;

// ===================== Data helpers =====================
static float deviceAmps(int i)  { return acsGetCurrent((uint8_t)i); }
static float deviceWatts(int i) { return deviceAmps(i) * MAINS_VOLTAGE_V; }

static float totalWatts() {
  float w = 0;
  for (int i = 0; i < NUM_PAGES; i++) w += deviceWatts(i);
  return w;
}

static bool isTimeSynced() {
  return time(nullptr) >= MIN_VALID_EPOCH;
}

// Seconds left until the current hold action fires (0 = nothing to show)
//   main level : NEXT hold -> enter sub-pages
//   sub level  : PREV hold -> back to the main page
static int holdSecondsLeft(unsigned long now) {
  if (showingDefault || chordActive) return 0;

  Button &b = inSub ? btnPrev : btnNext;
  if (!b.down() || b.consumed) return 0;

  unsigned long held = now - b.downAt;
  if (held < HOLD_HINT_MS || held >= SUB_HOLD_MS) return 0;

  return (int)((SUB_HOLD_MS - held + 999) / 1000);
}

// ===================== Frame Buffer =====================
static void clearFrame() {
  memset(frame, ' ', sizeof(frame));
}

static void putText(uint8_t row, uint8_t col, const char* text) {
  while (*text && col < LCD_COLS) {
    frame[row][col++] = (uint8_t)*text++;
  }
}

// Write only the cells that changed since the last flush
static void flushFrame() {
  for (uint8_t r = 0; r < LCD_ROWS; r++) {
    int nextCol = -1;
    for (uint8_t c = 0; c < LCD_COLS; c++) {
      if (frame[r][c] != shown[r][c]) {
        if (nextCol != c) {
          lcd->setCursor(c, r);
        }
        lcd->write(frame[r][c]);
        shown[r][c] = frame[r][c];
        nextCol = c + 1;
      }
    }
  }
}

// ===================== Screens =====================
static void buildDefaultFrame() {
  clearFrame();
  char buf[24];

  frame[0][0] = ICON_CLOCK;

  if (isTimeSynced()) {
    time_t t = time(nullptr);
    struct tm ti;
    localtime_r(&t, &ti);

    int h12 = ti.tm_hour % 12;
    if (h12 == 0) h12 = 12;

    snprintf(buf, sizeof(buf), "%d:%02d:%02d %s",
             h12, ti.tm_min, ti.tm_sec, (ti.tm_hour < 12) ? "AM" : "PM");
    putText(0, 2, buf);
  } else {
    putText(0, 2, "--:--:-- --");
    putText(0, 14, (wifiIsStaConnected()) ? "Sync.." : "NoWiFi");
  }

  putText(1, 0, "--------------------");
  putText(2, 0, "Total Load (est.)");

  if (acsIsReady()) {
    snprintf(buf, sizeof(buf), "%.0f W", totalWatts());
  } else {
    snprintf(buf, sizeof(buf), "-- W");
  }
  putText(3, 0, buf);
}

// Main page (Page 1, Page 2, ...)
static void buildPageFrame(int p, int secsLeft) {
  clearFrame();
  char buf[24];

  snprintf(buf, sizeof(buf), "Page %d", p + 1);
  putText(0, 0, buf);

  if (secsLeft > 0) {
    snprintf(buf, sizeof(buf), "Hold %ds", secsLeft);
    putText(0, 9, buf);
  }

  putText(0, 17, relayIsOn(p) ? " ON" : "OFF");
  putText(1, 0, "--------------------");

  snprintf(buf, sizeof(buf), "Device %d", p + 1);
  putText(2, 0, buf);

  if (acsIsReady()) {
    snprintf(buf, sizeof(buf), "Load: %.0f W", deviceWatts(p));
  } else {
    snprintf(buf, sizeof(buf), "Load: -- W");
  }
  putText(3, 0, buf);
}

// Sub-pages: x.1 = Current, x.2 = Power, x.3 = Energy
static void buildSubFrame(int p, int s, int secsLeft) {
  clearFrame();
  char buf[24];

  snprintf(buf, sizeof(buf), "Page %d.%d", p + 1, s + 1);
  putText(0, 0, buf);

  if (secsLeft > 0) {
    snprintf(buf, sizeof(buf), "Hold %ds", secsLeft);
    putText(0, 9, buf);
  }

  putText(0, 17, relayIsOn(p) ? " ON" : "OFF");
  putText(1, 0, "--------------------");

  if (s == 0) {
    putText(2, 0, "Current");
    if (acsIsReady()) snprintf(buf, sizeof(buf), "%.2f A", deviceAmps(p));
    else              snprintf(buf, sizeof(buf), "-- A");
  } else if (s == 1) {
    putText(2, 0, "Power (est.)");
    if (acsIsReady()) snprintf(buf, sizeof(buf), "%.0f W", deviceWatts(p));
    else              snprintf(buf, sizeof(buf), "-- W");
  } else {
    putText(2, 0, "Energy");
    snprintf(buf, sizeof(buf), "-- kWh (soon)");
  }
  putText(3, 0, buf);
}

static void render(unsigned long now) {
  if (showingDefault) buildDefaultFrame();
  else if (inSub) buildSubFrame(page, subPage, holdSecondsLeft(now));
  else buildPageFrame(page, holdSecondsLeft(now));
  flushFrame();
}

// ===================== Navigation =====================
static void goNext() {
  if (showingDefault) {
    page = 0; inSub = false; showingDefault = false;
  } else if (inSub) {
    subPage = (subPage + 1) % NUM_SUBPAGES;
  } else {
    page = (page + 1) % NUM_PAGES;
  }
}

static void goPrev() {
  if (showingDefault) {
    page = NUM_PAGES - 1; inSub = false; showingDefault = false;
  } else if (inSub) {
    subPage = (subPage - 1 + NUM_SUBPAGES) % NUM_SUBPAGES;
  } else {
    page = (page - 1 + NUM_PAGES) % NUM_PAGES;
  }
}

static void toggleCurrentDevice() {
  if (!showingDefault) {
    relayToggle((uint8_t)page);
    Serial.printf("Device %d toggled via buttons\n", page + 1);
  }
}

// ===================== I2C LCD Detection =====================
static bool i2cPresent(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

static void scanI2C() {
  Serial.println("Scanning I2C bus...");
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.print("  Found device at 0x");
      Serial.println(addr, HEX);
    }
  }
}

static bool lcdStart() {
  // Small delay for LCD power-up
  delay(100);

  uint8_t addr = 0;
  if (i2cPresent(LCD_ADDR_1))      addr = LCD_ADDR_1;
  else if (i2cPresent(LCD_ADDR_2)) addr = LCD_ADDR_2;
  else {
    scanI2C();  // Debug: show all I2C devices found
    return false;
  }

  if (lcd) { delete lcd; lcd = nullptr; }
  lcd = new LiquidCrystal_I2C(addr, LCD_COLS, LCD_ROWS);
  lcd->init();
  lcd->backlight();

  lcd->createChar(ICON_CLOCK, clockIcon);
  lcd->home();
  lcd->clear();

  memset(shown, 0xFF, sizeof(shown));
  lastRender = 0;

  Serial.print("LCD found at 0x");
  Serial.println(addr, HEX);
  return true;
}

// ===================== Public API =====================
void displayInit() {
  // Egypt time zone
  setenv("TZ", TZ_EGYPT, 1);
  tzset();

  Wire.begin(PIN_LCD_SDA, PIN_LCD_SCL);

  // Init buttons
  btnNext.begin(PIN_BTN_NEXT);
  btnPrev.begin(PIN_BTN_PREV);

  lcdOk = lcdStart();
  if (!lcdOk) {
    Serial.println("LCD not found (will keep retrying)");
  } else {
    // Show startup message immediately
    clearFrame();
    putText(0, 0, "HASS Smart Home");
    putText(1, 0, "Initializing...");
    putText(2, 0, "Device: ");
    putText(2, 9, wifiGetDeviceId().c_str());
    flushFrame();
    delay(1000);
  }
  lastDetect = millis();

  showingDefault = true;
  inSub = false;
  lastInteraction = millis();
  chordActive = false;
  chordDone = false;
}

void displayUpdate() {
  unsigned long now = millis();

  // LCD not found? Retry every few seconds without blocking
  if (!lcdOk) {
    if (now - lastDetect >= LCD_RETRY_MS) {
      lastDetect = now;
      lcdOk = lcdStart();
    }
    return;
  }

  // Always update both buttons so their debounce state stays fresh
  btnNext.update(now);
  btnPrev.update(now);

  bool needRender = false;

  // Any press / release / hold resets the 10 s inactivity timer
  if (btnNext.down() || btnPrev.down() || btnNext.rose || btnPrev.rose) {
    lastInteraction = now;
  }

  // ---------- 1) BOTH buttons together -> toggle the current device ----------
  if (btnNext.down() && btnPrev.down()) {
    btnNext.consumed = true;
    btnPrev.consumed = true;

    if (!chordActive) {
      chordActive = true;
      chordDone = false;
      chordStart = now;
    }

    if (!chordDone && !showingDefault && (now - chordStart >= CHORD_MS)) {
      toggleCurrentDevice();
      chordDone = true;
      needRender = true;
    }
  }
  if (!btnNext.down() && !btnPrev.down()) {
    chordActive = false;
  }

  // ---------- 2) Long press (2 s) ----------
  if (!chordActive && !showingDefault) {
    if (!inSub) {
      // NEXT hold -> enter the sub-pages of the current page
      if (btnNext.down() && !btnNext.consumed && (now - btnNext.downAt >= SUB_HOLD_MS)) {
        inSub = true;
        subPage = 0;
        btnNext.consumed = true;
        needRender = true;
        Serial.printf("Enter sub-pages of Page %d\n", page + 1);
      }
    } else {
      // PREV hold -> back to the main page
      if (btnPrev.down() && !btnPrev.consumed && (now - btnPrev.downAt >= SUB_HOLD_MS)) {
        inSub = false;
        btnPrev.consumed = true;
        needRender = true;
        Serial.printf("Back to Page %d\n", page + 1);
      }
    }
  }

  // ---------- 3) Single click (on release) ----------
  if (btnNext.rose && !btnNext.consumed && (now - btnNext.downAt <= CLICK_MAX_MS)) {
    goNext();
    needRender = true;
  }
  if (btnPrev.rose && !btnPrev.consumed && (now - btnPrev.downAt <= CLICK_MAX_MS)) {
    goPrev();
    needRender = true;
  }

  // ---------- Auto-return to the Default Screen after 10 s of inactivity ----------
  if (!showingDefault && (now - lastInteraction >= IDLE_TIMEOUT_MS)) {
    showingDefault = true;
    inSub = false;
    needRender = true;
  }

  // ---------- Refresh (only changed characters are written, so no flicker) ----------
  if (needRender || (now - lastRender >= RENDER_INTERVAL_MS)) {
    render(now);
    lastRender = now;
  }
}

int displayGetSelectedDevice() {
  return showingDefault ? -1 : page;
}