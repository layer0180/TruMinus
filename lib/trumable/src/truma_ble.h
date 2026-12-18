// Zustand der Truma Combi als Bluetooth-Advertisement.
//
// Das CYD sendet den Zustand regelmäßig als "Manufacturer Specific Data" (Company ID 0xFFFF).
// Es gibt keine Verbindung und keine Steuerung über Bluetooth: Empfänger wie das
// Wohnmobil-Dashboard lesen nur mit. Aufbau siehe doc/ble-protokoll.md.
//
// Die Datei hängt nur von der C-Standardbibliothek ab und läuft so auf dem ESP32 und am PC.
#pragma once
#include <stddef.h>
#include <stdint.h>

static const uint16_t TRUMA_BLE_COMPANY_ID = 0xFFFF;  // reserviert für Tests und eigene Zwecke
static const uint8_t TRUMA_BLE_KENNUNG_1 = 'T';
static const uint8_t TRUMA_BLE_KENNUNG_2 = 'C';
static const uint8_t TRUMA_BLE_VERSION = 1;
// Länge der Herstellerdaten OHNE die zwei Bytes der Company ID
static const size_t TRUMA_BLE_LAENGE = 18;

enum TrumaBoiler : uint8_t { BOILER_AUS = 0, BOILER_ECO = 1, BOILER_HEISS = 2, BOILER_BOOST = 3 };

// Lüfter wie in TruMinus: -2 hoch, -1 eco, 0 aus, 1 bis 10 Lüften ohne Heizung
static const int8_t LUEFTER_HOCH = -2;
static const int8_t LUEFTER_ECO = -1;
static const int8_t LUEFTER_AUS = 0;

// Zustand des Heizgeräts laut Master-Frame "OnOff"
enum TrumaBetrieb : uint8_t {
    BETRIEB_KEIN_TIN = 0,
    BETRIEB_BEREIT = 1,
    BETRIEB_AN = 2,
    BETRIEB_FAEHRT_HERUNTER = 3,
    BETRIEB_STARTET = 4,
    BETRIEB_UNBEKANNT = 0xFF,
};

// Erkannte Heizung: LIN-Funktionskennung (0x0301 Combi Gas, 0x0310 Combi D,
// 0x0340 älteres Combi-Gas-Protokoll). Wird nur angezeigt, nicht per Bluetooth gesendet.
enum : uint16_t {
    HEIZUNG_SUCHE = 0,            // Erkennung läuft, noch keine Antwort
    HEIZUNG_COMBI_GAS = 0x0301,
    HEIZUNG_COMBI_D = 0x0310,
    HEIZUNG_COMBI_ALT = 0x0340,
    HEIZUNG_UNBEKANNT = 0xFFFF,   // keine Erkennung in diesem Build
};

// Fehlende Messwerte sind NAN.
struct TrumaZustand {
    // Verbindung
    bool linOk;           // Combi antwortet auf dem LIN-Bus
    bool resetLaeuft;     // Fehler-Reset wird gerade ausgeführt
    // Einstellungen
    bool heizungAn;
    float raumSoll;       // °C, 5 bis 30 in 0,5er-Schritten
    uint8_t boiler;       // TrumaBoiler
    int8_t luefter;
    // Messwerte und Meldungen der Combi
    float raumTemp;       // °C
    float wasserTemp;     // °C
    float spannung;       // V
    bool brennerRaum;     // Brenner heizt den Raum
    bool brennerWasser;   // Brenner heizt das Wasser
    bool stoerung;
    bool fensterZu;       // Rohwert der Combi, laut TruMinus 1 = geschlossen
    bool frostschutzOk;   // Rohwert der Combi, laut TruMinus 1 = in Ordnung
    bool netz230;
    uint8_t fehlerKlasse; // 0 kein Fehler, 1/2 Warnung, 10/20/30 Fehler, 40 gesperrt
    uint8_t fehlerCode;
    uint8_t boostMin;     // verbleibende Minuten Warmwasser-Boost, 0 = aus
    uint8_t betrieb;      // TrumaBetrieb
};

// Schreibt die Herstellerdaten ohne Company ID nach "aus" (mindestens TRUMA_BLE_LAENGE Bytes).
// "zaehler" sollte sich bei jedem neuen Inhalt ändern.
void trumaBleKodieren(const TrumaZustand &z, uint8_t zaehler, uint8_t aus[TRUMA_BLE_LAENGE]);

// Zerlegt Herstellerdaten ohne Company ID. false, wenn es kein Truma-Paket dieser Version ist.
// Längere Pakete späterer Versionen mit gleicher Versionsnummer werden akzeptiert.
bool trumaBleZerlegen(const uint8_t *daten, size_t laenge, TrumaZustand &z, uint8_t *zaehler = nullptr);
