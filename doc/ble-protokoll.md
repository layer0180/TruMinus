# Bluetooth-Protokoll Truma-CYD, Version 1

Das CYD sendet den Zustand der Truma Combi als Bluetooth-LE-Advertisement. Empfänger, etwa das Wohnmobil-Dashboard (espwomomonitoring), lesen nur mit. Es gibt keine Verbindung und keine Steuerung über Bluetooth. So kann niemand in der Nähe die Gasheizung schalten.

Kodieren und Zerlegen stehen in `lib/trumable/src/truma_ble.h` und `truma_ble.cpp`. Die beiden Dateien hängen nur von der C-Standardbibliothek ab. Für espwomomonitoring können sie unverändert nach `lib/protokoll/src` kopiert werden. Tests: `pio test -e pc`.

## Advertisement

| Feld | Inhalt |
|---|---|
| Flags | `0x06` (allgemein auffindbar, kein klassisches Bluetooth) |
| Manufacturer Specific Data (`0xFF`) | Company ID `0xFFFF`, danach 18 Byte Nutzdaten |
| Scan Response | Name `Truma CYD` |

- Gesendet wird etwa alle 0,5 s, nicht verbindbar.
- Der Inhalt wird aktualisiert, sobald sich ein Wert ändert, frühestens nach 0,5 s und spätestens alle 5 s.
- Die Company ID `0xFFFF` ist von der Bluetooth SIG für Tests und eigene Zwecke reserviert. Erkannt wird das Paket deshalb zusätzlich an der Kennung `TC` und der Version.

## Nutzdaten (nach der Company ID, Little Endian)

| Byte | Typ | Inhalt |
|---|---|---|
| 0–1 | ASCII | Kennung `T` `C` |
| 2 | uint8 | Version, derzeit `1` |
| 3 | uint8 | Zähler, steigt bei jedem geänderten Inhalt (Überlauf nach 255) |
| 4 | Bits | siehe unten |
| 5 | Bits | Bit 0: 230 V vorhanden (Rohwert), übrige Bits 0 |
| 6–7 | int16 | Raumtemperatur in 0,1 °C, `0x8000` = unbekannt |
| 8–9 | int16 | Wassertemperatur in 0,1 °C, `0x8000` = unbekannt |
| 10 | uint8 | Wunschtemperatur Raum in 0,5 °C (z. B. 43 = 21,5 °C), `0xFF` = unbekannt |
| 11 | uint8 | Boiler: 0 aus, 1 Eco (40 °C), 2 Heiß (60 °C), 3 Boost |
| 12 | int8 | Lüfter: -2 hoch, -1 eco, 0 aus, 1–10 Lüftungsstufe ohne Heizung |
| 13 | uint8 | Bordspannung an der Combi in 0,1 V, `0xFF` = unbekannt |
| 14 | uint8 | Fehlerklasse: 0 keiner, 1/2 Warnung, 10/20/30 Fehler, 40 gesperrt |
| 15 | uint8 | Fehlercode, 0 = keiner |
| 16 | uint8 | Verbleibende Minuten Warmwasser-Boost, 0 = aus |
| 17 | uint8 | Betriebszustand: 0 kein TIN, 1 bereit, 2 an, 3 fährt herunter, 4 startet, `0xFF` unbekannt |

Byte 4:

| Bit | Bedeutung |
|---|---|
| 0 | LIN-Verbindung zur Combi in Ordnung. Ist es 0, sind die Messwerte nicht aktuell. |
| 1 | Heizung eingeschaltet (Einstellung) |
| 2 | Brenner heizt den Raum |
| 3 | Brenner heizt das Wasser |
| 4 | Störung gemeldet |
| 5 | Fehler-Reset läuft |
| 6 | Fenster: Rohwert der Combi, laut TruMinus 1 = geschlossen |
| 7 | Frostschutz: Rohwert der Combi, laut TruMinus 1 = in Ordnung |

Bei der Combi Gas liest die Firmware die Fehlerinformation nicht aus (nur Bit 4). Fehlerklasse und Fehlercode sind dort 0.

## Beispiel

Heizung an, 21,5 °C gewünscht, Raum 19,3 °C, Wasser 54,7 °C, Boiler Heiß, Lüfter eco, 12,8 V, Brenner heizt den Raum, Combi an, Zähler 7:

```
FF FF  54 43 01 07  C7 00  C1 00  23 02  2B 02 FF 80  00 00 00 02
```

Dieselbe Bytefolge prüft `test/test_ble` (ohne die Company ID).

## Hinweise für den Empfänger

- Gerät am besten über die MAC-Adresse zuordnen, wie die anderen Geräte im Dashboard.
- Kommt 30 s lang kein Paket, gilt das CYD als nicht erreichbar.
- Ist Bit 0 in Byte 4 gleich 0, ist das CYD erreichbar, hat aber keine Verbindung zur Combi.
- Neuere Versionen dürfen hinten Bytes anhängen. Ein Empfänger für Version 1 liest dann die ersten 18 Byte und ignoriert den Rest. Ändert sich die Bedeutung vorhandener Bytes, steigt die Versionsnummer.
