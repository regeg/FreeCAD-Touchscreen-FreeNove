/**
 * @file display.h
 * @brief Interface used by the firmware to initialize and service the display.
 *
 * Requires the LVGL, Arduino, and TFT_eSPI libraries and board definitions
 * supplied by the PlatformIO project. Call init() before using the display.
 * During standby, use detectWakeTouch() in place of the regular LVGL cycle.
 */
#ifndef __DISPLAY_H
#define __DISPLAY_H

#include "lvgl.h"
#include "Arduino.h"
#include "TFT_eSPI.h"

#ifdef FNK0104N_3P5_320x480_ST77922
  #define LV_COLOR_16_SWAP 1
#elif defined FNK0104AB_2P8_240x320_ILI9341
  #define LV_COLOR_16_SWAP 0
  #define I2C_SCL 15
  #define I2C_SDA 16
  #define INT_N_PIN 17
  #define RST_N_PIN 18
#endif

#define TFT_DIRECTION 1   //TFT direction

class Display
{
private:

public:
    /// Initialize the LCD, touch controller, and LVGL drivers.
    void init();
    /// Service LVGL once while the panel is awake.
    void routine();
    /// Turn the backlight on when @p on is true, or off when false.
    void setBacklight(bool on);
    /// Return true for a standby touch and suppress that touch until release.
    bool detectWakeTouch();
};

#endif
