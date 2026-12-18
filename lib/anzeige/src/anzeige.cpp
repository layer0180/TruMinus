#include "anzeige.h"

#include <initializer_list>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "stil.h"

// Aufteilung des Bildschirms
static const int BREITE = 320;
static const int LEISTE_H = 28;          // Statusleiste oben
static const int REITER_H = 44;          // Seitenwahl unten
static const int SEITE_Y = LEISTE_H;
static const int SEITE_H = 240 - LEISTE_H - REITER_H;
static const int RAND = 6;

// Eine Bedienung gilt so lange als eingestellt, bis die Steuerung sie bestätigt hat.
static const uint32_t VORLAUF_MS = 2500;

static AnzeigeBefehl befehl_ = nullptr;
static TrumaZustand z_;
static AnzeigeExtras e_;
static uint32_t jetzt_ = 0;
static bool hatZustand_ = false;

// Eigene Eingaben, bis die Steuerung sie zurückmeldet
template <typename T> struct Vorlauf {
    T wert;
    uint32_t bis = 0;
    bool aktiv() const { return bis != 0 && (int32_t)(bis - jetzt_) > 0; }
    void setzen(T w) { wert = w, bis = jetzt_ + VORLAUF_MS; if (bis == 0) bis = 1; }
    T oder(T sonst) const { return aktiv() ? wert : sonst; }
};
static Vorlauf<bool> heizungV;
static Vorlauf<float> sollV;
static Vorlauf<uint8_t> boilerV;
static Vorlauf<int8_t> luefterV;

static void aktualisieren();

// ---------------------------------------------------------------------------
// Texte

static void tempText(char *p, size_t n, float t, bool grad = true)
{
    if (isnan(t)) {
        snprintf(p, n, "\xE2\x80\x93");  // –
        return;
    }
    snprintf(p, n, grad ? "%.1f\xC2\xB0" : "%.1f", t);
    for (char *c = p; *c; c++)
        if (*c == '.') *c = ',';
}

static const char *betriebText(uint8_t b)
{
    switch (b) {
    case BETRIEB_KEIN_TIN: return "keine Verbindung";
    case BETRIEB_BEREIT: return "bereit";
    case BETRIEB_AN: return "in Betrieb";
    case BETRIEB_FAEHRT_HERUNTER: return "fährt herunter";
    case BETRIEB_STARTET: return "startet";
    }
    return "\xE2\x80\x93";
}

// ---------------------------------------------------------------------------
// Statusleiste und Seitenwahl

static lv_obj_t *statusSymbol, *statusText, *wlanSymbol;
static lv_obj_t *seiten[SEITEN];
static lv_obj_t *reiter[SEITEN], *reiterText[SEITEN], *reiterStrich[SEITEN];
static AnzeigeSeite aktiv_ = SEITE_HEIZUNG;

static void reiterGetippt(lv_event_t *e)
{
    anzeigeSeite((AnzeigeSeite)(intptr_t)lv_event_get_user_data(e));
}

void anzeigeSeite(AnzeigeSeite s)
{
    aktiv_ = s;
    for (int i = 0; i < SEITEN; i++) {
        sichtbar(seiten[i], i == s);
        farbe(reiterText[i], i == s ? TEXT : TEXT_LEISE);
        sichtbar(reiterStrich[i], i == s);
    }
}

static void leisteAufbauen(lv_obj_t *bs)
{
    lv_obj_t *l = label(bs, &schrift_18, TEXT);
    lv_label_set_text(l, "Truma Combi");
    lv_obj_set_pos(l, RAND + 2, 4);

    wlanSymbol = label(bs, &schrift_14, TEXT_LEISE);
    lv_label_set_text(wlanSymbol, SYM_WLAN);
    lv_obj_align(wlanSymbol, LV_ALIGN_TOP_RIGHT, -RAND - 2, 6);

    statusText = label(bs, &schrift_14, TEXT_LEISE);
    lv_obj_align(statusText, LV_ALIGN_TOP_RIGHT, -30, 6);
    statusSymbol = label(bs, &schrift_14, TEXT_LEISE);
    lv_obj_align_to(statusSymbol, statusText, LV_ALIGN_OUT_LEFT_MID, -4, 0);

    static const char *NAMEN[SEITEN] = {SYM_FLAMME " Heizung", SYM_TROPFEN " Wasser", SYM_WIND " Lüfter",
                                        SYM_INFO " Info"};
    int b = BREITE / SEITEN;
    lv_obj_t *unten = flaeche(bs, 0, 240 - REITER_H, BREITE, REITER_H, KACHEL);
    for (int i = 0; i < SEITEN; i++) {
        reiter[i] = flaeche(unten, i * b, 0, b, REITER_H, KACHEL);
        lv_obj_add_flag(reiter[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(reiter[i], lv_color_hex(KACHEL_GEDRUECKT), LV_STATE_PRESSED);
        lv_obj_add_event_cb(reiter[i], reiterGetippt, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        reiterText[i] = label(reiter[i], &schrift_14, TEXT_LEISE);
        lv_label_set_text(reiterText[i], NAMEN[i]);
        lv_obj_center(reiterText[i]);
        reiterStrich[i] = flaeche(reiter[i], 12, 0, b - 24, 3, GRUEN);
    }
}

// Kachel mit kleiner Überschrift
static lv_obj_t *kachel(lv_obj_t *eltern, int x, int y, int b, int h, const char *titel, lv_obj_t **titelAus = nullptr)
{
    lv_obj_t *k = flaeche(eltern, x, y, b, h, KACHEL);
    lv_obj_set_style_radius(k, 12, 0);
    lv_obj_t *t = label(k, &schrift_14, TEXT_LEISE);
    lv_label_set_text(t, titel);
    lv_obj_set_pos(t, 10, 6);
    if (titelAus) *titelAus = t;
    return k;
}

// Große Temperatur mittig in einer Kachel
static lv_obj_t *grosseZahl(lv_obj_t *k, int breite)
{
    lv_obj_t *l = label(k, &schrift_56, TEXT);
    lv_obj_set_width(l, breite);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_align(l, LV_ALIGN_CENTER, 0, -4);
    return l;
}

static lv_obj_t *fussZeile(lv_obj_t *k, int breite)
{
    lv_obj_t *l = label(k, &schrift_14, TEXT_LEISE);
    lv_obj_set_width(l, breite - 16);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_align(l, LV_ALIGN_BOTTOM_MID, 0, -8);
    return l;
}

static void senden(const char *thema, const char *wert)
{
    if (befehl_) befehl_(thema, wert);
}

// ---------------------------------------------------------------------------
// Seite Heizung

static lv_obj_t *hRaum, *hBrenner, *hSoll, *hSollTitel, *hEinAus, *hEinAusText, *hMinus, *hPlus;

static float sollJetzt() { return sollV.oder(z_.raumSoll); }
static bool heizungJetzt() { return heizungV.oder(z_.heizungAn); }

static void sollGetippt(lv_event_t *e)
{
    int richtung = (int)(intptr_t)lv_event_get_user_data(e);
    float s = sollJetzt();
    if (isnan(s)) s = 20.0f;
    s += richtung * 0.5f;
    if (s < 5.0f) s = 5.0f;
    if (s > 30.0f) s = 30.0f;
    sollV.setzen(s);
    char t[12];
    snprintf(t, sizeof(t), "%.1f", s);
    // Die Heizung bleibt dabei aus, wenn sie aus ist: Den Brenner schaltet nur der Knopf ein.
    senden("temp", t);
    aktualisieren();
}

static void heizungGetippt(lv_event_t *)
{
    bool an = !heizungJetzt();
    heizungV.setzen(an);
    senden("heating", an ? "1" : "0");
    aktualisieren();
}

static void heizungAufbauen(lv_obj_t *s)
{
    int lb = 140, rx = RAND + lb + RAND, rb = BREITE - rx - RAND, h = SEITE_H - 2 * RAND;
    lv_obj_t *k = kachel(s, RAND, RAND, lb, h, SYM_HAUS " Innen");
    hRaum = grosseZahl(k, lb);
    hBrenner = fussZeile(k, lb);

    lv_obj_t *soll = kachel(s, rx, RAND, rb, 80, "Wunschtemperatur", &hSollTitel);
    hMinus = knopf(soll, 6, 30, 40, 44, sollGetippt, (void *)(intptr_t)-1);
    lv_obj_set_style_bg_color(hMinus, lv_color_hex(KACHEL_GEDRUECKT), 0);
    lv_obj_t *l = label(hMinus, &schrift_26, TEXT);
    lv_label_set_text(l, SYM_MINUS);
    lv_obj_center(l);
    hPlus = knopf(soll, rb - 46, 30, 40, 44, sollGetippt, (void *)(intptr_t)1);
    lv_obj_set_style_bg_color(hPlus, lv_color_hex(KACHEL_GEDRUECKT), 0);
    l = label(hPlus, &schrift_26, TEXT);
    lv_label_set_text(l, SYM_PLUS);
    lv_obj_center(l);
    hSoll = label(soll, &schrift_26, TEXT);
    lv_obj_set_width(hSoll, rb - 92);
    lv_obj_set_style_text_align(hSoll, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(hSoll, LV_ALIGN_TOP_MID, 0, 38);

    hEinAusText = knopfText(s, rx, RAND + 86, rb, h - 86, &schrift_18, "", heizungGetippt, nullptr, &hEinAus);
}

static void heizungZeigen()
{
    char t[24];
    bool an = heizungJetzt();
    tempText(t, sizeof(t), z_.linOk ? z_.raumTemp : NAN);
    text(hRaum, t);
    farbe(hRaum, z_.linOk && !isnan(z_.raumTemp) ? TEXT : TEXT_ALT);

    if (!z_.linOk) {
        text(hBrenner, "keine Daten");
        farbe(hBrenner, TEXT_ALT);
    } else if (z_.brennerRaum) {
        text(hBrenner, SYM_FLAMME " Brenner heizt");
        farbe(hBrenner, ORANGE);
    } else {
        text(hBrenner, an ? "Temperatur erreicht" : "Heizung aus");
        farbe(hBrenner, TEXT_LEISE);
    }

    tempText(t, sizeof(t), sollJetzt());
    text(hSoll, t);
    farbe(hSoll, an ? TEXT : TEXT_LEISE);

    text(hEinAusText, an ? SYM_EINAUS "  Heizung an" : SYM_EINAUS "  Heizung aus");
    farbe(hEinAusText, an ? GRUEN : TEXT);
    hintergrund(hEinAus, an ? KACHEL_AKTIV : KACHEL);
    rahmen(hEinAus, GRUEN, an ? 2 : 0);
}

// ---------------------------------------------------------------------------
// Seite Wasser

static const char *BOILER_THEMA[4] = {"off", "eco", "high", "boost"};
static const char *BOILER_NAME[4] = {"Aus", "Eco\n40 \xC2\xB0" "C", "Heiß\n60 \xC2\xB0" "C", "Boost\n60 \xC2\xB0" "C"};
static lv_obj_t *wWasser, *wFuss, *wKnopf[4], *wText[4];

static uint8_t boilerJetzt() { return boilerV.oder(z_.boiler); }

static void boilerGetippt(lv_event_t *e)
{
    uint8_t b = (uint8_t)(intptr_t)lv_event_get_user_data(e);
    boilerV.setzen(b);
    senden("boiler", BOILER_THEMA[b]);
    aktualisieren();
}

static void wasserAufbauen(lv_obj_t *s)
{
    int lb = 140, rx = RAND + lb + RAND, rb = BREITE - rx - RAND, h = SEITE_H - 2 * RAND;
    lv_obj_t *k = kachel(s, RAND, RAND, lb, h, SYM_TROPFEN " Wasser");
    wWasser = grosseZahl(k, lb);
    wFuss = fussZeile(k, lb);
    int kb = (rb - RAND) / 2, kh = (h - RAND) / 2;
    for (int i = 0; i < 4; i++) {
        int x = rx + (i % 2) * (kb + RAND), y = RAND + (i / 2) * (kh + RAND);
        wText[i] = knopfText(s, x, y, kb, kh, &schrift_18, BOILER_NAME[i], boilerGetippt, (void *)(intptr_t)i, &wKnopf[i]);
    }
}

static void wasserZeigen()
{
    char t[40];
    uint8_t b = boilerJetzt();
    tempText(t, sizeof(t), z_.linOk ? z_.wasserTemp : NAN);
    text(wWasser, t);
    farbe(wWasser, z_.linOk && !isnan(z_.wasserTemp) ? TEXT : TEXT_ALT);

    if (!z_.linOk) {
        text(wFuss, "keine Daten");
        farbe(wFuss, TEXT_ALT);
    } else if (b == BOILER_BOOST && z_.boostMin > 0) {
        snprintf(t, sizeof(t), SYM_BLITZ " Boost: %u min", z_.boostMin);
        text(wFuss, t);
        farbe(wFuss, GELB);
    } else if (z_.brennerWasser) {
        text(wFuss, SYM_FLAMME " Brenner heizt");
        farbe(wFuss, ORANGE);
    } else {
        text(wFuss, b == BOILER_AUS ? "Boiler aus" : "Temperatur erreicht");
        farbe(wFuss, TEXT_LEISE);
    }
    for (int i = 0; i < 4; i++) {
        bool gewaehlt = i == b;
        hintergrund(wKnopf[i], gewaehlt ? KACHEL_AKTIV : KACHEL);
        rahmen(wKnopf[i], GRUEN, gewaehlt ? 2 : 0);
        farbe(wText[i], gewaehlt ? GRUEN : TEXT);
    }
}

// ---------------------------------------------------------------------------
// Seite Lüfter

static lv_obj_t *lEco, *lEcoText, *lHoch, *lHochText, *lHinweis1, *lHinweis2;
static lv_obj_t *lAus, *lAusText, *lMinus, *lMinusText, *lPlus, *lPlusText, *lStufe;

static int8_t luefterJetzt() { return luefterV.oder(z_.luefter); }

static void luefterSetzen(int8_t l)
{
    luefterV.setzen(l);
    char t[8];
    if (l == LUEFTER_ECO) strcpy(t, "eco");
    else if (l == LUEFTER_HOCH) strcpy(t, "high");
    else if (l == LUEFTER_AUS) strcpy(t, "off");
    else snprintf(t, sizeof(t), "%d", l);
    senden("fan", t);
    aktualisieren();
}

static void luefterHeizungGetippt(lv_event_t *e)
{
    if (!heizungJetzt()) return;
    luefterSetzen((int8_t)(intptr_t)lv_event_get_user_data(e));
}

static void lueftenGetippt(lv_event_t *e)
{
    if (heizungJetzt()) return;  // Lüften geht nur ohne Heizung
    int r = (int)(intptr_t)lv_event_get_user_data(e);
    int8_t l = luefterJetzt();
    if (l < 0) l = 0;
    if (r == 0) l = 0;
    else l += r;
    if (l < 0) l = 0;
    if (l > 10) l = 10;
    luefterSetzen(l);
}

static void luefterAufbauen(lv_obj_t *s)
{
    int b = BREITE - 2 * RAND;
    lv_obj_t *k1 = kachel(s, RAND, RAND, b, 76, SYM_FLAMME " Umluft beim Heizen", &lHinweis1);
    int kb = (b - 3 * RAND) / 2;
    lEcoText = knopfText(k1, RAND, 28, kb, 42, &schrift_18, "Eco (leise)", luefterHeizungGetippt,
                         (void *)(intptr_t)LUEFTER_ECO, &lEco);
    lHochText = knopfText(k1, 2 * RAND + kb, 28, kb, 42, &schrift_18, "Hoch (schnell)", luefterHeizungGetippt,
                          (void *)(intptr_t)LUEFTER_HOCH, &lHoch);
    lv_obj_set_style_bg_color(lEco, lv_color_hex(KACHEL_GEDRUECKT), 0);
    lv_obj_set_style_bg_color(lHoch, lv_color_hex(KACHEL_GEDRUECKT), 0);

    int y2 = RAND + 76 + RAND, h2 = SEITE_H - y2 - RAND;
    lv_obj_t *k2 = kachel(s, RAND, y2, b, h2, SYM_WIND " Lüften ohne Heizung", &lHinweis2);
    lAusText = knopfText(k2, RAND, 28, 64, 42, &schrift_18, "Aus", lueftenGetippt, (void *)(intptr_t)0, &lAus);
    lMinusText = knopfText(k2, b - RAND - 44 - 120 - 44, 28, 44, 42, &schrift_26, SYM_MINUS, lueftenGetippt,
                           (void *)(intptr_t)-1, &lMinus);
    lPlusText = knopfText(k2, b - RAND - 44, 28, 44, 42, &schrift_26, SYM_PLUS, lueftenGetippt, (void *)(intptr_t)1,
                          &lPlus);
    for (lv_obj_t *o : {lAus, lMinus, lPlus}) lv_obj_set_style_bg_color(o, lv_color_hex(KACHEL_GEDRUECKT), 0);
    lStufe = label(k2, &schrift_18, TEXT);
    lv_obj_set_width(lStufe, 120);
    lv_obj_set_style_text_align(lStufe, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(lStufe, b - RAND - 44 - 120, 38);
}

static void wahl(lv_obj_t *k, lv_obj_t *t, bool gewaehlt, bool moeglich)
{
    hintergrund(k, gewaehlt ? KACHEL_AKTIV : KACHEL_GEDRUECKT);
    rahmen(k, GRUEN, gewaehlt ? 2 : 0);
    farbe(t, !moeglich ? TEXT_ALT : gewaehlt ? GRUEN : TEXT);
}

static void luefterZeigen()
{
    bool heizung = heizungJetzt();
    int8_t l = luefterJetzt();
    wahl(lEco, lEcoText, heizung && l != LUEFTER_HOCH, heizung);
    wahl(lHoch, lHochText, heizung && l == LUEFTER_HOCH, heizung);
    farbe(lHinweis1, heizung ? TEXT_LEISE : TEXT_ALT);

    bool lueften = !heizung;
    int stufe = lueften && l > 0 ? l : 0;
    wahl(lAus, lAusText, lueften && stufe == 0, lueften);
    wahl(lMinus, lMinusText, false, lueften && stufe > 0);
    wahl(lPlus, lPlusText, false, lueften && stufe < 10);
    char t[24];
    if (!lueften) strcpy(t, "\xE2\x80\x93");
    else if (stufe == 0) strcpy(t, "aus");
    else snprintf(t, sizeof(t), "Stufe %d", stufe);
    text(lStufe, t);
    farbe(lStufe, !lueften ? TEXT_ALT : stufe ? GRUEN : TEXT_LEISE);
    farbe(lHinweis2, lueften ? TEXT_LEISE : TEXT_ALT);
}

// ---------------------------------------------------------------------------
// Seite Info

static const int INFO_ZEILEN = 6;
static lv_obj_t *iWert[INFO_ZEILEN];
static lv_obj_t *iCombiName;  // Beschriftung der ersten Zeile, zeigt den erkannten Typ
static lv_obj_t *iStoerung, *iReset, *iResetText;

static void resetGetippt(lv_event_t *)
{
    if (z_.resetLaeuft || !z_.linOk) return;
    senden("error_reset", "1");
}

static void infoAufbauen(lv_obj_t *s)
{
    static const char *NAMEN[INFO_ZEILEN] = {"Combi", "Bordspannung", "Fenster", "Frostschutz", "WLAN \xC2\xB7 MQTT",
                                             "Bluetooth"};
    int b = BREITE - 2 * RAND, zh = 19;
    lv_obj_t *k = kachel(s, RAND, RAND, b, INFO_ZEILEN * zh + 10, "");
    for (int i = 0; i < INFO_ZEILEN; i++) {
        lv_obj_t *n = label(k, &schrift_14, TEXT_LEISE);
        lv_label_set_text(n, NAMEN[i]);
        lv_obj_set_pos(n, 10, 5 + i * zh);
        if (i == 0) iCombiName = n;
        iWert[i] = label(k, &schrift_14, TEXT);
        lv_obj_set_width(iWert[i], b - 130);
        lv_obj_set_style_text_align(iWert[i], LV_TEXT_ALIGN_RIGHT, 0);
        lv_label_set_long_mode(iWert[i], LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_pos(iWert[i], 120, 5 + i * zh);
    }
    int y = RAND + INFO_ZEILEN * zh + 10 + RAND, h = SEITE_H - y - RAND;
    lv_obj_t *f = flaeche(s, RAND, y, b, h, KACHEL);
    lv_obj_set_style_radius(f, 12, 0);
    iStoerung = label(f, &schrift_14, TEXT);
    lv_obj_set_width(iStoerung, b - 140);
    lv_label_set_long_mode(iStoerung, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_align(iStoerung, LV_ALIGN_LEFT_MID, 10, 0);
    iResetText = knopfText(f, b - 124, (h - 30) / 2, 118, 30, &schrift_14, SYM_KREISEL " Zurücksetzen", resetGetippt,
                           nullptr, &iReset);
    lv_obj_set_style_bg_color(iReset, lv_color_hex(KACHEL_GEDRUECKT), 0);
}

static void infoZeigen()
{
    char t[64];
    bool ok = z_.linOk;
    switch (e_.heizung) {
    case HEIZUNG_COMBI_GAS: text(iCombiName, "Combi Gas"); break;
    case HEIZUNG_COMBI_D: text(iCombiName, "Combi D"); break;
    case HEIZUNG_COMBI_ALT: text(iCombiName, "Combi (alt)"); break;
    default: text(iCombiName, "Combi"); break;
    }
    if (e_.heizung == HEIZUNG_COMBI_ALT) {
        // antwortet, spricht aber das ältere Protokoll (Frames 0x20..0x22)
        text(iWert[0], "Protokoll fehlt");
        farbe(iWert[0], GELB);
    } else if (!ok && e_.heizung == HEIZUNG_SUCHE) {
        text(iWert[0], "sucht\xE2\x80\xA6");
        farbe(iWert[0], TEXT_LEISE);
    } else {
        text(iWert[0], ok ? betriebText(z_.betrieb) : "keine Verbindung");
        farbe(iWert[0], ok ? TEXT : ROT);
    }

    if (ok && !isnan(z_.spannung)) {
        snprintf(t, sizeof(t), "%.1f V", z_.spannung);
        for (char *c = t; *c; c++)
            if (*c == '.') *c = ',';
    } else {
        strcpy(t, "\xE2\x80\x93");
    }
    text(iWert[1], t);
    farbe(iWert[1], !ok ? TEXT_ALT : (!isnan(z_.spannung) && z_.spannung < 11.0f) ? GELB : TEXT);

    text(iWert[2], !ok ? "\xE2\x80\x93" : z_.fensterZu ? "zu" : "offen");
    farbe(iWert[2], !ok ? TEXT_ALT : z_.fensterZu ? TEXT : GELB);
    text(iWert[3], !ok ? "\xE2\x80\x93" : z_.frostschutzOk ? "in Ordnung" : SYM_FROST " Warnung");
    farbe(iWert[3], !ok ? TEXT_ALT : z_.frostschutzOk ? TEXT : GELB);

    if (e_.wlan && e_.ip && e_.ip[0])
        snprintf(t, sizeof(t), "%s \xC2\xB7 %s", e_.ip, e_.mqtt ? "verbunden" : "getrennt");
    else
        snprintf(t, sizeof(t), "kein WLAN");
    text(iWert[4], t);
    farbe(iWert[4], e_.wlan ? TEXT : TEXT_LEISE);
    text(iWert[5], e_.bluetooth ? "sendet" : "aus");
    farbe(iWert[5], e_.bluetooth ? TEXT : TEXT_LEISE);

    bool stoerung = ok && (z_.stoerung || z_.fehlerKlasse != 0);
    if (z_.resetLaeuft) {
        text(iStoerung, SYM_KREISEL " Fehler wird zurückgesetzt, bitte warten");
        farbe(iStoerung, GELB);
    } else if (!ok) {
        text(iStoerung, "Keine Daten von der Combi");
        farbe(iStoerung, TEXT_ALT);
    } else if (stoerung) {
        if (z_.fehlerKlasse || z_.fehlerCode)
            snprintf(t, sizeof(t), SYM_WARNUNG " Störung %u (Klasse %u)", z_.fehlerCode, z_.fehlerKlasse);
        else
            snprintf(t, sizeof(t), SYM_WARNUNG " Störung gemeldet");
        text(iStoerung, t);
        farbe(iStoerung, ROT);
    } else {
        text(iStoerung, SYM_HAKEN " Keine Störung");
        farbe(iStoerung, GRUEN);
    }
    sichtbar(iReset, stoerung || z_.resetLaeuft);
    farbe(iResetText, z_.resetLaeuft ? TEXT_ALT : TEXT);
}

// ---------------------------------------------------------------------------

static void leisteZeigen()
{
    const char *sym, *t;
    uint32_t f;
    if (!hatZustand_) {
        sym = "", t = "startet", f = TEXT_LEISE;
    } else if (!z_.linOk) {
        sym = SYM_WARNUNG, t = "Keine Verbindung", f = ROT;
    } else if (z_.resetLaeuft) {
        sym = SYM_KREISEL, t = "Reset läuft", f = GELB;
    } else if (z_.stoerung || z_.fehlerKlasse != 0) {
        sym = SYM_WARNUNG, t = "Störung", f = ROT;
    } else {
        sym = SYM_HAKEN, t = "Verbunden", f = GRUEN;
    }
    text(statusText, t);
    farbe(statusText, f);
    text(statusSymbol, sym);
    farbe(statusSymbol, f);
    lv_obj_align(statusText, LV_ALIGN_TOP_RIGHT, -30, 6);
    lv_obj_align_to(statusSymbol, statusText, LV_ALIGN_OUT_LEFT_MID, -4, 0);
    farbe(wlanSymbol, e_.wlan ? TEXT : TEXT_ALT);
}

static void aktualisieren()
{
    leisteZeigen();
    heizungZeigen();
    wasserZeigen();
    luefterZeigen();
    infoZeigen();
}

void anzeigeAufbauen(AnzeigeBefehl befehl)
{
    befehl_ = befehl;
    memset(&z_, 0, sizeof(z_));
    z_.raumTemp = z_.wasserTemp = z_.spannung = z_.raumSoll = NAN;
    z_.betrieb = BETRIEB_UNBEKANNT;
    memset(&e_, 0, sizeof(e_));

    lv_obj_t *bs = lv_screen_active();
    lv_obj_clean(bs);
    lv_obj_set_style_bg_color(bs, lv_color_hex(HINTERGRUND), 0);
    lv_obj_set_style_bg_opa(bs, LV_OPA_COVER, 0);
    lv_obj_remove_flag(bs, LV_OBJ_FLAG_SCROLLABLE);
    leisteAufbauen(bs);
    for (int i = 0; i < SEITEN; i++) seiten[i] = flaeche(bs, 0, SEITE_Y, BREITE, SEITE_H, HINTERGRUND);
    heizungAufbauen(seiten[SEITE_HEIZUNG]);
    wasserAufbauen(seiten[SEITE_WASSER]);
    luefterAufbauen(seiten[SEITE_LUEFTER]);
    infoAufbauen(seiten[SEITE_INFO]);
    anzeigeSeite(SEITE_HEIZUNG);
    aktualisieren();
}

void anzeigeAktualisieren(const TrumaZustand &z, const AnzeigeExtras &e, uint32_t jetztMs)
{
    jetzt_ = jetztMs;
    // Eine Eingabe ist bestätigt, sobald die Steuerung den Wert übernommen hat
    if (heizungV.aktiv() && heizungV.wert == z.heizungAn) heizungV.bis = 0;
    if (sollV.aktiv() && fabsf(sollV.wert - z.raumSoll) < 0.01f) sollV.bis = 0;
    if (boilerV.aktiv() && boilerV.wert == z.boiler) boilerV.bis = 0;
    if (luefterV.aktiv() && luefterV.wert == z.luefter) luefterV.bis = 0;
    z_ = z;
    e_ = e;
    hatZustand_ = true;
    aktualisieren();
}
