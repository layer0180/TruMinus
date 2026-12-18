#pragma once
/*
  Shared state between the main loop (lin bus), the display task and the bluetooth broadcast.

  The main loop is the only writer: after each lin bus cycle it stores a snapshot
  of the combi state. The display reads the snapshot and sends its commands
  through a queue, the main loop executes them like mqtt messages, so the
  display, mqtt, the web interface and the serial port stay in sync.
*/
#include <Arduino.h>
#include "truma_ble.h"

struct TVerbindungen {
  bool wlan;
  bool mqtt;
  bool bluetooth;
  char ip[16];
  uint16_t heizung; //HEIZUNG_... from truma_ble.h
};

//creates the lock and the command queue, call it first in setup
void ZustandStart();

//main loop: stores the current snapshot
void ZustandSetzen(const TrumaZustand &z, const TVerbindungen &v);
//display task: reads the current snapshot, false if nothing has been stored yet
bool ZustandLesen(TrumaZustand &z, TVerbindungen &v);

//display task: sends a command (topic below truma/set, e.g. "temp", and its payload)
void BefehlSenden(const char *thema, const char *wert);
//main loop: gets the next command, false if there is none
bool BefehlHolen(String &thema, String &wert);
