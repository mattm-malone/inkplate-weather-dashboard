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
extern const char* mqtt_host;
extern const char* mqtt_user;
extern const char* mqtt_password;

#ifndef NETWORK_H
#define NETWORK_H

// POSIX timezone rule for US Eastern, used for the clock and forecast labels
#define LOCAL_TZ "EST5EDT,M3.2.0/2,M11.1.0/2"

#define MQTT_DEVICE_ID "weather_inkplate"
#define MQTT_DISCOVERY_TOPIC "homeassistant/device/" MQTT_DEVICE_ID "/config"
#define MQTT_STATE_TOPIC MQTT_DEVICE_ID "/state"
// Sensors go unavailable after this long; must exceed the 8 hour overnight sleep
#define MQTT_EXPIRE_SECONDS (10 * 3600)

struct DeviceStatus
{
    int batteryPercentage;
    float batteryVoltage;
    time_t lastUpdate;
    int failedReports;
    const char *restartReason;
};

class Network
{
  public:
    struct tm getTime();
    bool getData(WeatherData &data);
    bool publishStatus(const DeviceStatus &status);
    const char *weatherStatus = "No connection";
};

#endif