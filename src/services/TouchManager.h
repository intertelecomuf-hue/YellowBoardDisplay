/**
 * TouchManager.h — XPT2046 touch handling with debounce & calibration
 *
 * Uses the PENIRQ pin (GPIO36) for touch detection and reads X/Y
 * coordinates directly via the shared TFT_eSPI HSPI bus.
 *
 * Usage:
 *   TouchManager touch;
 *   touch.begin(tft.getSPIinstance());
 *   touch.setCalibration(...);
 */

#ifndef TOUCH_MANAGER_H
#define TOUCH_MANAGER_H

#include <Arduino.h>
#include <SPI.h>

struct TouchEvent {
    bool pressed;   // true if finger is down
    int x, y;       // calibrated screen coordinates
};

class TouchManager {
public:
    TouchManager();

    /**
     * Initialize touch.
     * @param spiBus  Reference to the TFT_eSPI SPI bus (from tft.getSPIinstance())
     */
    void begin(SPIClass& spiBus);

    /**
     * Returns the current touch state (debounced).
     * Call once per loop iteration to poll hardware and detect taps.
     */
    TouchEvent getTouch();

    /**
     * Returns true for a single tap event (press + release debounced).
     * Also fills tapX, tapY with coordinates.
     */
    bool getTap(int &tapX, int &tapY);

    /**
     * Calibration helpers
     */
    void setCalibration(int xMin, int xMax, int yMin, int yMax,
                        bool swapXY, bool invertX, bool invertY);

private:
    SPIClass* _spi;
    uint8_t _csPin;
    uint8_t _irqPin;

    unsigned long _lastTouchTime;
    unsigned long _debounceMs;

    // Calibration params
    int _xMin, _xMax, _yMin, _yMax;
    bool _swapXY, _invertX, _invertY;

    // Tap detection state machine
    bool _wasTouching;
    bool _tapHappened;
    int  _tapX, _tapY;

    // Raw touch data
    int16_t _xraw, _yraw;

    void calibrate(int rawX, int rawY, int &outX, int &outY);

    /**
     * Read raw X, Y values from XPT2046 via shared SPI bus.
     * Uses PENIRQ pin for touch detection instead of Z-pressure measurement,
     * because the XPT2046's Z1/Z2 command encoding does not match ADS7846.
     */
    bool readTouchXY(int16_t &x, int16_t &y);

    /** Best-two-of-three averaging (same algorithm as XPT2046_Touchscreen library) */
    static int16_t bestTwoAvg(int16_t a, int16_t b, int16_t c);
};

#endif // TOUCH_MANAGER_H
