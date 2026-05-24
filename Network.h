#include "Arduino.h"
#include "Inkplate.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <time.h>
#include "WeatherData.h"

extern int timeZone;
extern Inkplate display;
extern const char* apiKey;
extern const char* city;
extern const char* lat;
extern const char* lon;
extern const char* low_bat_webhook_url;

#ifndef NETWORK_H
#define NETWORK_H

class Network
{
  public:
    struct tm getTime();
    bool getData(WeatherData &data);
    void sendLowBatteryAlert(int percentage);

  private:
    time_t dataEpoch = 0;
};

#endif