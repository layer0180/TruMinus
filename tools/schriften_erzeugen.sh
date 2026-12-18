#!/bin/sh
# Erzeugt die LVGL-Schriften in lib/anzeige/src neu (braucht Node.js).
# Barlow: SIL Open Font License, siehe schriften/OFL.txt. Symbole: Font Awesome 5 Free.
cd "$(dirname "$0")/schriften" || exit 1
ZIEL=../../lib/anzeige/src
TEXT='0x20-0x7E,0xA0,0xB0,0xB7,0xC4,0xD6,0xDC,0xE4,0xF6,0xFC,0xDF,0x2013,0x201E,0x201C,0x2026,0x2212'
# Haken, Warnung, Stromschalter, Plus, Minus, Flamme, Tropfen, Wind (Lüfter), Thermometer,
# Schneeflocke, Blitz, WLAN, Pfeile im Kreis, Info, Haus, Fenster
SYMBOLE='0xF00C,0xF071,0xF011,0xF067,0xF068,0xF06D,0xF043,0xF72E,0xF2C9,0xF2DC,0xF0E7,0xF1EB,0xF021,0xF05A,0xF015,0xF2D0'

schrift() { # Name Datei Größe
    npx --yes lv_font_conv@1.5.3 --bpp 4 --size "$3" --font "$2" -r "$TEXT" \
        --font FontAwesome5.woff -r "$SYMBOLE" --format lvgl --lv-include lvgl.h --no-compress -o "$ZIEL/$1.c"
}
schrift schrift_14 Barlow-Medium.ttf 14
schrift schrift_18 Barlow-Medium.ttf 18
schrift schrift_26 Barlow-SemiBold.ttf 26
# Große Ziffern für die Temperaturen
npx --yes lv_font_conv@1.5.3 --bpp 4 --size 56 --font Barlow-SemiBold.ttf -r '0x2C-0x2E,0x30-0x39,0xB0,0x2013' \
    --format lvgl --lv-include lvgl.h --no-compress -o "$ZIEL/schrift_56.c"
