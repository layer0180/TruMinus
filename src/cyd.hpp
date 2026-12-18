#pragma once
/*
  Display and touch of the Cheap Yellow Display (ESP32-2432S028R).

  The user interface (lib/anzeige) runs in its own task, so it stays responsive
  while the main loop waits for the lin bus. It reads the snapshot of zustand.hpp
  and sends its commands through the command queue.

  The backlight dims after DIMMEN_NACH_S and turns off after AUS_NACH_S without touch.
  The first touch on a dark display only wakes it up.
*/

//seconds without touch
#define DIMMEN_NACH_S (2 * 60)
#define AUS_NACH_S (10 * 60)
//brightness 0..255
#define HELL 255
#define GEDIMMT 40

void CydStart();
//true while the backlight is on (somebody may be looking at it)
bool CydWach();
