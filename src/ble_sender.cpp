#ifdef BLE_BROADCAST
#include "ble_sender.hpp"
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <string.h>

//name in the scan response, so the device is recognizable in bluetooth apps
#define BLE_NAME "Truma CYD"
//advertising interval in units of 0.625 ms (about 0.5 s)
#define BLE_INTERVAL_MIN 800
#define BLE_INTERVAL_MAX 960

static bool aktiv = false;
static uint8_t letzte[TRUMA_BLE_LAENGE];
static uint8_t zaehler = 0;
static unsigned long letzteZeit = 0;

void BleStart() {
  NimBLEDevice::init(BLE_NAME);
  NimBLEDevice::setPower(ESP_PWR_LVL_P9);
  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  //not connectable, but scannable to get the name
  adv->setAdvertisementType(BLE_GAP_CONN_MODE_NON);
  adv->setMinInterval(BLE_INTERVAL_MIN);
  adv->setMaxInterval(BLE_INTERVAL_MAX);
  NimBLEAdvertisementData antwort;
  antwort.setName(BLE_NAME);
  adv->setScanResponseData(antwort);
  memset(letzte, 0, sizeof(letzte));
  aktiv = true;
  Serial.println("bluetooth broadcast started");
}

void BleAktualisieren(const TrumaZustand &z) {
  if (!aktiv) return;
  //compare the content without the counter
  uint8_t neu[TRUMA_BLE_LAENGE];
  trumaBleKodieren(z, 0, neu);
  unsigned long jetzt = millis();
  unsigned long vergangen = jetzt - letzteZeit;
  bool geaendert = memcmp(neu, letzte, sizeof(neu)) != 0;
  if (letzteZeit != 0 && !(geaendert && vergangen >= 500) && vergangen < 5000) return;
  memcpy(letzte, neu, sizeof(neu));
  letzteZeit = jetzt;
  if (geaendert) zaehler++;
  trumaBleKodieren(z, zaehler, neu);

  //manufacturer data: company id (little endian) followed by the payload
  uint8_t daten[2 + TRUMA_BLE_LAENGE];
  daten[0] = TRUMA_BLE_COMPANY_ID & 0xFF;
  daten[1] = TRUMA_BLE_COMPANY_ID >> 8;
  memcpy(&daten[2], neu, TRUMA_BLE_LAENGE);
  NimBLEAdvertisementData ad;
  ad.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
  ad.setManufacturerData(std::string((const char *)daten, sizeof(daten)));

  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  if (adv->isAdvertising()) adv->stop();
  adv->setAdvertisementData(ad);
  if (!adv->start()) {
    Serial.println("bluetooth advertising failed to start");
  }
}

bool BleAktiv() {
  return aktiv && NimBLEDevice::getAdvertising()->isAdvertising();
}
#endif
