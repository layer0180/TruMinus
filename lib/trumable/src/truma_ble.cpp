#include "truma_ble.h"

#include <math.h>

// Byte-Positionen, siehe doc/ble-protokoll.md
enum {
    P_KENNUNG = 0,
    P_VERSION = 2,
    P_ZAEHLER = 3,
    P_BITS = 4,
    P_BITS2 = 5,
    P_RAUM = 6,
    P_WASSER = 8,
    P_SOLL = 10,
    P_BOILER = 11,
    P_LUEFTER = 12,
    P_SPANNUNG = 13,
    P_FKLASSE = 14,
    P_FCODE = 15,
    P_BOOST = 16,
    P_BETRIEB = 17,
};

static const int16_t TEMP_FEHLT = INT16_MIN;
static const uint8_t BYTE_FEHLT = 0xFF;

static void temp16(uint8_t *p, float t)
{
    int16_t v = TEMP_FEHLT;
    if (!isnan(t) && t > -300.0f && t < 300.0f) v = (int16_t)lroundf(t * 10.0f);
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((uint16_t)v >> 8);
}

static float temp16Lesen(const uint8_t *p)
{
    int16_t v = (int16_t)(p[0] | (p[1] << 8));
    return v == TEMP_FEHLT ? NAN : v / 10.0f;
}

void trumaBleKodieren(const TrumaZustand &z, uint8_t zaehler, uint8_t aus[TRUMA_BLE_LAENGE])
{
    aus[P_KENNUNG] = TRUMA_BLE_KENNUNG_1;
    aus[P_KENNUNG + 1] = TRUMA_BLE_KENNUNG_2;
    aus[P_VERSION] = TRUMA_BLE_VERSION;
    aus[P_ZAEHLER] = zaehler;
    aus[P_BITS] = (z.linOk ? 0x01 : 0) | (z.heizungAn ? 0x02 : 0) | (z.brennerRaum ? 0x04 : 0) |
                  (z.brennerWasser ? 0x08 : 0) | (z.stoerung ? 0x10 : 0) | (z.resetLaeuft ? 0x20 : 0) |
                  (z.fensterZu ? 0x40 : 0) | (z.frostschutzOk ? 0x80 : 0);
    aus[P_BITS2] = z.netz230 ? 0x01 : 0;
    temp16(&aus[P_RAUM], z.raumTemp);
    temp16(&aus[P_WASSER], z.wasserTemp);
    aus[P_SOLL] = (isnan(z.raumSoll) || z.raumSoll < 0.0f || z.raumSoll > 120.0f)
                      ? BYTE_FEHLT
                      : (uint8_t)lroundf(z.raumSoll * 2.0f);
    aus[P_BOILER] = z.boiler;
    aus[P_LUEFTER] = (uint8_t)z.luefter;
    aus[P_SPANNUNG] = (isnan(z.spannung) || z.spannung < 0.0f || z.spannung > 25.0f)
                          ? BYTE_FEHLT
                          : (uint8_t)lroundf(z.spannung * 10.0f);
    aus[P_FKLASSE] = z.fehlerKlasse;
    aus[P_FCODE] = z.fehlerCode;
    aus[P_BOOST] = z.boostMin;
    aus[P_BETRIEB] = z.betrieb;
}

bool trumaBleZerlegen(const uint8_t *d, size_t laenge, TrumaZustand &z, uint8_t *zaehler)
{
    if (laenge < TRUMA_BLE_LAENGE) return false;
    if (d[P_KENNUNG] != TRUMA_BLE_KENNUNG_1 || d[P_KENNUNG + 1] != TRUMA_BLE_KENNUNG_2) return false;
    if (d[P_VERSION] != TRUMA_BLE_VERSION) return false;
    if (zaehler) *zaehler = d[P_ZAEHLER];
    uint8_t b = d[P_BITS];
    z.linOk = b & 0x01;
    z.heizungAn = b & 0x02;
    z.brennerRaum = b & 0x04;
    z.brennerWasser = b & 0x08;
    z.stoerung = b & 0x10;
    z.resetLaeuft = b & 0x20;
    z.fensterZu = b & 0x40;
    z.frostschutzOk = b & 0x80;
    z.netz230 = d[P_BITS2] & 0x01;
    z.raumTemp = temp16Lesen(&d[P_RAUM]);
    z.wasserTemp = temp16Lesen(&d[P_WASSER]);
    z.raumSoll = d[P_SOLL] == BYTE_FEHLT ? NAN : d[P_SOLL] / 2.0f;
    z.boiler = d[P_BOILER];
    z.luefter = (int8_t)d[P_LUEFTER];
    z.spannung = d[P_SPANNUNG] == BYTE_FEHLT ? NAN : d[P_SPANNUNG] / 10.0f;
    z.fehlerKlasse = d[P_FKLASSE];
    z.fehlerCode = d[P_FCODE];
    z.boostMin = d[P_BOOST];
    z.betrieb = d[P_BETRIEB];
    return true;
}
