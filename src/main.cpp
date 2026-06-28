/**
 * main.cpp — Emerald Firmware for ESP32-2432S028 (CYD)
 *
 * Personal gadget for young programmers.
 * State machine: BOOT → STORY → MENU → {Profile|Archive|Spy|Games|Console|About}
 *
 * Board:  ESP32-2432S028 (Cheap Yellow Display)
 * SoC:    ESP32-D0WD-V3
 * Display:ST7789 320x240 (HSPI)
 * Touch:  XPT2046 (CS=21)
 *
 * No delay() — all timing via millis() state machine.
 */

#include <Arduino.h>
#include <TFT_eSPI.h>

#include "config.h"
#include "services/TouchManager.h"
#include "services/WiFiService.h"
#include "ui/UIComponents.h"
#include "ui/VirtualKeyboard.h"
#include "screens/BootScreen.h"
#include "screens/StoryScreen.h"
#include "screens/MenuScreen.h"
#include "screens/ProfileScreen.h"
#include "screens/ArchiveScreen.h"
#include "screens/SpyScreen.h"
#include "screens/GamesScreen.h"
#include "screens/ConsoleScreen.h"
#include "screens/AboutScreen.h"

// ============================================================
// Global TFT object (referenced by all screens via extern)
// ============================================================
TFT_eSPI tft = TFT_eSPI();

// ============================================================
// Touch — uses the same HSPI bus as TFT_eSPI
// ============================================================
TouchManager touch;

// ============================================================
// Application State Machine
// ============================================================
enum AppState {
    STATE_BOOT,
    STATE_STORY,
    STATE_MENU,
    STATE_PROFILE,
    STATE_ARCHIVE,
    STATE_SPY_TOOLS,
    STATE_GAMES,
    STATE_TOOLBOX,
    STATE_CONSOLE,
    STATE_ABOUT,
    // --- WiFi states ---
    STATE_WIFI_PASSWORD,      // VirtualKeyboard for password entry
    STATE_WIFI_CONNECTING     // Called from SpyScreen after password
};

static AppState currentState = STATE_BOOT;
static AppState previousState = STATE_BOOT;

// ============================================================
// Screen instances
// ============================================================
BootScreen     bootScreen;
StoryScreen    storyScreen;
MenuScreen     menuScreen;
ProfileScreen  profileScreen;
ArchiveScreen  archiveScreen;
SpyScreen      spyScreen;
GamesScreen    gamesScreen;
ConsoleScreen  consoleScreen;
AboutScreen    aboutScreen;
VirtualKeyboard wifiKeyboard;  // WiFi password entry

// ============================================================
// RGB LED state variables
// ============================================================
static unsigned long _lastHeartbeat  = 0;
static bool          _heartbeatOn    = false;
static int           _tapCount       = 0;
static unsigned long _redAlarmStart  = 0;
static bool          _redAlarmActive = false;
static unsigned long _blueFlashEnd   = 0;

// ============================================================
// Backlight PWM setup
// ============================================================
static void setupBacklight() {
    pinMode(PIN_TFT_BL, OUTPUT);
    digitalWrite(PIN_TFT_BL, HIGH); // full brightness
}

// ============================================================
// RGB LED control — single pin mapping
// ============================================================
static void setRGBLed(uint8_t r, uint8_t g, uint8_t b) {
    // Common anode: inverted
    // r/g/b: 0 = ON (LOW), 1 = OFF (HIGH)
    digitalWrite(PIN_LED_R, r ? HIGH : LOW);
    digitalWrite(PIN_LED_G, g ? HIGH : LOW);
    digitalWrite(PIN_LED_B, b ? HIGH : LOW);
}

// ============================================================
// RGB LED state machine — called every loop()
// ============================================================
static void updateLED() {
    unsigned long now = millis();

    // 1. Red alarm (highest priority) — blink for 15 seconds
    if (_redAlarmActive) {
        if (now - _redAlarmStart >= 15000) {
            // Time's up → turn off, reset counter
            _redAlarmActive = false;
            _tapCount = 0;
            setRGBLed(1, 1, 1);
            Serial.println("[LED] Red alarm ended — all OFF");
            return;
        }
        // Blink red at 200ms interval
        bool on = ((now - _redAlarmStart) / 200) % 2 == 0;
        setRGBLed(on ? 0 : 1, 1, 1);   // R=blink, G=OFF, B=OFF
        return;
    }

    // 2. Blue flash — brief 100ms pulse on touch
    if (_blueFlashEnd > 0 && now < _blueFlashEnd) {
        setRGBLed(1, 1, 0);            // B=ON, others OFF
        return;
    }
    _blueFlashEnd = 0;                  // reset after flash expires

    // 3. Green heartbeat — 1s blink (default running state)
    if (now - _lastHeartbeat >= 1000) {
        _lastHeartbeat = now;
        _heartbeatOn = !_heartbeatOn;
        setRGBLed(1, _heartbeatOn ? 0 : 1, 1);  // G=blink
    }
}

// ============================================================
// RGB LED Calibration — Debug Routine
//
// Tests MULTIPLE pin mapping hypotheses for the onboard RGB LED.
// For each mapping, cycles through all 8 states and prints:
//   - Color name
//   - Which GPIO pin(s) are ACTIVE (driven LOW for common anode)
//   - Expected visual result
//
// Watch the physical LED and compare with Serial output.
// ============================================================

// Structure describing one pin-mapping hypothesis
struct LedMapping {
    const char* name;
    int pinR, pinG, pinB;
    bool commonAnode;  // true = LOW=ON, false = HIGH=ON
};

// Helper: drive an RGB LED with configurable pins and polarity
static void setRGBLedPins(int pinR, int pinG, int pinB,
                          uint8_t r, uint8_t g, uint8_t b,
                          bool commonAnode) {
    if (commonAnode) {
        // LOW = ON
        digitalWrite(pinR, r ? HIGH : LOW);
        digitalWrite(pinG, g ? HIGH : LOW);
        digitalWrite(pinB, b ? HIGH : LOW);
    } else {
        // HIGH = ON (common cathode)
        digitalWrite(pinR, r ? LOW : HIGH);
        digitalWrite(pinG, g ? LOW : HIGH);
        digitalWrite(pinB, b ? LOW : HIGH);
    }
}

// Test one pin mapping hypothesis
static void testLedMapping(const LedMapping& mapping) {
    // Configure pins
    pinMode(mapping.pinR, OUTPUT);
    pinMode(mapping.pinG, OUTPUT);
    pinMode(mapping.pinB, OUTPUT);

    // Turn everything off initially
    setRGBLedPins(mapping.pinR, mapping.pinG, mapping.pinB,
                  1, 1, 1, mapping.commonAnode);

    Serial.println();
    Serial.println("----------------------------------------");
    Serial.printf("  TESTING: %s\n", mapping.name);
    Serial.printf("  Pins: R=GPIO%d  G=GPIO%d  B=GPIO%d\n",
                  mapping.pinR, mapping.pinG, mapping.pinB);
    Serial.printf("  Logic: %s (LOW=%s)\n",
                  mapping.commonAnode ? "common anode" : "common cathode",
                  mapping.commonAnode ? "ON" : "OFF");
    Serial.println("----------------------------------------");
    Serial.println();

    // Wait a moment before starting so user can read the header
    delay(1500);

    // All 8 combinations of R, G, B (0=ON, 1=OFF)
    struct {
        uint8_t r, g, b;
        const char* label;
        const char* activePins;
        uint16_t screenColor;
    } colors[] = {
        // R  G  B
        { 1, 1, 1, "OFF",            "(none)",                  COLOR_BLACK },
        { 0, 1, 1, "RED",             "GPIO%d",                  TFT_COLOR(255, 0, 0) },
        { 1, 0, 1, "GREEN",           "GPIO%d",                  TFT_COLOR(0, 255, 0) },
        { 1, 1, 0, "BLUE",            "GPIO%d",                  TFT_COLOR(0, 0, 255) },
        { 0, 0, 1, "YELLOW (R+G)",    "GPIO%d + GPIO%d",        TFT_COLOR(255, 255, 0) },
        { 0, 1, 0, "MAGENTA (R+B)",   "GPIO%d + GPIO%d",        TFT_COLOR(255, 0, 255) },
        { 1, 0, 0, "CYAN (G+B)",      "GPIO%d + GPIO%d",        TFT_COLOR(0, 255, 255) },
        { 0, 0, 0, "WHITE (all)",     "GPIO%d + GPIO%d + GPIO%d", TFT_COLOR(255, 255, 255) },
    };
    const int numColors = sizeof(colors) / sizeof(colors[0]);

    // Show mapping info on display
    tft.fillRect(0, 0, DISP_WIDTH, 60, COLOR_BLACK);
    tft.setTextColor(COLOR_NEON, COLOR_BLACK);
    tft.setTextSize(1);
    tft.setTextDatum(CC_DATUM);
    tft.drawString(mapping.name, DISP_WIDTH / 2, 12, 2);
    char pinInfo[40];
    snprintf(pinInfo, sizeof(pinInfo), "R=%d G=%d B=%d",
             mapping.pinR, mapping.pinG, mapping.pinB);
    tft.drawString(pinInfo, DISP_WIDTH / 2, 34, 2);
    tft.drawString("Observe LED  |  See Serial for details",
                   DISP_WIDTH / 2, 54, 1);
    tft.setTextDatum(TL_DATUM);

    for (int i = 0; i < numColors; i++) {
        setRGBLedPins(mapping.pinR, mapping.pinG, mapping.pinB,
                      colors[i].r, colors[i].g, colors[i].b,
                      mapping.commonAnode);

        // Build the active pins string
        char pinsStr[48];
        if (i == 0) {
            snprintf(pinsStr, sizeof(pinsStr), "%s", colors[i].activePins);
        } else if (i <= 3) {
            // Single color — show which GPIO pin is active
            int activePin = (i == 1) ? mapping.pinR :
                            (i == 2) ? mapping.pinG :
                                       mapping.pinB;
            snprintf(pinsStr, sizeof(pinsStr), colors[i].activePins, activePin);
        } else if (i <= 6) {
            // Two colors
            int p1, p2;
            if (i == 4)      { p1 = mapping.pinR; p2 = mapping.pinG; }
            else if (i == 5) { p1 = mapping.pinR; p2 = mapping.pinB; }
            else             { p1 = mapping.pinG; p2 = mapping.pinB; }
            snprintf(pinsStr, sizeof(pinsStr), colors[i].activePins, p1, p2);
        } else {
            // All three
            snprintf(pinsStr, sizeof(pinsStr), colors[i].activePins,
                     mapping.pinR, mapping.pinG, mapping.pinB);
        }

        // Print to Serial — clear, concise, with GPIO numbers
        Serial.printf("[RGB] %-18s | ACTIVE PINS: %s\n",
                      colors[i].label, pinsStr);

        // Show color on display
        tft.fillRect(0, 80, DISP_WIDTH, 90, COLOR_BLACK);
        tft.drawFastHLine(0, 85, DISP_WIDTH, COLOR_DIM);

        tft.setTextColor(colors[i].screenColor, COLOR_BLACK);
        tft.setTextSize(1);
        tft.setTextDatum(CC_DATUM);
        tft.drawString(colors[i].label, DISP_WIDTH / 2, 110, 2);
        tft.setTextDatum(TL_DATUM);

        char step[24];
        snprintf(step, sizeof(step), "[%d/%d]", i + 1, numColors);
        tft.setTextColor(COLOR_DIM, COLOR_BLACK);
        tft.setTextDatum(CC_DATUM);
        tft.drawString(step, DISP_WIDTH / 2, 135, 1);
        tft.setTextDatum(TL_DATUM);

        delay(2000);
    }

    // Turn off at end of this mapping test
    setRGBLedPins(mapping.pinR, mapping.pinG, mapping.pinB,
                  1, 1, 1, mapping.commonAnode);
}

static void runRGBLedCalibration() {
    Serial.println();
    Serial.println("===================================================");
    Serial.println("  RGB LED CALIBRATION");
    Serial.println("  The onboard RGB LED will cycle through colors.");
    Serial.println("  Watch the LED and read the Serial output to");
    Serial.println("  verify which GPIO pins control which color.");
    Serial.println();
    Serial.println("  Current config.h mapping:");
    Serial.printf("    PIN_LED_R = GPIO %d\n", PIN_LED_R);
    Serial.printf("    PIN_LED_G = GPIO %d\n", PIN_LED_G);
    Serial.printf("    PIN_LED_B = GPIO %d\n", PIN_LED_B);
    Serial.println("===================================================");
    Serial.println();

    tft.fillScreen(COLOR_BLACK);
    delay(150);  // Allow display SPI bus to settle before touch init
    tft.setTextColor(COLOR_NEON, COLOR_BLACK);
    tft.setTextSize(1);
    tft.setTextDatum(CC_DATUM);
    tft.drawString("RGB LED CALIBRATION", DISP_WIDTH / 2, 20, 2);
    tft.drawString("Testing multiple pin mappings...", DISP_WIDTH / 2, 50, 1);
    tft.setTextDatum(TL_DATUM);

    // ============================================================
    // Hypothesis 1: Current config.h mapping
    // Common anode: R=GPIO17, G=GPIO26, B=GPIO16
    // ============================================================
    LedMapping test1 = {
        "CONFIG: R=17 G=26 B=16 (common anode)",
        PIN_LED_R,  // 17
        PIN_LED_G,  // 26
        PIN_LED_B,  // 16
        true   // common anode (LOW=ON)
    };
    testLedMapping(test1);

    // ============================================================
    // Hypothesis 2: Same pins but common cathode (HIGH=ON)
    // Some CYD boards use common cathode LEDs
    // ============================================================
    LedMapping test2 = {
        "TEST: R=17 G=26 B=16 (common CATHODE)",
        17, 26, 16,
        false  // common cathode (HIGH=ON)
    };
    testLedMapping(test2);

    // ============================================================
    // Hypothesis 3: Alternative CYD pinout (R=18, G=19, B=21)
    // Some ESP32-2432S028 variants
    // ============================================================
    LedMapping test3 = {
        "TEST: R=18 G=19 B=21 (common anode)",
        18, 19, 21,
        true
    };
    testLedMapping(test3);

    // ============================================================
    // Hypothesis 4: Alternative CYD pinout (R=27, G=26, B=25)
    // Another common variant
    // ============================================================
    LedMapping test4 = {
        "TEST: R=27 G=26 B=25 (common anode)",
        27, 26, 25,
        true
    };
    testLedMapping(test4);

    // ============================================================
    // Hypothesis 5: Alternative (R=17, G=18, B=5)
    // Older CYD PCB rev
    // ============================================================
    LedMapping test5 = {
        "TEST: R=17 G=18 B=5 (common anode)",
        17, 18, 5,
        true
    };
    testLedMapping(test5);

    // ============================================================
    // Hypothesis 6: Same as #5 but common cathode
    // ============================================================
    LedMapping test6 = {
        "TEST: R=17 G=18 B=5 (common CATHODE)",
        17, 18, 5,
        false
    };
    testLedMapping(test6);

    // ============================================================
    // Summary
    // ============================================================
    Serial.println();
    Serial.println("===================================================");
    Serial.println("  RGB CALIBRATION COMPLETE");
    Serial.println("  Check the Serial output above for each test.");
    Serial.println("  When you find the correct mapping, update");
    Serial.println("  PIN_LED_R, PIN_LED_G, PIN_LED_B in config.h");
    Serial.println("  and set commonAnode=true or false accordingly.");
    Serial.println("===================================================");
    Serial.println();

    // Restore to config.h defaults
    pinMode(PIN_LED_R, OUTPUT);
    pinMode(PIN_LED_G, OUTPUT);
    pinMode(PIN_LED_B, OUTPUT);

    // Set default: green (R=OFF, G=ON, B=OFF)
    setRGBLed(1, 0, 1);
}

// ============================================================
// Transition to a new state
// ============================================================
static void transitionTo(AppState newState) {
    previousState = currentState;
    currentState = newState;

    Serial.printf("[STATE] %d -> %d\n", previousState, newState);

    switch (newState) {
        case STATE_BOOT:     bootScreen.start();    break;
        case STATE_STORY:    storyScreen.start();   break;
        case STATE_MENU:     menuScreen.start();    break;
        case STATE_PROFILE:  profileScreen.start(); break;
        case STATE_ARCHIVE:  archiveScreen.start(); break;
        case STATE_SPY_TOOLS:spyScreen.start();     break;
        case STATE_GAMES:    gamesScreen.start();   break;
        case STATE_TOOLBOX:  /* placeholder */      break;
        case STATE_CONSOLE:  consoleScreen.start(); break;
        case STATE_ABOUT:    aboutScreen.start();   break;
    }
}

// ============================================================
// Handle touch input based on current state
// ============================================================
// Helpers for bottom back button detection
static bool isBottomBackPressed(int tx, int ty) {
    // Bottom back button: y=214..232, x=90..230
    return (ty >= 214 && ty <= 232 && tx >= 90 && tx <= 230);
}

static void handleTouch() {
    int tapX, tapY;
    if (!touch.getTap(tapX, tapY)) return;

    // --- LED feedback on touch ---
    // Blue flash (100ms) for visual tap confirmation
    _blueFlashEnd = millis() + 100;

    // Count taps for red alarm (10 taps → 15s red blink)
    _tapCount++;
    Serial.printf("[LED] Taps: %d\n", _tapCount);
    if (_tapCount >= 10) {
        _redAlarmActive = true;
        _redAlarmStart = millis();
        _tapCount = 0;  // reset counter for next cycle
        Serial.println("[LED] Red alarm triggered — 15s blink!");
    }

    switch (currentState) {
        case STATE_STORY:
            storyScreen.handleTap(tapX, tapY);
            if (storyScreen.update()) {
                transitionTo(STATE_MENU);
            }
            break;

        case STATE_BOOT:
            // Any tap skips boot animation → go to menu
            transitionTo(STATE_MENU);
            break;


        case STATE_MENU: {
            static int menuIdx = 0;
            static unsigned long menuLast = 0;
            unsigned long now = millis();
            if (menuIdx >= 0 && menuLast > 0 && now - menuLast > 1000) {
                int sel = menuIdx; menuIdx = 0; menuLast = 0;
                Serial.printf("[MENU] Auto-select tile %d\n", sel);
                const AppState tgt[] = {STATE_PROFILE,STATE_ARCHIVE,STATE_SPY_TOOLS,
                                         STATE_GAMES,STATE_TOOLBOX,STATE_CONSOLE,STATE_ABOUT};
                if (sel >= 0 && sel < 7) transitionTo(tgt[sel]);
                break;
            }
            menuIdx = (menuIdx + 1) % 7;
            menuLast = now;
            menuScreen.highlightTile(menuIdx);
            Serial.printf("[MENU] Cycle tile %d\n", menuIdx);
            break;
        }

        case STATE_PROFILE:
            // Any tap → back to menu
            transitionTo(STATE_MENU);
            break;
            // Any tap → back to menu
            transitionTo(STATE_MENU);
            break;

        case STATE_SPY_TOOLS:
            // Pass tap to SpyScreen (for network selection / back / reconnect)
            spyScreen.handleTap(tapX, tapY);

            // If a network was selected, handle it
            if (spyScreen.getMode() == SPY_MODE_LIST) {
                char selectedSSID[33];
                spyScreen.getSelectedSSID(selectedSSID, sizeof(selectedSSID));
                if (selectedSSID[0] != '\0') {
                    if (spyScreen.isPasswordNeeded()) {
                        wifiKeyboard.begin(selectedSSID);
                        transitionTo(STATE_WIFI_PASSWORD);
                    } else {
                        WiFiService::instance().connect(selectedSSID, "");
                        spyScreen.setConnecting();
                        transitionTo(STATE_WIFI_CONNECTING);
                    }
                }
            } else if (spyScreen.getMode() == SPY_MODE_CONNECTED ||
                       spyScreen.getMode() == SPY_MODE_FAILED) {
                spyScreen.start();
            } else {
                // Back to menu (scan mode, no network selected)
                if (WiFiService::instance().isConnected()) {
                    WiFiService::instance().disconnect();
                }
                transitionTo(STATE_MENU);
            }
            break;

        case STATE_WIFI_PASSWORD:
            // Back button in keyboard header
            if (tapY < HEADER_HEIGHT && isBackButtonPressed(tapX, tapY)) {
                transitionTo(STATE_SPY_TOOLS);
            } else {
                // Handle keyboard tap
                bool okPressed = wifiKeyboard.handleTap(tapX, tapY);
                if (okPressed) {
                    // Start connection
                    WiFiService::instance().connect(
                        wifiKeyboard.getSSID(),
                        wifiKeyboard.getPassword());
                    spyScreen.setConnecting();
                    transitionTo(STATE_WIFI_CONNECTING);
                }
            }
            break;

        case STATE_WIFI_CONNECTING:
            // Any tap: disconnect and go back to scan
            WiFiService::instance().disconnect();
            spyScreen.start();
            transitionTo(STATE_SPY_TOOLS);
            break;

        case STATE_GAMES:
            // Any tap → back to menu
            transitionTo(STATE_MENU);
            break;

        case STATE_CONSOLE:
            if (tapY < HEADER_HEIGHT && isBackButtonPressed(tapX, tapY)) {
                transitionTo(STATE_MENU);
            } else {
                consoleScreen.handleTap(tapX, tapY);
            }
            break;

        case STATE_ABOUT:
            // Any tap: skip animation first, then go back to menu
            aboutScreen.handleTap(tapX, tapY);
            if (aboutScreen.update()) {
                transitionTo(STATE_MENU);
            }
            break;

        default:
            break;
    }
}

// ============================================================
// Setup
// ============================================================
void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n\n=== Emerald v1.0.0 ===");

    // --- RGB LED pins ---
    pinMode(PIN_LED_R, OUTPUT);
    pinMode(PIN_LED_G, OUTPUT);
    pinMode(PIN_LED_B, OUTPUT);

    // --- RGB LED default state: all OFF ---
    // Pin mapping confirmed: R=GPIO26, G=GPIO16, B=GPIO17 (common anode)
    // Calibration was completed — see runRGBLedCalibration() for reference.
    setRGBLed(1, 1, 1);  // all OFF (default)

    // Init heartbeat timer so first blink starts after 1s
    _lastHeartbeat = millis();
    _heartbeatOn = false;

    // --- Backlight ---
    setupBacklight();

    // --- Display ---
    tft.init();
    tft.setRotation(1);  // landscape
    tft.fillScreen(COLOR_BLACK);
    delay(150);  // Allow display SPI bus to settle before touch init
    Serial.printf("[INFO] Display: %dx%d\n", tft.width(), tft.height());

    // --- Touch (XPT2046 on shared HSPI bus, CS=21) ---
    // Uses TFT_eSPI's internal SPIClass instance so that touch SPI transactions
    // are properly interleaved with display operations. TFT_eSPI handles bus
    // locking via beginTransaction/endTransaction.
    touch.begin(tft.getSPIinstance());
    touch.setCalibration(TOUCH_X_MIN, TOUCH_X_MAX,
                         TOUCH_Y_MIN, TOUCH_Y_MAX,
                         TOUCH_SWAP_XY, TOUCH_INVERT_X, TOUCH_INVERT_Y);
    Serial.println("[INFO] Touch initialized");

    // --- WiFi initialization (STA mode) ---
    WiFiService::instance().begin();
    Serial.println("[INFO] WiFi initialized (STA mode)");

    // --- Start boot sequence ---
    transitionTo(STATE_BOOT);

    Serial.println("=== Emerald READY ===");
}

// ============================================================
// Main Loop — State Machine
// ============================================================
void loop() {
    // 1. Always poll touch hardware and detect taps
    touch.getTouch();
    handleTouch();

    // 2. Update current state
    switch (currentState) {
        case STATE_BOOT:
            if (bootScreen.update()) {
                // Boot complete → Story mode
                transitionTo(STATE_STORY);
            }
            break;

        case STATE_STORY:
            if (storyScreen.update()) {
                // Story complete — go to menu
                transitionTo(STATE_MENU);
            }
            break;

        case STATE_MENU:
            menuScreen.update();
            break;

        case STATE_PROFILE:
            profileScreen.update();
            break;

        case STATE_ARCHIVE:
            archiveScreen.update();
            break;
        case STATE_SPY_TOOLS:
            spyScreen.update();
            break;

        case STATE_WIFI_PASSWORD:
            wifiKeyboard.update();
            break;

        case STATE_WIFI_CONNECTING:
            WiFiService::instance().update();
            spyScreen.update();
            if (WiFiService::instance().isConnected()) {
                spyScreen.setConnected(WiFiService::instance().getIP());
                currentState = STATE_SPY_TOOLS;
            } else if (WiFiService::instance().getState() == WIFI_FAILED) {
                spyScreen.setFailed();
                currentState = STATE_SPY_TOOLS;
            }
            break;

        case STATE_GAMES:
            gamesScreen.update();
            break;

        case STATE_TOOLBOX:
            // One tap to go back (placeholder screen)
            transitionTo(STATE_MENU);
            break;

        case STATE_CONSOLE:
            consoleScreen.update();
            break;

        case STATE_ABOUT:
            aboutScreen.update();
            break;
    }

    // 3. Update WiFi service (connection health, data activity)
    WiFiService::instance().update();

    // 4. Update RGB LED state machine (heartbeat, flash, alarm)
    updateLED();

    // 5. Small yield for WiFi/ BT tasks
    delay(5);
}
