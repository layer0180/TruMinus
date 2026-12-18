#include "zustand.hpp"

struct TBefehl {
  char thema[20];
  char wert[16];
};

static portMUX_TYPE sperre = portMUX_INITIALIZER_UNLOCKED;
static TrumaZustand zustand;
static TVerbindungen verbindungen;
static bool gesetzt = false;
static QueueHandle_t befehle = nullptr;

void ZustandStart() {
  if (!befehle) {
    befehle = xQueueCreate(8, sizeof(TBefehl));
  }
}

void ZustandSetzen(const TrumaZustand &z, const TVerbindungen &v) {
  portENTER_CRITICAL(&sperre);
  zustand = z;
  verbindungen = v;
  gesetzt = true;
  portEXIT_CRITICAL(&sperre);
}

bool ZustandLesen(TrumaZustand &z, TVerbindungen &v) {
  portENTER_CRITICAL(&sperre);
  z = zustand;
  v = verbindungen;
  bool ok = gesetzt;
  portEXIT_CRITICAL(&sperre);
  return ok;
}

void BefehlSenden(const char *thema, const char *wert) {
  if (!befehle) return;
  TBefehl b;
  strlcpy(b.thema, thema, sizeof(b.thema));
  strlcpy(b.wert, wert, sizeof(b.wert));
  //don't block the display if the queue is full (the main loop is stuck), drop the command
  xQueueSend(befehle, &b, 0);
}

bool BefehlHolen(String &thema, String &wert) {
  TBefehl b;
  if (!befehle || xQueueReceive(befehle, &b, 0) != pdTRUE) return false;
  thema = b.thema;
  wert = b.wert;
  return true;
}
