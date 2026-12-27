# Inkplate 6 COLOR Hourly Weather Station

A low-power weather display built for the Soldered Inkplate 6 COLOR e-ink display. Fetches real-time weather data and displays current conditions alongside a 5-hour hourly forecast.

<img width="1343" height="1057" alt="screenshot" src="https://github.com/user-attachments/assets/c3e66912-abe5-4300-81aa-b07e8d4f1077" />

## Features

- **Large Current Temperature Display** — Displays the current temperature prominently in the center of the screen
- **Weather Icon** — Displays a 150×150 pixel weather icon representing current conditions
- **Current Conditions** — Displays humidity, wind speed, UV index, and min/max temperatures
- **5-Hour Hourly Forecast** — Displays hourly temperatures, weather icons, and precipitation probability
- **Low Power Operation** — Deep sleep mode maximizes battery life with adaptive refresh intervals
- **Real-Time Clock** — Displays current date and time, updated via NTP
- **Battery Reporting** — Displays a low battery indicator below 20% and can report battery and device status to Home Assistant over MQTT

## Hardware Required

- [Soldered Inkplate 6 COLOR](https://soldered.com/product/inkplate-6-color/) e-ink display
- LiPo/Li-Ion battery (3000mAh or larger recommended for multi-day battery life)
- USB-C cable for flashing

## Getting Started

### 1. Set Up Your Development Environment

1. Follow the official [quick start guide](https://soldered.com/documentation/inkplate/6color/quick-start-guide/)
2. Install [ArduinoJson v6](https://arduinojson.org/v6/doc/) and [PubSubClient](https://github.com/knolleary/pubsubclient)

### 2. Get API Credentials

1. Sign up at [OpenWeatherMap](https://openweathermap.org/api)
2. Subscribe to the **One Call API 3.0** — a credit card is required even for the free tier
3. Generate an API key from your account dashboard
4. Note your latitude and longitude (available via [Google Maps](https://maps.google.com/))

### 3. Configure Secrets

1. Copy `secrets.example.h` to `secrets.h`:
   ```bash
   cp secrets.example.h secrets.h
   ```

2. Edit `secrets.h` and fill in your credentials:
   ```cpp
   const char* ssid         = "Your WiFi SSID";
   const char* pass         = "Your WiFi Password";
   const char* apiKey       = "Your OpenWeatherMap API Key";
   const char* lat          = "40.7128";        // Your latitude
   const char* lon          = "-74.0060";       // Your longitude
   const char* city         = "New York";       // Display name for your city
   const char* mqtt_host     = "";              // Optional: MQTT broker address
   const char* mqtt_user     = "";
   const char* mqtt_password = "";
   ```


### 4. Upload and Run

1. Connect your Inkplate 6 COLOR via USB
2. Open `inkplate_weather_dashboard.ino`
3. Click **Upload** (or press Ctrl+U / Cmd+U)
4. The device will connect to WiFi, fetch weather data, and display it on screen
5. After displaying, it enters deep sleep and wakes on the schedule below

#### Using PlatformIO

`platformio.ini` pins compatible versions of the board support and libraries, so you can skip the Arduino IDE setup:

```bash
pio run -t upload
pio device monitor
```

## Sleep Schedule

The device uses an adaptive refresh schedule to conserve battery:

| Time Window | Behavior |
|---|---|
| 10 PM – 6 AM | Sleeps until 6 AM |
| 6 AM – 9 AM | Refreshes every 1 hour |
| 9 AM – 10 PM | Refreshes every 2 hours |

## Home Assistant Reporting (Optional)

A warning indicator appears on screen when the battery drops below 20%. The device can also report its status to Home Assistant over MQTT each time it wakes: battery level and voltage, Wi-Fi signal, last weather update, weather status, failed reports and restart reason.

To enable:

1. Set up the [MQTT integration](https://www.home-assistant.io/integrations/mqtt/) in Home Assistant and create a login for the device on your broker
2. Set `mqtt_host`, `mqtt_user` and `mqtt_password` in `secrets.h`

A **Weather Inkplate** device then appears in Home Assistant automatically. Its sensors become unavailable after 10 hours without a report. Leave `mqtt_host` empty to disable this feature.

## Project Structure

```
├── Inkplate6COLOR_Hourly_Weather_Station.ino    # Main sketch
├── Network.h / Network.cpp                      # WiFi, API, and HA communication
├── WeatherData.h                                # Data structures
├── icons.h                                      # Weather icon definitions
├── iconConvertColor.py                          # Icon conversion utility
├── secrets.example.h                            # Configuration template
└── secrets.h                                    # Your credentials (not committed)
```

## How It Works

1. **Boot & WiFi Connection** — On startup, the device connects to your WiFi network
2. **Fetch Weather Data** — Makes a request to the OpenWeatherMap One Call API 3.0
3. **Parse & Store** — Extracts current conditions and 5-hour forecast; data is stored in RTC memory across sleep cycles
4. **Render Display** — Draws weather icons, temperatures, and forecast information
5. **Deep Sleep** — Enters low-power sleep until the next scheduled refresh

## Customizing Weather Icons

Weather icons are pre-converted to binary files for the Inkplate 6 COLOR. To use different icons:

1. Install PIL (Pillow): `pip install Pillow`
2. Place your PNG/JPG images in the `icons` directory
3. Convert at 150×150 for the main icon:
   ```bash
   python3 iconConvertColor.py --size 150 --indir ./icons --outdir ./binary_Icons
   ```
4. Convert at 50×50 for the hourly forecast icons:
   ```bash
   python3 iconConvertColor.py --size 50 --postfix "_small" --indir ./icons --outdir ./binary_Icons
   ```
5. Update `icons.h` to include the new headers and recompile

The script automatically quantizes colors to the 7-color Inkplate palette (black, white, green, blue, red, yellow, orange).

## Dependencies

- **Inkplate Arduino Library** — Display driver and utilities
- **ArduinoJson v6** — JSON parsing
- **PubSubClient** — MQTT reporting
- **PIL (Pillow)** — Python image processing for icon conversion (only needed if customizing icons)

## License

MIT License — see [LICENSE](LICENSE) for details.
