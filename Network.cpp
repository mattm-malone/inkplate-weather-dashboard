#include "Network.h"
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <time.h>

StaticJsonDocument<30000> doc;

struct tm Network::getTime()
{
    // Prefer using system SNTP time with TZ via getLocalTime
    struct tm timeInfo;
    if (getLocalTime(&timeInfo, 10000))
    {
        return timeInfo;
    }

    // Fallback: use Inkplate helper to get epoch and convert with TZ
    time_t nowSec = 0;
    display.getNTPEpoch(&nowSec);
    // Wait until epoch looks valid (avoid 1970)
    uint32_t start = millis();
    while (nowSec < 8 * 3600 * 2 && millis() - start < 10000)
    {
        delay(500);
        yield();
        display.getNTPEpoch(&nowSec);
    }
    // getNTPEpoch() resets the timezone to UTC, so restore ours before converting
    setenv("TZ", LOCAL_TZ, 1);
    tzset();
    localtime_r(&nowSec, &timeInfo);
    return timeInfo;
}

void formatNumber(char *str, float number)
{
    // Built in function for float to char* conversion
    int val = (int)roundf(number);
    itoa(val, str, 10);
}

void formatPrecipitation(char *str, float precip)
{
    // Format precipitation as percentage (0-100)
    int precipPercent = (int)(precip * 100);
    sprintf(str, "%d%%", precipPercent);
}

bool Network::getData(WeatherData &data)
{
    bool f = 0;
    
    if (WiFi.status() != WL_CONNECTED)
    {
        WiFi.reconnect();
        delay(5000);

        int cnt = 0;
        Serial.println(F("Waiting for WiFi to reconnect..."));
        while ((WiFi.status() != WL_CONNECTED))
        {
            Serial.print(F("."));
            delay(1000);
            ++cnt;

            if (cnt == 7)
            {
                Serial.println("Can't connect to WIFI, restart initiated.");
                delay(100);
                ESP.restart();
            }
        }
    }

    bool sleep = WiFi.getSleep();
    WiFi.setSleep(false);

    HTTPClient http;
    http.getStream().setNoDelay(true);
    http.getStream().setTimeout(1);

    char url[256];
    sprintf(url, "https://api.openweathermap.org/data/3.0/onecall?lat=%s&lon=%s&appid=%s&units=imperial&exclude=minutely,alerts", lat, lon, apiKey);

    http.begin(url);
    int httpCode = http.GET();
    
    if (httpCode == 200)
    {
        DeserializationError error = deserializeJson(doc, http.getStream());

        if (error)
        {
            Serial.print(F("deserializeJson() failed: "));
            Serial.println(error.c_str());
            weatherStatus = "Bad data";
            f = 1;
        }
        else
        {
            formatNumber(data.current.temp, doc["current"]["temp"].as<float>());
            formatNumber(data.current.humidity, doc["current"]["humidity"].as<float>());
            formatNumber(data.current.uvi, doc["current"]["uvi"].as<float>());
            formatNumber(data.current.maxTemp, doc["daily"][0]["temp"]["max"].as<float>());
            formatNumber(data.current.minTemp, doc["daily"][0]["temp"]["min"].as<float>());

            strcpy(data.current.weather, doc["current"]["weather"][0]["main"].as<const char *>());
            strcpy(data.current.weatherAbbr, doc["current"]["weather"][0]["icon"].as<const char *>());
            formatNumber(data.current.windSpeed, doc["current"]["wind_speed"].as<float>());

            for (int i = 0; i < 5; i++)
            {
                formatNumber(data.hourly[i].temp, doc["hourly"][i+1]["temp"].as<float>());
                strcpy(data.hourly[i].abbr, doc["hourly"][i+1]["weather"][0]["icon"].as<const char *>());
                formatPrecipitation(data.hourly[i].precip, doc["hourly"][i+1]["pop"].as<float>());

                time_t t = doc["hourly"][i+1]["dt"].as<time_t>();
                struct tm localTime;
                localtime_r(&t, &localTime);
                int hour = localTime.tm_hour;
                sprintf(data.hourly[i].hour, "%d %s", (hour % 12 == 0 ? 12 : hour % 12), (hour < 12 ? "AM" : "PM"));
            }

            weatherStatus = "OK";
            f = 0;
        }
    }
    else
    {
        // Data was not updated, so report why
        if (httpCode == 401)
            weatherStatus = "API key rejected";
        else if (httpCode == 429)
            weatherStatus = "Rate limited";
        else if (httpCode < 0)
            weatherStatus = "No connection";
        else
            weatherStatus = "Server error";
        Serial.printf("Weather request failed, HTTP code: %d\n", httpCode);
        f = 1;
    }

    doc.clear();
    http.end();
    WiFi.setSleep(sleep);

    return !f;
}

// Adds one Home Assistant sensor to the discovery message
static JsonObject addSensor(JsonObject components, const char *key, const char *name, const char *deviceClass)
{
    JsonObject s = components.createNestedObject(key);
    s["p"] = "sensor";
    s["unique_id"] = String(MQTT_DEVICE_ID "_") + key;
    s["name"] = name;
    s["value_template"] = String("{{ value_json.") + key + " }}";
    s["expire_after"] = MQTT_EXPIRE_SECONDS;
    if (deviceClass)
    {
        s["device_class"] = deviceClass;
    }
    return s;
}

static bool publishJson(PubSubClient &mqtt, const char *topic, const JsonDocument &json)
{
    String payload;
    serializeJson(json, payload);
    return !json.overflowed() && mqtt.publish(topic, payload.c_str(), true);
}

bool Network::publishStatus(const DeviceStatus &status)
{
    // Reporting is optional: skip it unless a broker is configured
    if (strlen(mqtt_host) == 0)
    {
        return true;
    }

    // Keep timeouts short so an offline broker doesn't drain the battery
    WiFiClient tcp;
    PubSubClient mqtt(tcp);
    mqtt.setServer(mqtt_host, 1883);
    mqtt.setSocketTimeout(3);
    if (!mqtt.setBufferSize(3072) || !tcp.connect(mqtt_host, 1883, 3000) ||
        !mqtt.connect(MQTT_DEVICE_ID, mqtt_user, mqtt_password))
    {
        Serial.printf("MQTT connection failed, state: %d\n", mqtt.state());
        return false;
    }

    // Describes the device to Home Assistant, which creates the sensors from it
    DynamicJsonDocument config(6144);
    JsonObject device = config.createNestedObject("dev");
    device["ids"] = MQTT_DEVICE_ID;
    device["name"] = "Weather Inkplate";
    device["mf"] = "Soldered";
    device["mdl"] = "Inkplate 6COLOR";
    config["o"]["name"] = "inkplate-weather-dashboard";
    config["state_topic"] = MQTT_STATE_TOPIC;

    JsonObject c = config.createNestedObject("cmps");
    JsonObject s = addSensor(c, "battery", "Battery", "battery");
    s["unit_of_measurement"] = "%";
    s["state_class"] = "measurement";

    s = addSensor(c, "voltage", "Battery voltage", "voltage");
    s["unit_of_measurement"] = "V";
    s["state_class"] = "measurement";
    s["suggested_display_precision"] = 2;
    s["entity_category"] = "diagnostic";

    s = addSensor(c, "rssi", "Wi-Fi signal", "signal_strength");
    s["unit_of_measurement"] = "dBm";
    s["state_class"] = "measurement";
    s["entity_category"] = "diagnostic";

    addSensor(c, "last_update", "Last weather update", "timestamp");
    addSensor(c, "weather_status", "Weather status", nullptr);

    s = addSensor(c, "failed_wakes", "Failed reports", nullptr);
    s["state_class"] = "measurement";
    s["icon"] = "mdi:wifi-alert";
    s["entity_category"] = "diagnostic";

    s = addSensor(c, "restart_reason", "Restart reason", nullptr);
    s["entity_category"] = "diagnostic";

    StaticJsonDocument<512> state;
    state["battery"] = status.batteryPercentage;
    state["voltage"] = roundf(status.batteryVoltage * 100) / 100.0;
    state["rssi"] = WiFi.RSSI();
    state["weather_status"] = weatherStatus;
    state["failed_wakes"] = status.failedReports;
    state["restart_reason"] = status.restartReason;
    char lastUpdate[24];
    if (status.lastUpdate > 1600000000) // ignore times from before the clock was set
    {
        struct tm utc;
        gmtime_r(&status.lastUpdate, &utc);
        strftime(lastUpdate, sizeof(lastUpdate), "%Y-%m-%dT%H:%M:%SZ", &utc);
        state["last_update"] = lastUpdate;
    }
    else
    {
        state["last_update"] = nullptr;
    }

    bool sent = publishJson(mqtt, MQTT_DISCOVERY_TOPIC, config) && publishJson(mqtt, MQTT_STATE_TOPIC, state);
    mqtt.disconnect();
    delay(100); // let the last packets leave before a possible deep sleep
    Serial.println(sent ? "MQTT status sent" : "MQTT publish failed");
    return sent;
}
