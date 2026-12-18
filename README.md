# TruMinus auf dem Cheap Yellow Display (Truma Combi Gas)

Dieser Fork lässt TruMinus auf einem **Cheap Yellow Display** (ESP32-2432S028R, 2,8 Zoll, Touch) laufen. Das CYD steuert die **Truma Combi Gas** über den TIN-Bus (LIN) und zeigt alles auf einer Touch-Oberfläche an. Zusätzlich sendet es den Zustand per **Bluetooth**, damit das große Wohnmobil-Dashboard (espwomomonitoring) ihn mit anzeigen kann. Über Bluetooth lässt sich nichts schalten.

WLAN, MQTT und Home Assistant funktionieren weiter wie im Original (siehe englischer Teil unten). Ohne WLAN läuft das CYD genauso, nur eben ohne MQTT.

> **Ungetestet:** Die Ansteuerung der Combi Gas ist im Originalprojekt als „in Arbeit, nicht funktionsfähig“ markiert. Diese Firmware wurde nur gebaut, noch nicht an einer Combi geprüft. Erste Inbetriebnahme bitte unter Aufsicht, siehe „Erste Inbetriebnahme“.

> **CP classic:** Die Firmware ersetzt ein CP-plus-Bedienteil und spricht über den TIN-Bus mit der Combi. Combi-Heizungen mit dem Drehknopf-Bedienteil **CP classic** werden analog gesteuert. Ob deine Combi überhaupt einen TIN-Bus-Anschluss hat, musst du vorher prüfen, siehe „Voraussetzung“.

### Oberfläche

| | |
|---|---|
| ![Heizung](vorschau/1_heizung.png) | ![Wasser](vorschau/2_wasser.png) |
| ![Lüfter](vorschau/7_lueften.png) | ![Info mit Störung](vorschau/8_stoerung.png) |

- **Heizung:** Raumtemperatur, Wunschtemperatur mit − und +, Heizung ein/aus. „Brenner heizt“ erscheint, solange die Combi Wärme anfordert.
- **Wasser:** Wassertemperatur und Boiler Aus / Eco 40 °C / Heiß 60 °C / Boost. Boost läuft höchstens 40 Minuten und schaltet dann auf Heiß.
- **Lüfter:** Beim Heizen Eco oder Hoch. Ohne Heizung Lüften in den Stufen 1 bis 10.
- **Info:** Betriebszustand, Bordspannung, Fenster, Frostschutz, WLAN, MQTT, Bluetooth. Bei einer Störung erscheint „Zurücksetzen“.
- Oben rechts steht der Verbindungsstatus: grün „Verbunden“, rot „Keine Verbindung“ oder „Störung“.
- Nach 2 Minuten ohne Berührung wird das Display dunkler, nach 10 Minuten geht es aus. Antippen weckt es, dieser erste Tipp löst nichts aus. Bei einer neuen Störung geht es von selbst an. Die Zeiten stehen in `src/cyd.hpp`.
- Die Wunschtemperatur bleibt nach einem Stromausfall erhalten. Heizung, Boiler und Lüfter starten aus Sicherheitsgründen immer ausgeschaltet.
- Tippt man bei ausgeschalteter Heizung auf − oder +, ändert sich nur die Wunschtemperatur. Den Brenner schaltet nur der Knopf „Heizung“ ein.

### Voraussetzung: TIN-Bus an der Combi

Die Combi braucht einen TIN-Bus-Anschluss (Westernbuchse, wie für das CP plus). Das CP classic ist ein analoges Bedienteil. Ob die Elektronik deiner Combi zusätzlich einen TIN-Bus hat, hängt vom Modell und Baujahr ab. Truma rüstet bei älteren Combi das CP plus nach, das läuft aber über den Truma-Service. Prüfe daher vor dem Kauf weiterer Teile:

1. Hat die Elektronik der Combi eine Buchse mit der Aufschrift **TIN-Bus**?
2. Wenn ja: Steckt dort etwas? Ein CP plus oder eine iNet-Box dürfen nicht gleichzeitig angeschlossen sein, denn es darf nur einen Master auf dem Bus geben.
3. Wenn nein: Ohne TIN-Bus kann diese Firmware die Combi nicht steuern. Dann bitte beim Truma-Service nach der Umrüstung auf CP plus fragen.

### Anschluss

Der LIN-Transceiver kommt an den Stecker **CN1** des CYD (die anderen freien Pins belegt das Display):

| CN1 | Transceiver |
|---|---|
| GND | GND |
| IO27 | RX des Transceivers (TX des ESP32) |
| IO22 | TX des Transceivers (RX des ESP32) |
| 3.3V | Logikversorgung, falls der Transceiver eine braucht |

Den Transceiver selbst verdrahtest du wie im Abschnitt „Hardware requirements“ von [inetbox.py](https://github.com/danielfett/inetbox.py) beschrieben. LIN und INH am Transceiver brücken, weil das CYD Master ist (siehe unten „connection to the combi“). Das CYD bekommt 5 V über USB, zum Beispiel von einem 12-V-USB-Adapter.

Die RGB-LED auf der Rückseite blinkt wie im Original (siehe „led“): grün = alles in Ordnung, rot blinkend = Fehler.

### Firmware aufspielen

1. In VS Code mit PlatformIO diesen Ordner öffnen.
2. `include/wifi_config.h` anlegen, Inhalt siehe Kommentar oben in `src/main.cpp`. Ohne WLAN die Werte einfach leer lassen (`""`).
3. CYD per USB anschließen und `pio run -e cyd -t upload` ausführen oder unten auf den Pfeil (Upload) klicken.
4. Später geht es auch über WLAN: `pio run -e cyd_ota -t upload`.

Zeigt das Display falsche Farben oder bleibt es weiß, hast du eine andere Display-Variante (meist die mit zwei USB-Buchsen). Dann in `platformio.ini` `-DILI9341_2_DRIVER=1` durch `-DST7789_DRIVER=1` ersetzen. Trifft der Touch nicht, die Werte `TOUCH_X_MIN` bis `TOUCH_Y_MAX` in `src/cyd.cpp` anpassen.

### Erste Inbetriebnahme

1. Seriellen Monitor öffnen (`pio device monitor`, 115200 Baud) und mitlesen.
2. Auf der Seite **Info** zeigt die erste Zeile, welche Heizung am Bus antwortet. Dazu fragt das CYD wie ein CP plus die Gerätekennungen ab (`heater found, function id …` im Log):
   - **Combi Gas** (`0301`) oder **Combi D** (`0310`): Ein/Aus und Fehlerabfrage benutzen automatisch diese Kennung.
   - **Combi (alt)** mit „Protokoll fehlt“ (`0340`): Die Heizung spricht ein älteres Protokoll (Frames `0x20` bis `0x22`), das diese Firmware noch nicht kann.
   - Bleibt es bei „sucht…“, antwortet am Bus keine Heizung: Verkabelung prüfen, oder deine Combi hat keinen TIN-Bus.
3. Oben rechts muss nach ein paar Sekunden „Verbunden“ stehen und im Log `read frame 16 ok`. Steht dort „Keine Verbindung“, kommen keine Daten von der Combi: Verkabelung und TIN-Bus prüfen.
4. Zuerst nur den Boiler auf Eco stellen und beobachten, ob die Combi reagiert. Erst dann die Heizung testen.
5. Reagiert die Combi falsch oder gar nicht, sofort am CYD alles ausschalten und das Log aufheben.

Die Kennungen und Frames für die Combi Gas stammen aus Busmitschnitten eines CP plus mit einer Combi 6 (Projekt [WomoLIN](https://github.com/muccc/WomoLIN), Ordner `Trumalogs`). Darin sendet der CP plus den Frame `0x1D` nicht, deshalb ist er hier abgeschaltet. Wer ihn trotzdem probieren will, ergänzt in `platformio.ini` `-DCOMBIGAS_FRAME1D`.

### Bluetooth und Wohnmobil-Dashboard

Das CYD sendet etwa zweimal pro Sekunde ein Bluetooth-Advertisement mit allen Werten. Aufbau und Beispiel stehen in [doc/ble-protokoll.md](doc/ble-protokoll.md). Den fertigen Code zum Zerlegen gibt es in `lib/trumable/src/truma_ble.h` und `truma_ble.cpp`. Für das Dashboard lassen sich beide Dateien unverändert übernehmen.

### Für Entwickler

| Befehl | Zweck |
|---|---|
| `pio run -e cyd` | Firmware bauen |
| `pio test -e pc` | Tests des Bluetooth-Formats am PC |
| `python tools/vorschau.py` | Oberfläche als Bilder in `vorschau/` rendern |
| `sh tools/schriften_erzeugen.sh` | Schriften neu erzeugen (braucht Node.js) |

- `lib/trumable`: Bluetooth-Format, läuft auf ESP32 und PC.
- `lib/anzeige`: Oberfläche (LVGL 9), läuft auf ESP32 und PC.
- `src/cyd.cpp`: Display, Touch und Helligkeit. Die Oberfläche läuft in einer eigenen Aufgabe auf Kern 0.
- `src/ble_sender.cpp`: Bluetooth-Sender (NimBLE).
- `src/zustand.cpp`: Austausch zwischen LIN-Schleife, Anzeige und Bluetooth. Bedienungen am Display laufen als Befehle durch dieselbe Stelle wie MQTT und Weboberfläche.
- Schrift: Barlow (SIL OFL, `tools/schriften/OFL.txt`), Symbole: Font Awesome 5 Free.

---

# Cp plus emulator for a truma combi D

This project uses an esp32 to emulate a cp-plus to control a truma combi D (the model with the square cowl).

![square cowl](doc/cowl.png)

It connects to an mqtt broker to get the settings for the heating, boiler and fan and to report back the status of the combi.

It also provides a simple web interface to control the combi. The settings can also be given using the serial port.

This software is not provided, endorsed, supported, or sponsored by Truma. It may or may not be working with their products. 
Please read the [license file](LICENSE), in particular:

IN NO EVENT UNLESS REQUIRED BY APPLICABLE LAW OR AGREED TO IN WRITING WILL ANY COPYRIGHT HOLDER,
OR ANY OTHER PARTY WHO MODIFIES AND/OR CONVEYS THE PROGRAM AS PERMITTED ABOVE, BE LIABLE TO YOU FOR DAMAGES,
INCLUDING ANY GENERAL, SPECIAL, INCIDENTAL OR CONSEQUENTIAL DAMAGES ARISING OUT OF THE USE OR INABILITY TO
USE THE PROGRAM.

## build it

To build it you'll need [platformio](https://platformio.org/). You should also create a `wifi_config.h` file with the details of your wifi access point and
of your mqtt broker, please see the comments in `main.cpp`.

Change the settings in `platformio.ini` to suit your board and your preferences.

The boards I used (for which I provide some defines) are a GOOUUU ESP32 C3 (the one I'm actually using), a Wroom32 based board and a c3 supermini (not field tested but it should work just the same as the GOOUUU).

If you want to use the webserver don't forget to `Build Filesystem Image` and to `Upload Filesystem Image`.

## connection to the combi

To connect to the combi you can follow the "Hardware requirements" section of the [inetbox.py](https://github.com/danielfett/inetbox.py) project 
(of course you don't need a cp-plus and instead of connecting the transceiver to the raspberry pi you'll have to connect it to the esp32).
I used pin 19 for TX (connected to the RX of the transceiver) and pin 18 for RX (connected to the TX of the transceiver) but you can change the pins
with the defines in `main.cpp` (since the c3 supermini doesn't break out those pin, I defined pin 6 for TX and pin 7 for RX).

Also, since this is the master on the lin-bus, if you use the same [transceiver](https://www.aliexpress.com/item/4001054538389.html) you should bridge the `LIN` and `INH` terminals of the transceiver.

## web interface

It's a simple web interface to control the combi

![web interface screenshot](doc/webintf.png)

There are two tabs, the Controls tab allows you to control the combi and see the basic operating data, while the Details tab will show a lot of 
details about the operation of the combi.

The settings made from the web interface will be replicated to the mqtt broker, and the settings made from the mqtt broker will be shown on the web interface.

If you don't need it or you find it crashes your esp32 (it works ok on an esp32-c3 but I had some issues on a wroom module) you can omit the
`-DWEBSERVER` define in the platformio.ini file.

## serial interface

Connecting to the serial interface of the esp32 (115200/N/8/1), apart from seeing some status information, you
can also give commands. Just issue the `help` command to get a list of the available commands.
Since you can adjust the setpoints from the serial interface, they will be replicated to the mqtt broker and 
to the web interface.

## mqtt setpoints

The setpoints received from the mqtt broker are under the `truma/set` topic and are:

|topic|value|notes
|--|--|--|
|truma/set/simultemp|from -273.0 to 30.0|used to simulate the room temperature, set it to -273.0 to use the real temperature|
|truma/set/temp|from 5.0 to 30.0|room temperature setpoint|
|truma/set/heating|0 or 1|0 to turn off heating, 1 to turn it on|
|truma/set/boiler|off, eco, high or boost|hot water setting|
|truma/set/fan|off, eco, high or from 0 to 10|use 1 to 10 for ventilation (heating must be off), with the heating on 2 is equivalent to "high" and any other value (including "off") is equivalent to "eco"|
|truma/set/reset|1|use it to request an error reset, be sure to make it not retaining|
|truma/set/refresh|not relevant|it can be used by an mqtt client to request a refresh of the data, like the reset make sure to make it not retaining|

## mqtt status

The status information is reported under the `truma/status` topic, each topic is refreshed only when its value has changed, 
a connection to the broker has just been established or 10 seconds have passed from the last update (in the latter two cases
only when the value has been read from the combi).

There are a lot of topics that I won't describe here but you can see them in the "Details" tab of the web interface.
The main topics are:

|topic|value|notes|
|--|--|--|
|truma/status/room_temp|temperature in ºC|the current room temperature (only refreshed if the combi is active)|
|truma/status/water_temp|temperature in ºC|the current water temperature (only refreshed if the combi is active)|
|truma/status/voltage|supply voltage in V|the current supply voltage (only refreshed if the combi is active)|
|truma/status/antifreeze|0 or 1|antifreeze status, 1 ok, 0 not ok|
|truma/status/supply220|0 or 1|I guess it's 1 when there's 220V supply, 0 when there isn't, I don't have a combi E|
|truma/status/window|0 or 1|0 window open, 1 window closed|
|truma/status/roomdemand|0 or 1|1 when the burner is on to heat the room|
|truma/status/waterdemand|0 or 1|1 when the burner is on to heat the water|
|truma/status/error|0 or 1|1 when there is an error condition|
|truma/status/err_class|0,1,2,10,20,30,40|0=no error, 1,2=warning, 10,20,30=error, 40=locked|
|truma/status/err_code|0 to 255|0=no error otherwise an error/warning code|
|truma/status/err_short|0 to ?|the short error code (number of times the error led blinks)|

There are some special topics that don't come from the combi but are generated locally, they are:

|topic|value|notes|
|--|--|--
|truma/status/reset|0 or 1|indicates that an error reset is underway (when the value is 1)|
|truma/status/linok|0 or 1|indicates that the lin bus connection is healthy (1) or faulty (0)|
|truma/status/waterboost|from 0 to 40|indicates the remaining waterboost minutes (or 0 if the waterboost is not active)|

## led

The led is used to show some error conditions blinking with a pause of 500ms between each blinking cycle.
Only one error condition can be shown at a time. 

|number of blinks|meaning|
|--|--|
|steady on|everything ok|
|1|no wifi connection|
|2|no mqtt connection|
|3|lin bus error|
|4|performing error reset|

## display

The companion repository
[TrumaDisplay](https://github.com/olivluca/TrumaDisplay) implements a simple
display using the topics made available by this project.

## home assistant integration

The program publishes mqtt auto-discovery topics for easy integration into home assistant.
You can tweak the topics with the defines in `globals.hpp`

```
//mqtt autodiscovery parameters
#define HA_DEVICE_ID "truma_boiler_01"
#define HA_DEVICE_NAME "Combi D"
#define HA_DEVICE_MODEL "Combi Heater"
#define HA_DEVICE_MANUFACTURER "Truma"
#define HA_DISCOVERY_TOPIC "homeassistant/"
```

If you don't want to clobber your mqtt broker with these topics, simply remove the `-DAUTODISCOVERY` line from `platformio.ini`.

