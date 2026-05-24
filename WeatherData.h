#ifndef WEATHER_DATA_H
#define WEATHER_DATA_H

struct HourlyData {
    char temp[8];
    char precip[8];
    char abbr[16];
    char hour[8];
};

struct CurrentWeatherData {
    char temp[8];
    char humidity[8];
    char weather[32];
    char weatherAbbr[8];
    char uvi[8];
    char maxTemp[8];
    char minTemp[8];
    char windSpeed[8];
};

struct WeatherData {
    CurrentWeatherData current;
    HourlyData hourly[5];
};

#endif
