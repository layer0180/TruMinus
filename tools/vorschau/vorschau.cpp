// Rendert die Oberfläche am PC in verschiedenen Zuständen als Bilddateien (.ppm).
// Aufruf über tools/vorschau.py, das die Bilder in PNG umwandelt.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>

#include "anzeige.h"
#include "lvgl.h"

static const int B = 320, H = 240;
static uint16_t puffer[B * H];
static std::string ziel;
static uint32_t zeit = 1000;

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    uint16_t *p = (uint16_t *)px;
    for (int y = a->y1; y <= a->y2; y++)
        for (int x = a->x1; x <= a->x2; x++) puffer[y * B + x] = *p++;
    lv_display_flush_ready(d);
}

static uint32_t tick() { return zeit; }

static void speichern(const char *name)
{
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    FILE *f = fopen((ziel + "/" + name + ".ppm").c_str(), "wb");
    if (!f) return;
    fprintf(f, "P6 %d %d 255\n", B, H);
    for (uint16_t p : puffer) {
        uint8_t rgb[3] = {(uint8_t)((p >> 11) * 255 / 31), (uint8_t)((p >> 5 & 63) * 255 / 63),
                          (uint8_t)((p & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    printf("%s\n", name);
}

static void befehl(const char *thema, const char *wert) { printf("  Befehl %s = %s\n", thema, wert); }

static TrumaZustand normal()
{
    TrumaZustand z;
    memset(&z, 0, sizeof(z));
    z.linOk = true;
    z.heizungAn = true;
    z.raumSoll = 21.5f;
    z.boiler = BOILER_ECO;
    z.luefter = LUEFTER_ECO;
    z.raumTemp = 19.3f;
    z.wasserTemp = 38.6f;
    z.spannung = 12.8f;
    z.brennerRaum = true;
    z.fensterZu = true;
    z.frostschutzOk = true;
    z.betrieb = BETRIEB_AN;
    return z;
}

static void zeigen(const TrumaZustand &z, const AnzeigeExtras &e, AnzeigeSeite s, const char *name)
{
    zeit += 5000;  // eigene Eingaben sind dann abgelaufen
    anzeigeAktualisieren(z, e, zeit);
    anzeigeSeite(s);
    speichern(name);
}

int main(int argc, char **argv)
{
    ziel = argc > 1 ? argv[1] : ".";
    lv_init();
    lv_tick_set_cb(tick);
    lv_display_t *d = lv_display_create(B, H);
    static uint16_t zeichnen[B * H];
    lv_display_set_buffers(d, zeichnen, nullptr, sizeof(zeichnen), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(d, flush);
    anzeigeAufbauen(befehl);

    AnzeigeExtras e = {true, true, true, "192.168.0.57", HEIZUNG_COMBI_GAS};
    TrumaZustand z = normal();
    zeigen(z, e, SEITE_HEIZUNG, "1_heizung");
    zeigen(z, e, SEITE_WASSER, "2_wasser");
    zeigen(z, e, SEITE_LUEFTER, "3_luefter");
    zeigen(z, e, SEITE_INFO, "4_info");

    TrumaZustand aus = normal();
    aus.heizungAn = false;
    aus.brennerRaum = false;
    aus.luefter = 4;
    aus.boiler = BOILER_BOOST;
    aus.boostMin = 23;
    aus.brennerWasser = true;
    aus.raumTemp = -12.4f;
    AnzeigeExtras ohneNetz = {false, false, true, "", HEIZUNG_COMBI_GAS};
    zeigen(aus, ohneNetz, SEITE_HEIZUNG, "5_heizung_aus");
    zeigen(aus, ohneNetz, SEITE_WASSER, "6_boost");
    zeigen(aus, ohneNetz, SEITE_LUEFTER, "7_lueften");

    TrumaZustand fehler = normal();
    fehler.stoerung = true;
    fehler.fehlerKlasse = 30;
    fehler.fehlerCode = 17;
    fehler.brennerRaum = false;
    fehler.fensterZu = false;
    fehler.spannung = 10.6f;
    zeigen(fehler, e, SEITE_INFO, "8_stoerung");

    TrumaZustand ohne;
    memset(&ohne, 0, sizeof(ohne));
    ohne.raumSoll = 20.0f;
    ohne.raumTemp = ohne.wasserTemp = ohne.spannung = NAN;
    ohne.betrieb = BETRIEB_UNBEKANNT;
    zeigen(ohne, e, SEITE_HEIZUNG, "9_keine_verbindung");
    AnzeigeExtras suche = {true, true, true, "192.168.0.57", HEIZUNG_SUCHE};
    zeigen(ohne, suche, SEITE_INFO, "10_info_sucht");
    return 0;
}
