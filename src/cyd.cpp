#ifdef CYD_DISPLAY
#include "cyd.hpp"
#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <lvgl.h>
#include "anzeige.h"
#include "zustand.hpp"

//touch controller XPT2046 on its own spi bus
#define TOUCH_CS 33
#define TOUCH_IRQ 36
#define TOUCH_SCLK 25
#define TOUCH_MISO 39
#define TOUCH_MOSI 32
//raw touch values at the edges of the screen, adjust them if the touch is off
#define TOUCH_X_MIN 200
#define TOUCH_X_MAX 3700
#define TOUCH_Y_MIN 240
#define TOUCH_Y_MAX 3800

#define BREITE 320
#define HOEHE 240
#define BL_KANAL 0

static TFT_eSPI tft;
static SPIClass touchSpi(VSPI);
static XPT2046_Touchscreen touch(TOUCH_CS, TOUCH_IRQ);
//one tenth of the screen, double buffered is not worth the ram here
//lvgl needs the buffer 4 byte aligned, otherwise it stops with an assert
alignas(4) static uint8_t puffer[BREITE * 24 * 2];

static volatile uint8_t helligkeit = HELL;
//a touch on a dark screen only wakes it up, ignore it until it's released
static bool weckBeruehrung = false;

static void hell(uint8_t wert) {
  if (wert != helligkeit) {
    helligkeit = wert;
    ledcWrite(BL_KANAL, wert);
  }
}

static uint32_t tick() {
  return millis();
}

static void zeichnen(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
  uint32_t b = lv_area_get_width(a), h = lv_area_get_height(a);
  tft.startWrite();
  tft.setAddrWindow(a->x1, a->y1, b, h);
  tft.pushColors((uint16_t *)px, b * h, true);
  tft.endWrite();
  lv_display_flush_ready(d);
}

static void beruehrung(lv_indev_t *, lv_indev_data_t *data) {
  data->state = LV_INDEV_STATE_RELEASED;
  if (!touch.touched()) {
    weckBeruehrung = false;
    return;
  }
  TS_Point p = touch.getPoint();
  if (helligkeit < HELL || weckBeruehrung) {
    //the screen was dark or dimmed: wake it up and swallow the touch
    weckBeruehrung = true;
    hell(HELL);
    lv_display_trigger_activity(nullptr);
    return;
  }
  int x = map(p.x, TOUCH_X_MIN, TOUCH_X_MAX, 0, BREITE - 1);
  int y = map(p.y, TOUCH_Y_MIN, TOUCH_Y_MAX, 0, HOEHE - 1);
  data->point.x = constrain(x, 0, BREITE - 1);
  data->point.y = constrain(y, 0, HOEHE - 1);
  data->state = LV_INDEV_STATE_PRESSED;
}

static void befehl(const char *thema, const char *wert) {
  Serial.printf("display: %s = %s\n", thema, wert);
  BefehlSenden(thema, wert);
}

static void anzeigeTask(void *) {
  lv_init();
  lv_tick_set_cb(tick);
  lv_display_t *d = lv_display_create(BREITE, HOEHE);
  lv_display_set_buffers(d, puffer, nullptr, sizeof(puffer), LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(d, zeichnen);
  lv_indev_t *zeiger = lv_indev_create();
  lv_indev_set_type(zeiger, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(zeiger, beruehrung);
  anzeigeAufbauen(befehl);

  unsigned long letzte = 0;
  bool warnungVorher = false;
  TrumaZustand z;
  TVerbindungen v;
  while (true) {
    unsigned long jetzt = millis();
    if (jetzt - letzte >= 250) {
      letzte = jetzt;
      if (ZustandLesen(z, v)) {
        AnzeigeExtras e = {v.wlan, v.mqtt, v.bluetooth, v.ip, v.heizung};
        anzeigeAktualisieren(z, e, jetzt);
        //wake up the display on a new fault or when the connection is lost
        bool warnung = !z.linOk || z.stoerung || z.fehlerKlasse != 0;
        if (warnung && !warnungVorher) {
          lv_display_trigger_activity(nullptr);
          hell(HELL);
        }
        warnungVorher = warnung;
      }
      uint32_t ruhe = lv_display_get_inactive_time(nullptr) / 1000;
      if (ruhe >= AUS_NACH_S) {
        hell(0);
      } else if (ruhe >= DIMMEN_NACH_S) {
        if (helligkeit > GEDIMMT) hell(GEDIMMT);
      }
    }
    uint32_t warten = lv_timer_handler();
    if (warten > 20) warten = 20;
    vTaskDelay(pdMS_TO_TICKS(warten > 0 ? warten : 1));
  }
}

void CydStart() {
  tft.begin();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  ledcSetup(BL_KANAL, 5000, 8);
  ledcAttachPin(TFT_BL, BL_KANAL);
  ledcWrite(BL_KANAL, HELL);

  touchSpi.begin(TOUCH_SCLK, TOUCH_MISO, TOUCH_MOSI, TOUCH_CS);
  touch.begin(touchSpi);
  touch.setRotation(1);

  //core 0 like wifi and bluetooth, the main loop on core 1 is busy with the lin bus
  xTaskCreatePinnedToCore(anzeigeTask, "anzeige", 8192, nullptr, 1, nullptr, 0);
}

bool CydWach() {
  return helligkeit > 0;
}
#endif
