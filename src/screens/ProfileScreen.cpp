/**
 * ProfileScreen.cpp — [USR] My Profile
 *
 * Avatar circle "F", name, level, 2x2 stat boxes, badge pills, back button.
 */

#include "ProfileScreen.h"
#include "../config.h"
#include "../ui/UIComponents.h"

extern TFT_eSPI tft;

// ============================================================
// Badge definitions
// ============================================================
static const char* BADGES[] = {
    "IoT Pioneer",   "Console Eng.",
    "Space Dev",     "BT Expert",
    "Web Dev",       "Kahoot Champ",
    "Self-Solderer",
};
static const int BADGE_COUNT = 7;

ProfileScreen::ProfileScreen() {}

void ProfileScreen::start() {
    tft.fillScreen(COLOR_BG);
    drawHeader("[ MY PROFILE ]", false);
    drawContent();
    // No status bar — back button at bottom instead
}

bool ProfileScreen::update() { return false; }

void ProfileScreen::handleTap(int x, int y) {
    (void)x; (void)y;
}

// ============================================================
// Draw a single stat box (rounded rect with dim border)
// ============================================================
void ProfileScreen::drawStatBox(int x, int y, int w, int h,
                                 const char* label, const char* value) {
    tft.fillRoundRect(x, y, w, h, 4, COLOR_PANEL);
    tft.drawRoundRect(x, y, w, h, 4, COLOR_DIM);

    tft.setTextDatum(TL_DATUM);
    tft.setTextSize(1);
    tft.setTextColor(COLOR_DIM, COLOR_PANEL);
    tft.drawString(label, x + 5, y + 4, 1);

    tft.setTextSize(2);
    tft.setTextColor(COLOR_YELLOW, COLOR_PANEL);
    tft.drawString(value, x + 5, y + 16, 2);
}

// ============================================================
// Content
// ============================================================
void ProfileScreen::drawContent() {
    // Avatar circle with "F"
    tft.fillCircle(36, 56, 22, COLOR_PANEL);
    tft.drawCircle(36, 56, 22, COLOR_NEON);
    tft.setTextDatum(CC_DATUM);
    tft.setTextSize(2);
    tft.setTextColor(COLOR_NEON, COLOR_PANEL);
    tft.drawString("F", 36, 56, 2);

    // Name
    tft.setTextDatum(TL_DATUM);
    tft.setTextSize(2);
    tft.setTextColor(COLOR_NEON, COLOR_BG);
    tft.drawString(USER_NAME, 68, 34, 2);

    // Level + Title
    tft.setTextSize(1);
    tft.setTextColor(COLOR_NEON2, COLOR_BG);
    char buf[40];
    snprintf(buf, sizeof(buf), "Level %d  %s", USER_LEVEL, USER_TITLE);
    tft.drawString(buf, 68, 58, 1);
    tft.drawString("robocode.ua  Intro Coding", 68, 70, 1);

    // Divider line
    tft.drawFastHLine(0, 86, DISP_WIDTH, COLOR_PANEL);
    tft.drawFastHLine(0, 87, DISP_WIDTH, COLOR_PANEL);

    // 2x2 Stat boxes
    drawStatBox(8,   94, 74, 40, "Achievements", "21");
    drawStatBox(86,  94, 74, 40, "Technologies", "12+");
    drawStatBox(164, 94, 74, 40, "Projects",     "8");
    drawStatBox(242, 94, 74, 40, "Kahoot Wins",  ":)");

    // Badges label
    tft.setTextDatum(TL_DATUM);
    tft.setTextSize(1);
    tft.setTextColor(COLOR_DIM, COLOR_BG);
    tft.drawString("BADGES:", 8, 144, 1);

    // Badge pills with green borders
    int bx = 8, by = 158;
    for (int i = 0; i < BADGE_COUNT; i++) {
        int bw = tft.textWidth(BADGES[i]) + 12; // measured in font 1
        // If doesn't fit on row, wrap
        if (bx + bw > 310) { bx = 8; by += 18; }
        tft.drawRoundRect(bx, by, bw, 15, 3, COLOR_NEON);
        tft.setTextColor(COLOR_NEON, COLOR_BG);
        tft.setTextDatum(CL_DATUM);
        tft.drawString(BADGES[i], bx + 6, by + 8, 1);
        bx += bw + 4;
    }

    // Back button at bottom
    int btnY = DISP_HEIGHT - 26;  // y = 214
    tft.drawRoundRect(90, btnY, 140, 18, 4, COLOR_DIM);
    tft.setTextColor(COLOR_DIM, COLOR_BG);
    tft.setTextDatum(CC_DATUM);
    tft.setTextSize(1);
    tft.drawString("< BACK", 160, btnY + 9, 1);
    tft.setTextDatum(TL_DATUM);
}
