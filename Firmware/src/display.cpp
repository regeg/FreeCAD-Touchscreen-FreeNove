/**
 * @file display.cpp
 * @brief Connect the panel's LCD and FT6336U touch controller to LVGL.
 *
 * Requirements: use the FNK0104S board configuration in PlatformIO for the
 * ST7796 display, backlight pin and polarity, and 480 x 320 landscape
 * geometry. Touch coordinates must follow the display rotation. Register
 * one LVGL pointer with a 500 ms hold threshold and consume a wake touch
 * through release so that it cannot dispatch a FreeCAD command.
 */
#include "display.h"
#include "FT6336U.h"

// Constructor pin order: SDA, SCL, reset, interrupt.
static FT6336U ft6336u(16, 15, 18, 17);
static bool ignoreWakeTouch = false;

#ifdef FNK0104N_3P5_320x480_ST77922
  static const uint16_t screenWidth  = 320;
  static const uint16_t screenHeight = 480;
#elif defined FNK0104AB_2P8_240x320_ILI9341
  static const uint16_t screenWidth  = 240;
  static const uint16_t screenHeight = 320;
#elif defined FNK0104S_4P0_320x480_ST7796
  static const uint16_t screenWidth  = 480;
  static const uint16_t screenHeight = 320;
#endif

#ifdef FNK0104N_3P5_320x480_ST77922
 #include <SPI.h>
 #include "ST77922.h"

 static lv_disp_draw_buf_t draw_buf;
 static lv_color_t buf[ 480 * 40 ];

 ST77922 tft_st77922 = ST77922();

 /**
  * @brief Expand a display flush area to four-pixel boundaries for the ST77922.
  * @param disp_drv LVGL driver invoking this callback.
  * @param area Region to expand in place before rendering.
  */
 void my_rounder_cb(lv_disp_drv_t * disp_drv, lv_area_t * area)
 {
   area->x1 = area->x1 & ~0x3;
   area->y1 = area->y1 & ~0x3;

   area->x2 = area->x2 | 0x3;
   area->y2 = area->y2 | 0x3;
 }

#else
 static lv_disp_draw_buf_t draw_buf;
 static lv_color_t buf[ screenWidth * 40 ];

 TFT_eSPI tft = TFT_eSPI(screenWidth, screenHeight); /* TFT instance */
#endif

#if LV_USE_LOG != 0
/* Serial debugging */
/**
 * @brief Forward an LVGL diagnostic message to serial and flush the stream.
 * @param buf Null-terminated diagnostic text supplied by LVGL.
 * Keep LVGL logging disabled in the normal firmware build because this
 * serial connection also carries the FreeCAD protocol.
 */
void my_print(const char * buf)
{
    Serial.printf(buf);
    Serial.flush();
}
#endif

/* Display flushing */
/**
 * @brief Send a rendered rectangle to the LCD and release the LVGL buffer.
 * @param disp Display driver to notify when the transfer completes.
 * @param area Inclusive screen coordinates for the update.
 * @param color_p Source pixels for the rectangle.
 */
void my_disp_flush( lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p )
{
    uint32_t w = ( area->x2 - area->x1 + 1 );
    uint32_t h = ( area->y2 - area->y1 + 1 );
    
    #if defined FNK0104N_3P5_320x480_ST77922
      tft_st77922.Fill_Colors(area->x1, area->y1, w, h, (uint16_t *)color_p);
    #else
      tft.startWrite();
      tft.setAddrWindow( area->x1, area->y1, w, h );
      tft.pushColors((uint16_t*)&color_p->full, w * h, true );
      tft.endWrite();
    #endif

    lv_disp_flush_ready( disp );
}

/*Read the touchpad*/
/**
 * @brief Sample the first touch and map it to landscape coordinates.
 * @param indev_driver LVGL pointer driver invoking this callback.
 * @param data Output press state and position for LVGL.
 * Report release while a wake touch is being consumed. Clear that guard
 * once the touch controller reports no contact.
 */
void my_touchpad_read( lv_indev_drv_t * indev_driver, lv_indev_data_t * data )
{
    const auto touch = ft6336u.scan();

    if (touch.touch_count == 0) {
        ignoreWakeTouch = false;
    }
    if (touch.touch_count == 0 || ignoreWakeTouch) {
        data->state = LV_INDEV_STATE_REL;
        return;
    }

    data->state = LV_INDEV_STATE_PR;
    data->point.x = constrain(static_cast<int>(touch.tp[0].y), 0, 479);
    data->point.y = constrain(320 - static_cast<int>(touch.tp[0].x), 0, 319);
}

/**
 * @brief Initialize the touch controller, LCD, LVGL, and their driver bindings.
 * Configure rotation, the draw buffer, and the long-press duration before the
 * application creates any controls.
 */
void Display::init(void)
{
    ft6336u.begin();

  #if LV_USE_LOG != 0
    lv_log_register_print_cb( my_print ); /* register print function for debugging */
#endif
    #ifdef FNK0104N_3P5_320x480_ST77922
      tft_st77922.Init();
      tft_st77922.Set_Rotation(TFT_DIRECTION);
      
      lv_init();
      lv_disp_draw_buf_init( &draw_buf, buf, NULL, screenWidth * 40 );
    #else
      lv_init();
      tft.begin();          /* TFT init */
      tft.setRotation( TFT_DIRECTION ); /* Landscape orientation, flipped */
      lv_disp_draw_buf_init( &draw_buf, buf, NULL, screenWidth * 10 );
    #endif
    
    /*Initialize the display*/
    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init( &disp_drv );
    /*Change the following line to your display resolution*/
    disp_drv.hor_res = screenWidth;
    disp_drv.ver_res = screenHeight;
    disp_drv.flush_cb = my_disp_flush;
    disp_drv.draw_buf = &draw_buf;
    #ifdef FNK0104N_3P5_320x480_ST77922
      disp_drv.rounder_cb = my_rounder_cb;
    #endif
    
    lv_disp_drv_register( &disp_drv );

    /*Initialize the (dummy) input device driver*/
    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init( &indev_drv );
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = my_touchpad_read;
    indev_drv.long_press_time = 500;
    lv_indev_drv_register( &indev_drv );
}

/**
 * @brief Run one LVGL service cycle for input, timers, and display updates.
 * The application calls this periodically while the panel is awake.
 */
void Display::routine(void)
{
    lv_task_handler();
}

/**
 * @brief Drive the backlight to the requested state using the board polarity.
 * @param on True to light the panel, false to darken it.
 */
void Display::setBacklight(bool on)
{
    digitalWrite(TFT_BL, on ? TFT_BACKLIGHT_ON : !TFT_BACKLIGHT_ON);
}

/**
 * @brief Poll the touch controller while LVGL updates are paused.
 * @return True when contact is detected. Latch that touch for suppression
 *         by the LVGL input callback until release.
 */
bool Display::detectWakeTouch()
{
    // Suppress the waking press until release, even if the PC reconnects during it.
    ignoreWakeTouch = ft6336u.scan().touch_count != 0;
    return ignoreWakeTouch;
}
