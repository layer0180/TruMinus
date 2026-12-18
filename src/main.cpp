#include <Arduino.h>
#include <ESP32MQTTClient.h>
#include <WiFi.h>
//------ you should create your own wifi_config.h with
//#define WLAN_SSID "your_ssid"
//#define WLAN_PASS "your_password"
//#define MQTT_URI "mqtt://x.x.x.x:1883"
//#define MQTT_USERNAME ""
//#define MQTT_PASSWORD ""
#include "wifi_config.h"
#include "globals.hpp"
#include "trumaframes.hpp"
#include "autodiscovery.hpp"
#include "settings.hpp"
#include <Lin_Interface.hpp>
#include "waterboost.hpp"
#include "commandreader.hpp"
#ifdef WEBSERVER
#include "webserver.hpp"
#endif
#include <ArduinoOTA.h>
#include <LittleFS.h>
#include <esp_task_wdt.h>
#include <Preferences.h>
#include "zustand.hpp"
#ifdef CYD_DISPLAY
#include "cyd.hpp"
#endif
#ifdef BLE_BROADCAST
#include "ble_sender.hpp"
#endif

//adapt these to your board
//either use one of the presets or define
//your own led, tx and rx pin.
//if you define LED and RED_LED  the
//RED_LED will be used for errors and
//LED for ok, otherwise the same LED
//will be used for both error and ok
#ifdef GOOUUUC3
//this board has an RGB led, each color is on when the output is HIGH
#define RED_LED 3
#define LED 4
#define LED_ON LOW
#define LED_OFF HIGH
#define TX_PIN 19
#define RX_PIN 18
#endif
#ifdef WROOM32
//this board has a single led, on when the output is HIGH
#define LED 2
#define LED_ON HIGH
#define LED_OFF LOW
#define TX_PIN 19
#define RX_PIN 18
#endif
#ifdef C3SUPERMINI
//this board has a single led, on when the output is LOW
#define LED 8
#define LED_ON LOW
#define LED_OFF HIGH
#define TX_PIN 6
#define RX_PIN 7
#endif
#ifdef CYD
//Cheap Yellow Display (ESP32-2432S028R), RGB led, each color is on when the output is LOW
//red=4, green=16, blue=17
#define RED_LED 4
#define LED 16
#define LED_ON LOW
#define LED_OFF HIGH
//the only free pins are on the connector CN1 (GND, IO22, IO27, 3.3V)
#define TX_PIN 27
#define RX_PIN 22
#endif
#ifndef TX_PIN
#error Please define GOOUUUC3, C3SUPERMINI, WROOM32, CYD or your custom LED/TX_PIN/RX_PIN
//#include <stop>
#endif

//Lin master
Lin_Interface LinBus(1); 

//Waterboost management
TWaterBoost *WaterBoost;

#ifdef COMBIGAS
#define FRAMES_TO_READ 1
//frame 0x1d (control elements) is not sent by the cp plus to a combi 6 gas
//(WomoLIN bus logs), so it's only sent on request (-DCOMBIGAS_FRAME1D)
#ifdef COMBIGAS_FRAME1D
#define FRAMES_TO_WRITE 7
#else
#define FRAMES_TO_WRITE 6
#endif
#define MASTER_FRAMES 3
#else
#define FRAMES_TO_READ 5
#define FRAMES_TO_WRITE 6
#define MASTER_FRAMES 5
#endif
//the frames to be read
TFrameBase * frames_to_read[FRAMES_TO_READ];
 //I only care about frame 16 content, the remaining frames will be 
 //directly allocated in frames_to_read
TFrame16 *Frame16;
//the frames to be written
TFrameBase * frames_to_write[FRAMES_TO_WRITE];
TFrameSetTemp *SimulateTempFrame;
TFrameSetTemp *RoomSetpointFrame;
TFrameSetTemp *WaterSetpointFrame;
TFrameEnergySelect *EnergySelect;
TFrameSetPowerLimit *SetPowerLimit;
TFrameSetFan *FanFrame;
#ifdef COMBIGAS_FRAME1D
TFrameSetControlElements *ControlElementsFrame;
#endif
//the setpoints
#define SETPOINTS 5
TMqttSetting * MqttSetpoint[SETPOINTS];
TTempSetting *SimulatedTemp;
TTempSetting *RoomSetpoint;
TBoilerSetting *WaterSetpoint;
TFanSetting *FanMode;
TOnOffSetting *HeatingOn;

//master frames
TMasterFrame * master_frames[MASTER_FRAMES];
//I'll only need to manage these 2 master frames,
//the remaininig one will be directly allocated in master_frames
TOnOff *onOff;
TGetErrorInfo *getErrorInfo;
//heater detection (only with COMBIGAS, otherwise nullptr)
TProductId *productId = nullptr;

//only one master frame is sent for each bus cycle, keep track of the next one
int current_master_frame=-1;

//error reset requested
boolean truma_reset=false;
//error reset requested and truma in status 1, stop communication
boolean truma_reset_stop_comm=false;
//new web client or new connection to the broker, force a 
//send of the frame received data
boolean doforcesend=false;
//keep truma on (websocket or screen active)
boolean forceon=false;
//delay to stop the communication during reset
unsigned long truma_reset_delay;
//max time to wait for the truma to report status 1 during reset
unsigned long truma_reset_max_time;
//time to keep the truma on when there's nothing on
//(necessary to switch the fan speed to 0)
unsigned long off_delay;

boolean inota=false;

//serial port commands
TCommandReader CommandReader;

//publish to the mqtt broker/websocket client that an error reset is under way
TPubBool PublishReset("/reset");
//publish to the mqtt broker/websocket client that the lin bus comm is ok
TPubBool PublishLinOk("/linok");
//heartbeat (for the mqtt clients to detect this program is working)
TPubBool PublishHeartBeat("/heartbeat");

//start an error reset
void HandleCommandReset();
//checks a setting from mqtt/websocket/display
void handleSetting(const String& topic, const String& payload, boolean local);
//stores the state for the display and the bluetooth broadcast
void ZustandMelden();
//led in a separate task
void LedLoop(void * pvParameters);

#ifdef WEBSERVER
//message from the websocket
void wsCallback(const String& topic, const String& payload);
//new client connected
void wsConnected();
#endif

//wifi status and delay to try and restart it
bool wifistarted=false;
unsigned long lastwifi;

//conditions for the led
bool wifiok=false;
bool trumaok=false;
bool mqttok=false;

//the room setpoint is kept in flash, so it survives a power cut
Preferences prefs;
double savedRoomSetpoint;
unsigned long roomSetpointChanged=0;

//---------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  ZustandStart();
 
  LinBus.baud=9600;
  LinBus.txPin=TX_PIN;
  LinBus.rxPin=RX_PIN;
  LinBus.verboseMode=0;

  pinMode(LED,OUTPUT);
  #ifdef RED_LED
  pinMode(RED_LED,OUTPUT);
  #endif 

  //frames to read
  //frames 0x14 and 0x37 are defined but are useless for this model of combi D
  //so they're not read
  Frame16=new TFrame16();
  frames_to_read[0] = Frame16;
  #ifndef COMBIGAS
  frames_to_read[1] = new TFrame34();
  frames_to_read[2] = new TFrame39();
  frames_to_read[3] = new TFrame35();
  frames_to_read[4] = new TFrame3b();
  #endif

  //frames to write
  SimulateTempFrame = new TFrameSetTemp(0x02);
  SimulateTempFrame->setTemperature(-273.0);
  RoomSetpointFrame = new TFrameSetTemp(0x03);
  WaterSetpointFrame = new TFrameSetTemp(0x04);
  EnergySelect = new TFrameEnergySelect(0x05);
  SetPowerLimit = new TFrameSetPowerLimit(0x06);
  FanFrame = new TFrameSetFan(0x07);
  frames_to_write[0] = SimulateTempFrame;
  frames_to_write[1] = RoomSetpointFrame;
  frames_to_write[2] = WaterSetpointFrame;
  frames_to_write[3] = EnergySelect;
  frames_to_write[4] = SetPowerLimit;
  frames_to_write[5] = FanFrame;
  #ifdef COMBIGAS_FRAME1D
  ControlElementsFrame = new TFrameSetControlElements(0x1D);
  frames_to_write[6] = ControlElementsFrame;
  #endif

  //master frames
  #ifdef COMBIGAS
  /* to enable diagnostic framess
    new TAssignFrameRanges(0x0b, {0x33, 0x34, 0x35, 0x36});
    new TAssignFrameRanges(0x0f, {0x37, 0x38, 0x39, 0x3a});
    new TAssignFrameRanges(0x13, {0x3b, 0xff, 0xff, 0xff})
  */
  //the combi gas has its own function id (0x0301 instead of 0x0310 of the combi D),
  //the detection switches to the id of the heater that really answers
  onOff = new TOnOff(TRUMA_FN_COMBI_GAS);
  getErrorInfo = new TGetErrorInfo(TRUMA_FN_COMBI_GAS);
  productId = new TProductId({TRUMA_FN_COMBI_GAS, TRUMA_FN_COMBI_ALT, TRUMA_FN_COMBI_D});
  master_frames[0] = onOff;
  master_frames[1] = getErrorInfo;
  master_frames[2] = productId;
  #else
  onOff = new TOnOff();
  master_frames[0] = new TAssignFrameRanges(0x09, {0x3b, 0x3a, 0x39, 0x38});
  master_frames[1] = new TAssignFrameRanges(0x0d, {0x37, 0x36, 0x35, 0x34});
  master_frames[2] = new TAssignFrameRanges(0x11, {0x33, 0x32, 0xff, 0xff});
  master_frames[3] = onOff;
  getErrorInfo = new TGetErrorInfo();
  master_frames[4] = getErrorInfo;
  #endif

  //setpoints
  SimulatedTemp = new TTempSetting("/simultemp", -273.0, 30.0);
  SimulatedTemp->setADName("Simulated temperature")->setADEntity_category("diagnostic")->setADIcon("mdi:thermometer-lines");
  RoomSetpoint = new TTempSetting("/temp", 5.0, 30.0);
  RoomSetpoint->setADName("Temperature setpoint");
  HeatingOn = new TOnOffSetting("/heating");
  HeatingOn->setADName("Heating")->setADIcon("mdi:radiator");
  WaterSetpoint = new TBoilerSetting("/boiler");
  FanMode = new TFanSetting("/fan");
  MqttSetpoint[0] = SimulatedTemp;
  MqttSetpoint[1] = RoomSetpoint;
  MqttSetpoint[2] = HeatingOn;
  MqttSetpoint[3] = WaterSetpoint;
  MqttSetpoint[4] = FanMode;

  //last room setpoint (heating, boiler and fan always start off)
  prefs.begin("truminus", false);
  savedRoomSetpoint = prefs.getFloat("temp", 20.0);
  RoomSetpoint->setValue(savedRoomSetpoint, false);

  //waterboost
  WaterBoost = new TWaterBoost(WaterSetpoint,"high","/waterboost");

  //autodiscovery for local topics
  PublishReset.setADComponent(CKBinary_sensor)->setADName("Resetting")->setADIcon("mdi:sync")->setADDevice_class("connectivity");
  PublishLinOk.setADComponent(CKBinary_sensor)->setADName("LIN bus status")->setADIcon("mdi:serial-port")->setADDevice_class("connectivity");

  //starts the wifi (loop will check if it's connected), with an empty ssid it stays off
  if (strlen(WLAN_SSID)>0) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WLAN_SSID, WLAN_PASS);
  } else {
    WiFi.mode(WIFI_OFF);
    Serial.println("no wifi configured");
  }
  lastwifi=millis();

  //starts the mqtt connection to the broker
  mqttClient.setURI(MQTT_URI, MQTT_USERNAME, MQTT_PASSWORD);
  mqttClient.enableLastWillMessage(STATUS_TOPIC, STATUS_OFFLINE, true);
  mqttClient.setKeepAlive(30);
  mqttClient.enableDebuggingMessages(false);
  mqttClient.loopStart();

  //creates the led task
  xTaskCreate (
      LedLoop,     // Function to implement the task
      "LedLoop",   // Name of the task
      1000,      // Stack size in bytes
      NULL,      // Task input parameter
      1,         // Priority of the task
      NULL      // Task handle
    );
  ArduinoOTA
      .onStart([]() {
        String type;
        if (ArduinoOTA.getCommand() == U_FLASH)
          type = "sketch";
        else {// U_SPIFFS
          type = "filesystem";
          LittleFS.end();
        }
        // NOTE: if updating SPIFFS this would be the place to unmount SPIFFS using SPIFFS.end()
        inota=true;
        Serial.println("Start updating " + type);
      })
      .onEnd([]() {
        inota=false;
        Serial.println("\nEnd");
      })
      .onProgress([](unsigned int progress, unsigned int total) {
        Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
        esp_task_wdt_reset();
        delay(1);
      })
      .onError([](ota_error_t error) {
        inota=false;
        Serial.printf("Error[%u]: ", error);
        if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed");
        else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed");
        else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed");
        else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed");
        else if (error == OTA_END_ERROR) Serial.println("End Failed");
      });
  #ifdef CYD_DISPLAY
  CydStart();
  #endif
  #ifdef BLE_BROADCAST
  BleStart();
  #endif
  esp_task_wdt_init(10,true);
}

//enable/disables the master frames to assign frame ranges
void AssignFrameRanges(boolean on) {
#ifndef COMBIGAS
  for (int i=0; i<3; i++) {
    master_frames[i]->setEnabled(on && !truma_reset);
  }
#endif
}

// When performing a reset only enable the onOff master frame
void EnableOnlyOnOff(boolean on) {
  for (int i=0; i<MASTER_FRAMES; i++) {
    master_frames[i]->setEnabled(!on);
  }
  if (on) {
    onOff->setEnabled(true);
  }
}

// finds the next enabled master frame
void NextMasterFrame() {
  //once the heater is known, use its function id and stop asking
  if (productId && productId->getFound()!=0) {
    uint16_t function = productId->getFound();
    if (function==TRUMA_FN_COMBI_GAS || function==TRUMA_FN_COMBI_D) {
      onOff->setFunction(function);
      getErrorInfo->setFunction(function);
    }
    productId->setEnabled(false);
  }
  current_master_frame++;
  if (current_master_frame>=MASTER_FRAMES) {
    current_master_frame=0;
  }
  int count=MASTER_FRAMES;
  while (count>0) { 
    if (master_frames[current_master_frame]->getEnabled()) {
      return;
    }
    count--;
    current_master_frame++;
    if (current_master_frame>=MASTER_FRAMES) {
      current_master_frame=0;
    }
  }
  //no master frame enabled
  current_master_frame=-1;
}

//checks and restart the wifi connection
void CheckWifi() {
  if (strlen(WLAN_SSID)==0) {
    return;
  }
  // check wifi connectivity
  if (WiFi.status()==WL_CONNECTED) {
    if (!wifiok) {
      ArduinoOTA.setHostname("truminus");
      ArduinoOTA.begin();
    }
    wifiok=true;
    lastwifi=millis();
    if (!wifistarted) {
      Serial.print("IP address ");
      Serial.println(WiFi.localIP());
      wifistarted=true;
      #ifdef WEBSERVER
      //start the web server the first time the wifi is connected
      StartServer(wsCallback, wsConnected);
      #endif
    } 
  } else {
    if (wifiok) {
      ArduinoOTA.end();
      inota=false;
    }
    wifiok=false;
    unsigned long elapsed=millis()-lastwifi;
    if (elapsed>10000) {
    WiFi.reconnect();
    lastwifi=millis();
    }
  }
}

//-------------------------------------------------------------------------
void loop() {
  esp_task_wdt_reset();
  delay(1);
  CheckWifi();
  if (wifiok) {
    ArduinoOTA.handle();
  }

  //commands from the display, handled like local websocket messages
  String thema, wert;
  while (BefehlHolen(thema, wert)) {
    handleSetting(BaseTopicSet+"/"+thema, wert, true);
  }
  #ifdef CYD_DISPLAY
  //keep the combi awake while somebody may be looking at the display, so the values are fresh
  if (CydWach()) {
    forceon=true;
  }
  #endif

  //save the room setpoint once it's stable for 10 seconds (spares the flash)
  if (RoomSetpoint->getFloatValue()!=savedRoomSetpoint) {
    if (roomSetpointChanged==0) {
      roomSetpointChanged=millis();
    } else if (millis()-roomSetpointChanged>10000) {
      savedRoomSetpoint=RoomSetpoint->getFloatValue();
      prefs.putFloat("temp", savedRoomSetpoint);
      roomSetpointChanged=0;
    }
  } else {
    roomSetpointChanged=0;
  }

  byte PumpOrFan;
  double LocSetPointTemp = 0.0;
  double LocRoomSetpoint = RoomSetpoint->getFloatValue();
  double LocWaterSetpoint = WaterSetpoint->getFloatValue();
  boolean LocHeatingOn = HeatingOn->getIntValue()!=0;
  int LocFanMode = FanMode->getIntValue();


  //determines operating mode
  if (!LocHeatingOn) {
     //no heating
     if (LocWaterSetpoint<=0.0) {
       //no boiler 
       if (LocFanMode>0) {
        PumpOrFan = 0x10 | LocFanMode;
       } else {
        //setting it to off (0) would turn on water heating,
        //so I just leave it on with speed 0
        PumpOrFan = 0x10; 
       }
     } else {
      //boiler on
      PumpOrFan=0;
     }
  } else {
    //heating active
    LocSetPointTemp = LocRoomSetpoint;
    //force the setting of the fan if it's not already ok for heating
    if (LocFanMode!=-1 && LocFanMode!=-2) {
      if (LocFanMode==2) {
        FanMode->setValue("high",true);
        LocFanMode=-2;
      } else {
        FanMode->setValue("eco",true);
        LocFanMode=-1;
      }
    } 
    if (LocFanMode==-2) {
      PumpOrFan = 2; //high
    } else {
      PumpOrFan = 1; //eco
    }
  } 

  //Water boost
  if (LocWaterSetpoint>=60.0) {
     WaterBoost->Start(Frame16->getWaterDemand());
  } else {
     WaterBoost->Stop();
  }
  //stop heating with water boost and water temperature less than 50ºC
  if (WaterBoost->Active(Frame16->getWaterDemand()) && Frame16->getWaterTemp()<50.0) {
      LocSetPointTemp=0.0;
      PumpOrFan=0;
  }
  
  //prepare setpoint frames
  SimulateTempFrame->setTemperature(SimulatedTemp->getFloatValue());
  RoomSetpointFrame->setTemperature(LocSetPointTemp);
  WaterSetpointFrame->setTemperature(LocWaterSetpoint);
  FanFrame->setPumpOrFan(PumpOrFan);
  #ifdef COMBIGAS_FRAME1D
  //control elements of the combi gas (frame 0x1d), like the cp plus sends them.
  //NOT verified with a real combi gas: the meaning of the modes comes from the
  //frame description (summer = only water, winter = room heating + water at 10/40/60 ºC)
  {
    boolean heat = LocSetPointTemp > 0.0;
    TSummerWinterMode mode;
    if (heat) {
      mode = LocWaterSetpoint >= 55.0 ? SWWinter60 : (LocWaterSetpoint >= 40.0 ? SWWinter40 : SWWinter10);
    } else {
      mode = LocWaterSetpoint >= 55.0 ? SWSummer60 : SWSummer40;
    }
    ControlElementsFrame->SetSummerWinterMode(mode);
    ControlElementsFrame->SetElectroGasMix(GMGas);
    ControlElementsFrame->SetTempSetpoint(heat ? (uint16_t)((LocSetPointTemp + 273.0) * 10) : 0);
  }
  #endif

  //truma reset requested, turn off and wait
  if (truma_reset) {
    onOff->SetOn(false);
    if (!truma_reset_stop_comm ) {
      unsigned long elapsed=millis()-truma_reset_max_time;
      if (elapsed>120000) {
        truma_reset=false;
        Serial.println("Reset time exceeded");
        EnableOnlyOnOff(false);
      }
    }
  } else
  //no reset requested, turn on the heater if is there something active
  if (LocHeatingOn || LocWaterSetpoint > 0.0 || LocFanMode > 0 || forceon) {
    onOff->SetOn(true);
    forceon = false;
    off_delay = millis();
  } else {
    //keep the heater on for a while (so it can send the frames to stop the fan without activating the boiler)
    if (onOff->GetOn()) {
       unsigned long elapsed=millis()-off_delay;
       if (elapsed>20000) {
        onOff->SetOn(false);
       }
    }
  } 

  if (truma_reset_stop_comm) {
    //stop the communication for 10 seconds to reset the error
    unsigned long elapsed=millis()-truma_reset_delay;
    if (elapsed>10000) {
      truma_reset=false;
      truma_reset_stop_comm=false;
      EnableOnlyOnOff(false);
      Serial.println("Reset done, restarting communication");
    }
  } else {
    //normal cycle
    //force send requested (new websocket client or connection to the broker)
    if (doforcesend) {
      for (int i=0; i<FRAMES_TO_READ; i++) {
        frames_to_read[i]->setForcesend();
      }
      for (int i=0; i<MASTER_FRAMES; i++) {
        master_frames[i]->setForcesend();
      }
      PublishLinOk.setForcesend();
      PublishReset.setForcesend();
      PublishHeartBeat.setForcesend();
      doforcesend=false;
    }
    //read all the frames
    for (int i=0; i<FRAMES_TO_READ; i++) {
      if (LinBus.readFrame(frames_to_read[i]->frameid(),8)) {
        frames_to_read[i]->setReadResult(true);
        frames_to_read[i]->setData((uint8_t*)&(LinBus.LinMessage));
      } else {
        frames_to_read[i]->setReadResult(false);
      }
    }

    //if all the extra frames can be read successfully, there is no need to send
    //the master frames to assign frame ranges
    boolean extraFramesOk=true;
    for (int i=1; i<FRAMES_TO_READ; i++) {
       if (!frames_to_read[i]->getDataOk()) {
          extraFramesOk=false;
          break;
       }
    }
    AssignFrameRanges(!extraFramesOk);

    //for the time being frame 16 is used to check the lin bus communication
    //(perhaps some more frames should be taken into account)
    trumaok=Frame16->getDataOk();
    //write all the frames
    for (int i=0; i<FRAMES_TO_WRITE; i++) {
      frames_to_write[i]->getData((uint8_t*)&(LinBus.LinMessage));
      LinBus.writeFrame(frames_to_write[i]->frameid(),8);
    }
    //and send the next master frame
    NextMasterFrame();
    if (current_master_frame>=0) {
      master_frames[current_master_frame]->getData((uint8_t*)&(LinBus.LinMessage));
      LinBus.writeFrame(0x3c,8);
      if (LinBus.readFrame(0x3d,8)) {
        //setData will call ReadResult if the data is valid
        master_frames[current_master_frame]->setData((uint8_t*)&(LinBus.LinMessage));
        if (truma_reset && master_frames[current_master_frame]==onOff &&  onOff->getCurrentState()==1) {
          truma_reset_delay=millis();
          truma_reset_stop_comm=true;
          Serial.println("truma reset: truma off, stopping communication for 10 seconds");
        }
      } else {
        master_frames[current_master_frame]->setReadResult(false);
      }
    }
  }

  //report the status of the reset and the lin bus communication
  PublishReset.setValue(truma_reset);
  PublishLinOk.setValue(trumaok);
  //and the heartbeat
  PublishHeartBeat.setValue(true);
  //display and bluetooth
  ZustandMelden();

 /*
  Serial.print(ESP.getFreeHeap());
  Serial.print(", ");
  Serial.println(ESP.getFreePsram());
*/

  //accept a command from the serial port
  String cmd;
  String param;
  boolean found=false; 
  if (CommandReader.Available(&cmd, &param)) {
    if (cmd=="help") {
       Serial.println("Available commands:");
       Serial.println("lindebug on|off");
       Serial.println("mqttdebug on|off");
       Serial.println("reset");
       Serial.println("simultemp -273.0 (off)..30.0");
       Serial.println("temp 5.0..30.0");
       Serial.println("heating 0|1");
       Serial.println("boiler off|eco|high|boost");
       Serial.println("fan off|eco|high|1..10");   
       found=true;   
    } else if (cmd=="lindebug") {
      if (param=="on") {
        LinBus.verboseMode=1;
        found=true;
      } else if (param=="off") {
        LinBus.verboseMode=0;
        found=true;
      }
    } else if(cmd=="mqttdebug") {
      if (param=="on" || param=="off") {
        mqttClient.enableDebuggingMessages(param=="on");
        found=true;
      }
    } else if(cmd=="reset") {
      found=true;
      HandleCommandReset();
    } else {
      for (int i=0; i<SETPOINTS ;i++) {
        if (MqttSetpoint[i]->MqttMessage(BaseTopicSet+"/"+cmd,param,true)) {
          found=true;
          break;
        }
      }
    }
    if (!found) {
      Serial.println("unkwnown command "+cmd+" "+param);
    }
  }
  #ifdef WEBSERVER
  ws.cleanupClients();
  #endif
}

//valid range of a temperature from the combi, NAN otherwise
static float GueltigeTemp(uint16_t raw, double min, double max) {
  double t = RawKelvinToTemp(raw);
  if (raw==0xffff || t<min || t>max) return NAN;
  return t;
}

void ZustandMelden() {
  TrumaZustand z;
  memset(&z, 0, sizeof(z));
  frame16Data f = Frame16->getRawData();
  boolean ok = trumaok;
  z.linOk = ok;
  z.resetLaeuft = truma_reset;
  z.heizungAn = HeatingOn->getIntValue()!=0;
  z.raumSoll = RoomSetpoint->getFloatValue();
  String boiler = WaterSetpoint->getStringValue();
  z.boiler = boiler=="eco" ? BOILER_ECO : boiler=="high" ? BOILER_HEISS : boiler=="boost" ? BOILER_BOOST : BOILER_AUS;
  z.luefter = FanMode->getIntValue();
  z.raumTemp = ok ? GueltigeTemp(le16toh(f.RoomTemperature), -50.0, 80.0) : NAN;
  z.wasserTemp = ok ? GueltigeTemp(le16toh(f.WaterTemperature), -50.0, 100.0) : NAN;
  double volt = RawToVoltage(le16toh(f.BatteryVoltage));
  z.spannung = (ok && volt>5.0 && volt<20.0) ? volt : NAN;
  z.brennerRaum = ok && f.RoomDemand;
  z.brennerWasser = ok && f.WaterDemand;
  z.stoerung = ok && f.Error;
  z.fensterZu = f.Window;
  z.frostschutzOk = f.Antifreeze;
  z.netz230 = f.Supply220;
  if (getErrorInfo->getDataOk()) {
    z.fehlerKlasse = getErrorInfo->getErrorClass();
    z.fehlerCode = getErrorInfo->getErrorCode();
  }
  int boost = WaterBoost->getRemaining();
  z.boostMin = boost<0 ? 0 : boost>255 ? 255 : boost;
  z.betrieb = onOff->getDataOk() ? onOff->getCurrentState() : BETRIEB_UNBEKANNT;

  TVerbindungen v;
  memset(&v, 0, sizeof(v));
  v.wlan = wifiok;
  v.mqtt = mqttok;
  v.heizung = productId ? productId->getFound() : HEIZUNG_UNBEKANNT;
  #ifdef BLE_BROADCAST
  v.bluetooth = BleAktiv();
  BleAktualisieren(z);
  #endif
  if (wifiok) {
    strlcpy(v.ip, WiFi.localIP().toString().c_str(), sizeof(v.ip));
  }
  ZustandSetzen(z, v);
}

/* mqtt handling */
esp_err_t handleMQTT(esp_mqtt_event_handle_t event) {
  if (event->event_id==MQTT_EVENT_DISCONNECTED || event->event_id == MQTT_EVENT_ERROR) {
    mqttok=false;
  } 
  mqttClient.onEventCallback(event);
  return ESP_OK;
}

//start an error reset (either from an mqtt or websocket message)
void HandleCommandReset() {
  if (truma_reset) {
    Serial.println("truma reset already active");
  } else {
    truma_reset=true;
    truma_reset_delay=millis();
    EnableOnlyOnOff(true);
    truma_reset_max_time=millis();
    Serial.println("truma reset requested");
  }
}

//checks the mqtt/websocket message to adjust a setpoint
void handleSetting(const String& topic, const String& payload, boolean local)  {
    //manage the error reset here
    if (topic=="truma/set/error_reset" && payload=="1") {
      HandleCommandReset();
      return;
    }   

    //keep the truma on (to refresh values)
    if (topic=="truma/set/ping") {
      forceon = true;
      return;
    }

    //refresh request
    if (topic=="truma/set/refresh") {
      forceon=true;
      doforcesend=true; 
      return;
    }
    //otherwise pass it on to each mqtt setting
    for (int i=0;i<SETPOINTS;i++) {
      if (MqttSetpoint[i]->MqttMessage(topic, payload,local)) 
        break;
    }
}

// message received from the mqtt broker
void callback(const String& topic, const String& payload) {
  mqttok=true;
  Serial.print("Received mqtt message [");
  Serial.print(topic);
  Serial.print("] payload \"");
  Serial.print(payload);
  Serial.println("\"");
  Serial.flush();
  handleSetting(topic,payload,false);
}

#ifdef WEBSERVER
// message received from the websocket (treat is as local)
void wsCallback(const String& topic, const String& payload)  {
  String locTopic=BaseTopicSet+topic;
  handleSetting(locTopic,payload,true);
}
//callback when there is a new websocket client
//(actually called with a special initialization message from the client,
//right after the connection the client isn't yet ready to receive)
void wsConnected() {
  Serial.println("wsConnected callback");
  //sends the current settings
  for (int i=0; i<SETPOINTS ;i++) {
    MqttSetpoint[i]->PublishValue(false);
  }
  //force publish the next received data
  doforcesend=true;
}
#endif

void PublishMqttAutoDiscovery() {
#ifdef AUTODISCOVERY
  //create a reset button in home assistant
  TAutoDiscovery ResetButton;
  ResetButton.setADTopic("/error_reset")->setADComponent(CKButton)->setADName("Error reset")->setADIcon("mdi:restart")->PublishAutoDiscovery();
  //publish autodiscovery for local topics
  PublishReset.PublishAutoDiscovery();
  PublishLinOk.PublishAutoDiscovery();
  //publish autodiscovery for setpoints/master frames/frames to read
  int i;
  for (i=0; i<SETPOINTS ;i++) {
    MqttSetpoint[i]->PublishAutoDiscovery();
  }
  for (i=0; i<MASTER_FRAMES ;i++) {
    master_frames[i]->PublishAutoDiscovery();
  }
  for (i=0; i<FRAMES_TO_READ ;i++) {
    frames_to_read[i]->PublishAutoDiscovery();
  }

#endif
}

// connection to the broker established, subscribe to the settings and
// force publish the next received data
void onConnectionEstablishedCallback(esp_mqtt_client_handle_t client) {
  doforcesend=true;
  mqttok=true;
  PublishMqttAutoDiscovery();
  mqttClient.subscribe(BaseTopicSet+"/#", callback);
  mqttClient.publish(STATUS_TOPIC, STATUS_ONLINE, 2, true);
}

//------------------------------------------------------------------------
void LedLoop(void * pvParameters) {
  int flashes;
  while(1) {
    while (inota) {
      #ifdef RED_LED
      digitalWrite(RED_LED, LED_OFF);
      #endif
      digitalWrite(LED,LED_ON);
      delay(50);
      digitalWrite(LED,LED_OFF);
      delay(50);
    }
    delay(500);
    if (wifiok && trumaok && mqttok && !truma_reset) {
      #ifdef RED_LED
      digitalWrite(RED_LED, LED_OFF);
      #endif
      digitalWrite(LED,LED_ON);
      continue;
    }
    if (!wifiok) {
      flashes=1;
    } else if (!mqttok) {
      flashes=2;
    } else if (!trumaok) {
      flashes=3;
    } else if (truma_reset) {
      flashes=4;
    }
    while (flashes-->0) {
      #ifdef RED_LED
      digitalWrite(LED, LED_OFF);
      digitalWrite(RED_LED,LED_ON);
      delay(200);
      digitalWrite(RED_LED,LED_OFF);
      delay(200);
      #else
      digitalWrite(LED,LED_ON);
      delay(200);
      digitalWrite(LED,LED_OFF);
      delay(200);
      #endif
    }
  }
}
