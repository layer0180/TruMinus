#pragma once
/*
  Bluetooth broadcast of the combi state (see doc/ble-protokoll.md).

  Only advertisements are sent: there's no connection and no way to control
  the combi over bluetooth, receivers (like the motorhome dashboard) just listen.
*/
#include "truma_ble.h"

void BleStart();
//call it after every lin bus cycle, it updates the advertisement when the data changes
//(at most every 500 ms) or every 5 seconds
void BleAktualisieren(const TrumaZustand &z);
bool BleAktiv();
