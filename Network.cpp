#include "Network.h"
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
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
    time_t nowSec;
    display.getNTPEpoch(&nowSec);
    // Wait until epoch looks valid (avoid 1970)
    uint32_t start = millis();
    while (nowSec < 8 * 3600 * 2 && millis() - start < 10000)
    {
        delay(500);
        yield();
        display.getNTPEpoch(&nowSec);
    }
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
    sprintf(url, "https://api.openweathermap.org/data/3.0/onecall?lat=%s&lon=%s&appid=%s&units=imperial", lat, lon, apiKey);

    http.begin(url);
    int httpCode = http.GET();
    
    if (httpCode == 200)
    {
        DeserializationError error = deserializeJson(doc, http.getStream());

        if (error)
        {
            Serial.print(F("deserializeJson() failed: "));
            Serial.println(error.c_str());
            f = 1;
        }
        else
        {
            dataEpoch = doc["current"]["dt"].as<time_t>();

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

                time_t t = dataEpoch + (3600L * (i + 1));
                struct tm localTime;
                localtime_r(&t, &localTime);
                int hour = localTime.tm_hour;
                sprintf(data.hourly[i].hour, "%d %s", (hour % 12 == 0 ? 12 : hour % 12), (hour < 12 ? "AM" : "PM"));
            }

            f = 0;
        }
    }
    else if (httpCode == 401)
    {
        display.setCursor(50, 290);
        display.setTextSize(3);
        display.print(F("Network error, probably wrong api key"));
        display.display();
        while (1);
    }

    doc.clear();
    http.end();
    WiFi.setSleep(sleep);

    return !f;
}

void Network::sendLowBatteryAlert(int percentage)
{
    HTTPClient http;
    http.begin(low_bat_webhook_url);
    http.addHeader("Content-Type", "application/json");

    char body[64];
    snprintf(body, sizeof(body), "{\"battery\": %d}", percentage);
    
    int httpCode = http.POST(body);
    Serial.printf("HA webhook response: %d\n", httpCode);
    http.end();
}
