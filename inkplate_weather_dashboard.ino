#ifndef ARDUINO_INKPLATECOLOR
#error "Wrong board selection for this example, please select Soldered Inkplate 6COLOR in the boards menu."
#endif

#include "Inkplate.h"
#include "Network.h"
#include "WeatherData.h"
#include <time.h>

#include "Fonts/Roboto_Light_120.h"
#include "Fonts/Roboto_Light_36.h"
#include "Fonts/Roboto_Light_48.h"
#include "Fonts/GothamRndBold24.h"
#include "Fonts/GothamRndBold32.h"
#include "Fonts/GothamRndBold36.h"
#include "Fonts/GothamRndBook12.h"
#include "Fonts/GothamRndBook24.h"
#include "Fonts/GothamRndBook48.h"
#include "Fonts/Org_01.h"

#include "icons.h"
#include "secrets.h"

// Delay between API calls and refreshes
#define DELAY_WIFI_RETRY_SECONDS (15 * 60)
#define MAX_FETCH_ATTEMPTS 4
#define DELAY_FETCH_RETRY_MS 5000

Inkplate display;
Network network;

char abbrs[32][32] = {"01d", "02d", "03d", "04d", "09d", "10d", "11d", "13d", "50d",
                      "01n", "02n", "03n", "04n", "09n", "10n", "11n", "13n", "50n"};
const uint8_t *logos[18] = {
    icon_01d, icon_02d, icon_03d, icon_04d, icon_09d, icon_10d, icon_11d, icon_13d, icon_50d,
    icon_01n, icon_02n, icon_03n, icon_04n, icon_09n, icon_10n, icon_11n, icon_13n, icon_50n,
};

const uint8_t *s_logos[18] = {
    icon_01d_small, icon_02d_small, icon_03d_small, icon_04d_small, icon_09d_small, icon_10d_small, icon_11d_small, icon_13d_small, icon_50d_small,
    icon_01n_small, icon_02n_small, icon_03n_small, icon_04n_small, icon_09n_small, icon_10n_small, icon_11n_small, icon_13n_small, icon_50n_small,
};

RTC_DATA_ATTR WeatherData weatherData;
RTC_DATA_ATTR time_t lastUpdateEpoch = 0;     // 0 until an update succeeds; lost on reset or power off
RTC_DATA_ATTR int failedReports = 0;          // wakes since the last successful MQTT report
RTC_DATA_ATTR bool updateFailedShown = false; // avoids redrawing the same message every wake
struct tm currentTimeInfo;

void drawWeather(const WeatherData &data);
void drawCurrent(const WeatherData &data);
void drawHourlyForecast(const WeatherData &data);

void setup()
{
    Serial.begin(115200);
    display.begin();

    if (!display.connectWiFi(ssid, pass, WIFI_TIMEOUT, true))
    {
        failedReports++;
        if (!updateFailedShown)
        {
            display.clearDisplay();
            display.setTextSize(3);
            display.setCursor((display.width() / 2) - 200, display.height() / 2);
            display.print(F("Unable to connect to "));
            display.println(F(ssid));
            display.setCursor((display.width() / 2) - 200, (display.height() / 2) + 30);
            display.println(F("Please check SSID and PASS!"));
            display.display();
            updateFailedShown = true;
        }
        esp_sleep_enable_timer_wakeup(1000000ULL * DELAY_WIFI_RETRY_SECONDS);
        (void)esp_deep_sleep_start();
    }

    configTzTime(LOCAL_TZ, "pool.ntp.org", "time.nist.gov");
    delay(5000);
}

int findIconIndex(const char *abbr) {
    for (int i = 0; i < 18; i++) {
        if (strcmp(abbrs[i], abbr) == 0) return i;
    }
    return 0; // fallback to first icon
}

const char *restartReason()
{
    switch (esp_reset_reason())
    {
    case ESP_RST_DEEPSLEEP: return "Scheduled wake";
    case ESP_RST_POWERON: return "Power on or reset button";
    case ESP_RST_SW: return "Software restart";
    case ESP_RST_BROWNOUT: return "Low voltage";
    case ESP_RST_PANIC: return "Crash";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "Watchdog";
    default: return "Unknown";
    }
}

void reportStatus(float voltage, int percentage)
{
    DeviceStatus status = {percentage, voltage, lastUpdateEpoch, failedReports, restartReason()};
    failedReports = network.publishStatus(status) ? 0 : failedReports + 1;
}

void loop()
{
    display.clearDisplay();

    currentTimeInfo = network.getTime();

    float batteryVoltage = display.readBattery();
    int batteryPercentage = calculateBatteryPercentage(batteryVoltage);

    Serial.println("Fetching weather data...");
    int attempts = 1;
    while (!network.getData(weatherData))
    {
        if (attempts >= MAX_FETCH_ATTEMPTS)
        {
            Serial.println("Failed, giving up until next refresh");
            reportStatus(batteryVoltage, batteryPercentage);
            if (!updateFailedShown)
            {
                drawUpdateFailed();
                display.display();
                updateFailedShown = true;
            }
            sleepUntilNextRefresh();
        }
        attempts++;
        Serial.println("Failed, retrying...");
        delay(DELAY_FETCH_RETRY_MS);
    }
    lastUpdateEpoch = time(nullptr);
    updateFailedShown = false;
    reportStatus(batteryVoltage, batteryPercentage);

    drawWeather(weatherData);
    drawCurrent(weatherData);
    drawHourlyForecast(weatherData);

    if (batteryPercentage < 20) {
        drawLowBatteryIndicator(batteryPercentage);
    }

    display.display();

    sleepUntilNextRefresh();
}

void drawUpdateFailed()
{
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(INKPLATE_BLACK);

    display.setFont(&GothamRnd_Book24pt7b);
    display.setCursor(40, 170);
    display.print("Update failed");

    display.setFont(&GothamRnd_Book12pt7b);
    display.setCursor(40, 220);
    display.print("Reason: ");
    display.print(network.weatherStatus);
    display.setCursor(40, 255);
    display.print("Will try again automatically.");

    display.setCursor(40, 310);
    if (lastUpdateEpoch > 0)
    {
        struct tm lastUpdate;
        localtime_r(&lastUpdateEpoch, &lastUpdate);
        char buf[48];
        strftime(buf, sizeof(buf), "Last update: %a %b %d, %I:%M%p", &lastUpdate);
        display.print(buf);
    }
    else
    {
        display.print("No update since last restart.");
    }
}

void drawDottedLine(int x1, int y1, int x2, int y2)
{
    int dotSpacing = 4;
    int dotSize = 1;
    
    if (x1 == x2) // Vertical line
    {
        for (int y = y1; y <= y2; y += dotSpacing)
        {
            display.fillRect(x1, y, dotSize, dotSize, INKPLATE_BLACK);
        }
    }
    else // Horizontal line
    {
        for (int x = x1; x <= x2; x += dotSpacing)
        {
            display.fillRect(x, y1, dotSize, dotSize, INKPLATE_BLACK);
        }
    }
}

void drawStaggeredDottedLine(int x1, int y1, int x2, int y2, int lineCount)
{
    int dotSpacing = 4;
    int dotSize = 1;
    int lineOffset = 2;      // distance between parallel lines

    if (x1 == x2) // Vertical line
    {
        for (int i = 0; i < lineCount; i++)
        {
            int offset = i * lineOffset;
            for (int y = y1 + (i % 2) * (dotSpacing / 2); y <= y2; y += dotSpacing)
            {
                display.fillRect(x1 + offset, y, dotSize, dotSize, INKPLATE_BLACK);
            }
        }
    }
    else // Horizontal line
    {
        for (int i = 0; i < lineCount; i++)
        {
            int offset = i * lineOffset;
            for (int x = x1 + (i % 2) * (dotSpacing / 2); x <= x2; x += dotSpacing)
            {
                display.fillRect(x, y1 + offset, dotSize, dotSize, INKPLATE_BLACK);
            }
        }
    }
}

void drawWeather(const WeatherData &data)
{
    int idx = findIconIndex(data.current.weatherAbbr); 
    display.drawBitmap3Bit(25, 15, logos[idx], 150, 150);
    drawStaggeredDottedLine(190, 30, 190, 170, 5);
}

void drawCurrent(const WeatherData &data)
{
    // Main temperature (large, centered)
    display.setFont(&Roboto_Light_120);
    display.setTextSize(1);
    display.setTextColor(INKPLATE_BLACK);
    display.setCursor(220, 140);
    display.print(data.current.temp);

    drawStaggeredDottedLine(380, 15, 380, 45, 5);
    display.drawBitmap3Bit(400, 20, icon_temperature, 32, 32);
    display.setFont(&GothamRnd_Book12pt7b);
    display.setTextSize(1);
    display.setCursor(440, 42);
    display.print(data.current.minTemp);
    display.print(" / ");
    display.print(data.current.maxTemp);

    drawStaggeredDottedLine(380, 55, 380, 85, 5);
    display.drawBitmap3Bit(400, 60, icon_humidity, 32, 32);
    display.setCursor(440, 82);
    display.print(data.current.humidity);
    display.print("%");

    drawStaggeredDottedLine(380, 95, 380, 125, 5);
    display.drawBitmap3Bit(400, 100, icon_wind, 32, 32);
    display.setCursor(440, 122);
    int windSpeedNumber = atoi(data.current.windSpeed);
    display.printf("%dmph", windSpeedNumber);

    drawStaggeredDottedLine(380, 135, 380, 165, 5);
    display.drawBitmap3Bit(400, 140, icon_uv, 32, 32);
    display.setCursor(440, 163);
    int uvIndexNumber = atoi(data.current.uvi);
    display.printf("%d - ", uvIndexNumber);
    if (uvIndexNumber < 3)
    {
        display.print("Low");
    }
    else if (uvIndexNumber < 6)
    {
        display.print("Moderate");
    }
    else if (uvIndexNumber < 8)
    {
        display.print("High");
    }
    else if (uvIndexNumber < 11)
    {
        display.print("Very High");
    }
    else
    {
        display.print("Extreme");
    }
}

void drawHourlyForecast(const WeatherData &data)
{
    drawDottedLine(20, 180, 580, 180);
    
    int columnWidth = 560 / 5;
    int startX = 20;
    
    for (int i = 0; i < 5; i++)
    {
        int x = startX + (i * columnWidth);
        int leftPadding = 22;
        
        display.setFont(&GothamRnd_Book12pt7b);
        display.setTextSize(1);
        display.setTextColor(INKPLATE_BLACK);
        display.setCursor(x + leftPadding, 210);
        display.println(data.hourly[i].hour);
        
        int idx = findIconIndex(data.hourly[i].abbr); 
        display.drawBitmap3Bit(x + leftPadding, 225, s_logos[idx], 50, 50);
        
        display.setFont(&GothamRnd_Book24pt7b);
        display.setTextSize(1);
        display.setCursor(x + leftPadding, 320);
        display.print(data.hourly[i].temp);
        
        display.setFont(&GothamRnd_Book12pt7b);
        display.setTextSize(1);
        display.setCursor(x + leftPadding + 5, 350);
        display.print(data.hourly[i].precip);
        
        // Draw vertical dotted line (except after last column)
        if (i < 4)
        {
            drawStaggeredDottedLine(x + columnWidth - 10, 190, x + columnWidth - 10, 360, 5);
        }
    }
    
    // Draw bottom section
    display.fillRoundRect(20, 380, 560, 50, 10, INKPLATE_BLUE);
    display.setFont(&GothamRnd_Book12pt7b);
    display.setTextSize(1);
    display.setTextColor(INKPLATE_WHITE);
    display.setCursor(30, 412);
    display.print(city);
    // draw current date in format: Tue Sep 24
    char dateBuf[32];
    strftime(dateBuf, sizeof(dateBuf), "%a %b %d", &currentTimeInfo);
    display.setCursor(425, 412);
    display.print(dateBuf);

    display.setFont(&Org_01);
    display.setTextSize(1);
    display.setTextColor(INKPLATE_BLACK);
    display.setCursor(460, 444);
    display.print("Last Updated: ");
    // Print HH:MM using strftime
    char timeBuf[16];
    strftime(timeBuf, sizeof(timeBuf), "%I:%M%p", &currentTimeInfo);
    display.print(timeBuf);
}

int calculateBatteryPercentage(float voltage) {
  // Lithium Ion battery characteristics
  const float maxVoltage = 4.2;
  const float minVoltage = 3.0;
  
  if (voltage >= maxVoltage) return 100;
  if (voltage <= minVoltage) return 0;
  
  int percentage = (int)(((voltage - minVoltage) / (maxVoltage - minVoltage)) * 100.0);
  
  Serial.printf("Battery voltage: %.2f V, Percentage: %d%%\n", voltage, percentage);

  return percentage;
}

void drawLowBatteryIndicator(int percentage) {
    // Red-ish warning box in bottom left of the blue bar
    display.fillRoundRect(25, 415, 120, 36, 6, INKPLATE_RED);
    display.setFont(&GothamRnd_Book12pt7b);
    display.setTextSize(1);
    display.setTextColor(INKPLATE_WHITE);
    display.setCursor(32, 440);
    display.printf("BATT %d%%", percentage);
}

void sleepUntilNextRefresh() {
    if (currentTimeInfo.tm_hour >= 22 || currentTimeInfo.tm_hour < 6) {
        // Sleep until 6am
        struct tm wakeTime = currentTimeInfo;
        wakeTime.tm_hour = 6;
        wakeTime.tm_min = 0;
        wakeTime.tm_sec = 0;
        if (currentTimeInfo.tm_hour >= 22) {
            wakeTime.tm_mday += 1;
        }
        time_t now = mktime(&currentTimeInfo);
        time_t wake = mktime(&wakeTime);
        uint64_t sleepSeconds = (uint64_t)(wake - now);
        Serial.printf("Sleeping until 6am (%llu seconds)\n", sleepSeconds);
        esp_sleep_enable_timer_wakeup(sleepSeconds * 1000000ULL);
    } else if (currentTimeInfo.tm_hour >= 6 && currentTimeInfo.tm_hour < 9) {
        // Hourly during morning
        Serial.println("Morning window - sleeping 1 hour");
        esp_sleep_enable_timer_wakeup(60LL * 60 * 1000 * 1000);
    } else {
        // Every 2 hours otherwise
        Serial.println("Default window - sleeping 2 hours");
        esp_sleep_enable_timer_wakeup(60LL * 60 * 1000 * 1000 * 2);
    }

    esp_deep_sleep_start();
}
