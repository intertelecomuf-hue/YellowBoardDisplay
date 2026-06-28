/**
 * BootScreen.cpp — Emerald Boot Sequence
 *
 * Non-blocking boot animation using millis() state machine.
 */

#include "BootScreen.h"
#include "../config.h"
#include "../ui/Animations.h"
#include "../ui/UIComponents.h"

extern TFT_eSPI tft;

// Boot terminal lines — transliterated (TFT_eSPI has no Cyrillic support)
const char* BootScreen::_lines[NUM_LINES] = {
    "> Zapusk yadra Emerald...",
    "> Zavantazhennya drayveriv...",
    "> Montazh faylovoyi systemy...",
    "> Zavantazhennya profilyu...   [Fedir]",
    "> Vidnovlennya dosyagnen...    [21 found]",
    "> Kalibrovka sensoriv...",
    "> Pidklyuchennya do maybutnogo...",
    "OK  Emerald gotovyy."
};

BootScreen::BootScreen()
    : _phase(0)
    , _phaseStart(0)
    , _lastLineTime(0)
    , _currentLine(-1)
    , _progressPercent(0)
    , _complete(false)
{
}

void BootScreen::start() {
    _phase = 0;
    _phaseStart = millis();
    _lastLineTime = 0;
    _currentLine = -1;
    _progressPercent = 0;
    _complete = false;

    tft.fillScreen(COLOR_BG);
}

bool BootScreen::isComplete() {
    return _complete;
}

bool BootScreen::update() {
    if (_complete) return true;

    unsigned long now = millis();
    unsigned long elapsed = now - _phaseStart;

    switch (_phase) {
        // ============================================================
        // Phase 0: Black screen (300ms)
        // ============================================================
        case 0: {
            if (elapsed >= 300) {
                _phase = 1;
                _phaseStart = now;
            }
            break;
        }

        // ============================================================
        // Phase 1: Logo "Emerald" with glow + version
        // ============================================================
        case 1: {
            tft.fillScreen(COLOR_BG);

            // Glow text: Emerald — на темно-зеленому фоні
            drawGlowText(OS_NAME, DISP_WIDTH / 2, DISP_HEIGHT / 2 - 20, 6, COLOR_NEON);

            // Version below
            char verBuf[48];
            snprintf(verBuf, sizeof(verBuf), "%s x %s", OS_VERSION, OS_EDITION);
            tft.setTextColor(COLOR_DIM, COLOR_BG);
            tft.setTextSize(1);
            tft.setTextDatum(CC_DATUM);
            tft.drawString(verBuf, DISP_WIDTH / 2, DISP_HEIGHT / 2 + 20, 2);
            tft.setTextDatum(TL_DATUM);

            // Small delay to show logo
            if (elapsed >= 1500) {
                _phase = 2;
                _phaseStart = now;
                _lastLineTime = now;
                _currentLine = -1;
                // Clear for terminal lines — true black for terminal look
                tft.fillScreen(COLOR_BLACK);
            }
            break;
        }

        // ============================================================
        // Phase 2: Terminal lines appearing one by one
        // ============================================================
        case 2: {
            // Check if it's time for the next line
            if (_currentLine < NUM_LINES - 1 &&
                now - _lastLineTime >= BOOT_LINE_DELAY) {

                _currentLine++;
                _lastLineTime = now;

                // Draw the new line — shifted up for more room
                int lineY = 16 + _currentLine * 20;
                uint16_t lineColor = (_currentLine == NUM_LINES - 1)
                                     ? COLOR_NEON2   // last line is green checkmark
                                     : COLOR_TEXT;

                const char* prefix = (_currentLine == NUM_LINES - 1) ? "" : "";
                char displayText[64];
                snprintf(displayText, sizeof(displayText), "%s%s",
                         prefix, _lines[_currentLine]);

                tft.setTextColor(lineColor, COLOR_BLACK);
                tft.setTextSize(1);
                tft.drawString(displayText, 16, lineY, 2);
            }

            // If all lines shown, wait a moment then go to progress phase
            if (_currentLine >= NUM_LINES - 1 && now - _lastLineTime >= 800) {
                _phase = 3;
                _phaseStart = now;
                _progressPercent = 0;
            }
            break;
        }

        // ============================================================
        // Phase 3: Progress bar (fills alongside the already-shown lines)
        // ============================================================
        case 3: {
            // Calculate progress based on time (phase duration ~1.5s)
            unsigned long progElapsed = now - _phaseStart;
            _progressPercent = (progElapsed * 100) / 1500;
            if (_progressPercent > 100) _progressPercent = 100;

            // Draw progress bar at bottom
            int barY = DISP_HEIGHT - 50;
            drawProgressBar(20, barY, DISP_WIDTH - 80, 16,
                           _progressPercent, COLOR_NEON);

            if (_progressPercent >= 100) {
                // Wait briefly then fade out
                if (now - _phaseStart >= 1800) {
                    _phase = 4;
                    _phaseStart = now;
                }
            }
            break;
        }

        // ============================================================
        // Phase 4: Fade out (draw black overlay with increasing opacity)
        // ============================================================
        case 4: {
            unsigned long fadeElapsed = now - _phaseStart;
            int alpha = (fadeElapsed * 255) / FADE_DURATION_MS;
            if (alpha > 255) alpha = 255;

            // Simple fade: draw progressively darker overlay
            int lines = (alpha * DISP_HEIGHT) / 255 / 4;
            for (int i = 0; i < lines; i++) {
                tft.drawFastHLine(0, i * 4, DISP_WIDTH, COLOR_BLACK);
            }

            if (fadeElapsed >= (unsigned long)FADE_DURATION_MS + 200) {
                _complete = true;
                tft.fillScreen(COLOR_BLACK);
            }
            break;
        }
    }

    return _complete;
}
