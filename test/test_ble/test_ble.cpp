// Tests des Bluetooth-Formats am PC: pio test -e pc
#include <math.h>
#include <string.h>
#include <unity.h>

#include "truma_ble.h"

void setUp() {}
void tearDown() {}

static TrumaZustand beispiel()
{
    TrumaZustand z;
    memset(&z, 0, sizeof(z));
    z.linOk = true;
    z.heizungAn = true;
    z.raumSoll = 21.5f;
    z.boiler = BOILER_HEISS;
    z.luefter = LUEFTER_ECO;
    z.raumTemp = 19.3f;
    z.wasserTemp = 54.7f;
    z.spannung = 12.8f;
    z.brennerRaum = true;
    z.brennerWasser = false;
    z.fensterZu = true;
    z.frostschutzOk = true;
    z.boostMin = 0;
    z.betrieb = BETRIEB_AN;
    return z;
}

static void hin_und_zurueck()
{
    TrumaZustand z = beispiel();
    uint8_t p[TRUMA_BLE_LAENGE];
    trumaBleKodieren(z, 42, p);
    TrumaZustand r;
    uint8_t zaehler = 0;
    TEST_ASSERT_TRUE(trumaBleZerlegen(p, sizeof(p), r, &zaehler));
    TEST_ASSERT_EQUAL_UINT8(42, zaehler);
    TEST_ASSERT_TRUE(r.linOk);
    TEST_ASSERT_TRUE(r.heizungAn);
    TEST_ASSERT_TRUE(r.brennerRaum);
    TEST_ASSERT_FALSE(r.brennerWasser);
    TEST_ASSERT_FALSE(r.stoerung);
    TEST_ASSERT_TRUE(r.fensterZu);
    TEST_ASSERT_TRUE(r.frostschutzOk);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 21.5f, r.raumSoll);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 19.3f, r.raumTemp);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 54.7f, r.wasserTemp);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 12.8f, r.spannung);
    TEST_ASSERT_EQUAL_UINT8(BOILER_HEISS, r.boiler);
    TEST_ASSERT_EQUAL_INT8(LUEFTER_ECO, r.luefter);
    TEST_ASSERT_EQUAL_UINT8(BETRIEB_AN, r.betrieb);
}

// Feste Bytefolge: schützt das Format vor versehentlichen Änderungen,
// denn der Empfänger (Wohnmobil-Dashboard) wird getrennt gebaut.
static void feste_bytes()
{
    TrumaZustand z = beispiel();
    uint8_t p[TRUMA_BLE_LAENGE];
    trumaBleKodieren(z, 7, p);
    const uint8_t erwartet[TRUMA_BLE_LAENGE] = {
        'T', 'C', 1, 7,  // Kennung, Version, Zähler
        0xC7, 0x00,     // Bits: LIN ok, Heizung an, Brenner Raum, Fenster zu, Frostschutz ok
        0xC1, 0x00,      // 19,3 °C = 193
        0x23, 0x02,      // 54,7 °C = 547
        43,              // Soll 21,5 °C
        BOILER_HEISS, 0xFF,  // Lüfter eco = -1
        128,             // 12,8 V
        0, 0, 0, BETRIEB_AN};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(erwartet, p, TRUMA_BLE_LAENGE);
}

static void fehlende_werte()
{
    TrumaZustand z = beispiel();
    z.raumTemp = NAN;
    z.wasserTemp = NAN;
    z.spannung = NAN;
    z.raumSoll = NAN;
    uint8_t p[TRUMA_BLE_LAENGE];
    trumaBleKodieren(z, 0, p);
    TrumaZustand r;
    TEST_ASSERT_TRUE(trumaBleZerlegen(p, sizeof(p), r));
    TEST_ASSERT_TRUE(isnan(r.raumTemp));
    TEST_ASSERT_TRUE(isnan(r.wasserTemp));
    TEST_ASSERT_TRUE(isnan(r.spannung));
    TEST_ASSERT_TRUE(isnan(r.raumSoll));
}

static void negative_temperatur()
{
    TrumaZustand z = beispiel();
    z.raumTemp = -12.4f;
    uint8_t p[TRUMA_BLE_LAENGE];
    trumaBleKodieren(z, 0, p);
    TrumaZustand r;
    TEST_ASSERT_TRUE(trumaBleZerlegen(p, sizeof(p), r));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, -12.4f, r.raumTemp);
}

static void fremde_pakete()
{
    TrumaZustand z = beispiel();
    uint8_t p[TRUMA_BLE_LAENGE + 4] = {0};
    trumaBleKodieren(z, 0, p);
    TrumaZustand r;
    TEST_ASSERT_FALSE(trumaBleZerlegen(p, TRUMA_BLE_LAENGE - 1, r));  // zu kurz
    TEST_ASSERT_TRUE(trumaBleZerlegen(p, sizeof(p), r));              // länger ist erlaubt
    p[2] = 2;
    TEST_ASSERT_FALSE(trumaBleZerlegen(p, sizeof(p), r));  // andere Version
    p[2] = 1;
    p[0] = 'X';
    TEST_ASSERT_FALSE(trumaBleZerlegen(p, sizeof(p), r));  // andere Kennung
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(hin_und_zurueck);
    RUN_TEST(feste_bytes);
    RUN_TEST(fehlende_werte);
    RUN_TEST(negative_temperatur);
    RUN_TEST(fremde_pakete);
    return UNITY_END();
}
