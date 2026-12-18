// Touch-Oberfläche für das CYD (320 x 240 Pixel, quer).
//
// Vier Seiten: Heizung, Wasser, Lüfter, Info. Die Oberfläche kennt nur LVGL und den
// TrumaZustand, sie läuft daher auch am PC (tools/vorschau).
//
// Bedienungen gehen als Befehl mit Thema und Wert hinaus, wie bei MQTT unter truma/set:
//   "heating" 0|1, "temp" 5.0..30.0, "boiler" off|eco|high|boost,
//   "fan" eco|high|off|1..10, "error_reset" 1
#pragma once
#include "lvgl.h"
#include "truma_ble.h"

struct AnzeigeExtras {
    bool wlan;
    bool mqtt;
    bool bluetooth;
    const char *ip;  // leer, wenn kein WLAN
    uint16_t heizung;  // erkannte Heizung (HEIZUNG_...)
};

typedef void (*AnzeigeBefehl)(const char *thema, const char *wert);

enum AnzeigeSeite { SEITE_HEIZUNG = 0, SEITE_WASSER, SEITE_LUEFTER, SEITE_INFO, SEITEN };

// Baut die Oberfläche auf dem aktiven Bildschirm auf.
void anzeigeAufbauen(AnzeigeBefehl befehl);
// Regelmäßig aufrufen, etwa alle 200 ms. "jetztMs" ist eine fortlaufende Zeit in ms.
void anzeigeAktualisieren(const TrumaZustand &z, const AnzeigeExtras &e, uint32_t jetztMs);
void anzeigeSeite(AnzeigeSeite s);
