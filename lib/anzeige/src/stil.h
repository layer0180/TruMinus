// Gemeinsame Farben, Schriften und Bausteine der Oberfläche.
// Farben wie im Wohnmobil-Dashboard (espwomomonitoring), damit beide Displays gleich aussehen.
#pragma once
#include "lvgl.h"

LV_FONT_DECLARE(schrift_14)
LV_FONT_DECLARE(schrift_18)
LV_FONT_DECLARE(schrift_26)
LV_FONT_DECLARE(schrift_56)

#define SYM_HAKEN "\xEF\x80\x8C"     // F00C
#define SYM_WARNUNG "\xEF\x81\xB1"   // F071
#define SYM_EINAUS "\xEF\x80\x91"    // F011
#define SYM_PLUS "\xEF\x81\xA7"      // F067
#define SYM_MINUS "\xEF\x81\xA8"     // F068
#define SYM_FLAMME "\xEF\x81\xAD"    // F06D
#define SYM_TROPFEN "\xEF\x81\x83"   // F043
#define SYM_WIND "\xEF\x9C\xAE"      // F72E
#define SYM_THERMO "\xEF\x8B\x89"    // F2C9
#define SYM_FROST "\xEF\x8B\x9C"     // F2DC
#define SYM_BLITZ "\xEF\x83\xA7"     // F0E7
#define SYM_WLAN "\xEF\x87\xAB"      // F1EB
#define SYM_KREISEL "\xEF\x80\xA1"   // F021
#define SYM_INFO "\xEF\x81\x9A"      // F05A
#define SYM_HAUS "\xEF\x80\x95"      // F015
#define SYM_FENSTER "\xEF\x8B\x90"   // F2D0

static const uint32_t HINTERGRUND = 0x0D1116;
static const uint32_t KACHEL = 0x1A2129;
static const uint32_t KACHEL_GEDRUECKT = 0x28323D;
static const uint32_t KACHEL_AKTIV = 0x173A2B;  // gewählte Option, dunkles Grün
static const uint32_t TEXT = 0xF2F5F8;
static const uint32_t TEXT_LEISE = 0x9AA7B4;
static const uint32_t TEXT_ALT = 0x5E6975;  // keine aktuellen Daten, nicht wählbar
static const uint32_t GRUEN = 0x43D68F;
static const uint32_t GELB = 0xFFC440;
static const uint32_t ROT = 0xFF6161;
static const uint32_t ORANGE = 0xFF9F43;  // Flamme

// Nur bei echter Änderung setzen, sonst zeichnet LVGL die Fläche unnötig neu.
void text(lv_obj_t *o, const char *t);
void farbe(lv_obj_t *o, uint32_t f);
void hintergrund(lv_obj_t *o, uint32_t f);
void rahmen(lv_obj_t *o, uint32_t f, int breite);
void sichtbar(lv_obj_t *o, bool an);

lv_obj_t *flaeche(lv_obj_t *eltern, int x, int y, int b, int h, uint32_t f);
lv_obj_t *label(lv_obj_t *eltern, const lv_font_t *schrift, uint32_t f);
// Abgerundete, antippbare Fläche
lv_obj_t *knopf(lv_obj_t *eltern, int x, int y, int b, int h, lv_event_cb_t beiTippen, void *wert);
// Knopf mit zentrierter Beschriftung, gibt das Label zurück
lv_obj_t *knopfText(lv_obj_t *eltern, int x, int y, int b, int h, const lv_font_t *schrift, const char *t,
                    lv_event_cb_t beiTippen, void *wert, lv_obj_t **knopfAus = nullptr);
