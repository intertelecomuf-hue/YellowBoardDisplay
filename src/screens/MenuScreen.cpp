/**
 * MenuScreen.cpp — Main Menu (2×4 grid)
 */

#include "MenuScreen.h"
#include "../config.h"
#include "../ui/UIComponents.h"
#include "../ui/Animations.h"

extern TFT_eSPI tft;

// ============================================================
// Menu Tile Definitions
// ============================================================
const MenuScreen::MenuTile MenuScreen::_tiles[MENU_TILE_COUNT] = {
    { "[USR]", "My Profile",     "Level, achievements"    },   // 0
    { "[MAP]", "My Missions",    "Full learning timeline" },   // 1
    { "[SPY]", "Spy Tools",      "WiFi + Bluetooth"       },   // 2
    { "[GAM]", "Mini Games",     "Snake, Space Shooter"   },   // 3
    { "[BOX]", "Toolbox",        "Calculator, stopwatch"  },   // 4
    { "[TMR]", "System Console", "Terminal, commands"     },   // 5
    { "[MSG]", "From Family",    "Message from parents"   },   // 6
};

// ============================================================
MenuScreen::MenuScreen()
    : _selectedTile(-1)
    , _highlightEnd(0)
{
}

void MenuScreen::start() {
    _selectedTile = -1;
    _highlightEnd = 0;

    tft.fillScreen(COLOR_BG);
    drawHeader();
    for (int i = 0; i < MENU_TILE_COUNT; i++) {
        drawTile(i, false);
    }
    drawStatusBarInternal();
}

bool MenuScreen::update() {
    // If there's an active highlight, check if it's expired
    if (_highlightEnd > 0 && millis() >= _highlightEnd) {
        // Redraw the tile without highlight
        if (_selectedTile >= 0 && _selectedTile < MENU_TILE_COUNT) {
            drawTile(_selectedTile, false);
        }
        _selectedTile = -1;
        _highlightEnd = 0;
    }
    return false;
}

int MenuScreen::handleTap(int x, int y) {
    // Header area? Ignore
    if (y < GRID_Y) return -1;

    // Status bar area? Ignore
    if (y >= DISP_HEIGHT - STATUSBAR_HEIGHT) return -1;

    int idx = hitTest(x, y);
    if (idx >= 0 && idx < MENU_TILE_COUNT) {
        _selectedTile = idx;
        _highlightEnd = millis() + 150; // 150ms highlight
        drawTile(idx, true);

        // Return the tile index after a short delay
        // (caller will handle the transition)
        return idx;
    }

    return -1;
}

int MenuScreen::selectedTile() {
    return _selectedTile;
}

int MenuScreen::hitTest(int x, int y) {
    for (int i = 0; i < MENU_TILE_COUNT; i++) {
        int col = i % 2;
        int row = i / 2;
        int tx = GRID_X + col * (TILE_W + TILE_GAP);
        int ty = GRID_Y + row * (TILE_H + TILE_GAP);

        // Last tile (row 3) centered
        if (i == 6) {
            tx = (DISP_WIDTH - TILE_W) / 2;
            ty = GRID_Y + 3 * (TILE_H + TILE_GAP);
        }

        if (x >= tx && x <= tx + TILE_W && y >= ty && y <= ty + TILE_H) {
            return i;
        }
    }
    return -1;
}

void MenuScreen::drawTile(int index, bool highlight) {
    int col = index % 2;
    int row = index / 2;
    int tx = GRID_X + col * (TILE_W + TILE_GAP);
    int ty = GRID_Y + row * (TILE_H + TILE_GAP);

    // Last tile centered
    if (index == 6) {
        tx = (DISP_WIDTH - TILE_W) / 2;
        ty = GRID_Y + 3 * (TILE_H + TILE_GAP);
    }

    uint16_t borderColor = highlight ? COLOR_NEON : COLOR_DIM;
    uint16_t bgColor = highlight ? COLOR_DIM : COLOR_BG;

    // Card
    tft.fillRoundRect(tx, ty, TILE_W, TILE_H, CARD_RADIUS, bgColor);
    tft.drawRoundRect(tx, ty, TILE_W, TILE_H, CARD_RADIUS, borderColor);

    const MenuTile &t = _tiles[index];

    // Icon — centered in upper portion (font 4)
    tft.setTextColor(COLOR_NEON, bgColor);
    tft.setTextSize(1);
    tft.setTextDatum(CC_DATUM);
    tft.drawString(t.icon, tx + TILE_W / 2, ty + 14, 4);
    tft.setTextDatum(TL_DATUM);

    // Title — centered in lower portion (font 2)
    tft.setTextColor(COLOR_NEON, bgColor);
    tft.setTextSize(1);
    tft.setTextDatum(CC_DATUM);
    tft.drawString(t.title, tx + TILE_W / 2, ty + 32, 2);
    tft.setTextDatum(TL_DATUM);

    // No subtitle — removed per user request (doesn't fit 44px tile)
}

void MenuScreen::drawHeader() {
    char header[48];
    snprintf(header, sizeof(header), "%s    %s LVL%d",
             OS_NAME, USER_NAME, USER_LEVEL);

    tft.fillRect(0, 0, DISP_WIDTH, HEADER_HEIGHT, COLOR_PANEL);
    tft.drawFastHLine(0, HEADER_HEIGHT, DISP_WIDTH, COLOR_DIM);

    tft.setTextColor(COLOR_NEON, COLOR_PANEL);
    tft.setTextSize(1);
    tft.setTextDatum(CC_DATUM);
    tft.drawString(header, DISP_WIDTH / 2, HEADER_HEIGHT / 2, 2);
    tft.setTextDatum(TL_DATUM);
}

void MenuScreen::drawStatusBarInternal() {
    drawStatusBar("ONLINE", "09:41");
}

void MenuScreen::highlightTile(int index) {
    // Redraw all tiles without highlight
    for (int i = 0; i < MENU_TILE_COUNT; i++) {
        drawTile(i, false);
    }
    // Draw the selected tile with highlight
    if (index >= 0 && index < MENU_TILE_COUNT) {
        drawTile(index, true);
    }
    _selectedTile = index;
    _highlightEnd = millis() + 2000;
}
