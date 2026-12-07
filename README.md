# SolarIQ

**An ESP32 based solar panel efficiency monitor that measures sunlight and real power output, works out how efficiently your panel is performing, and sends the results to a live web dashboard.**

SolarIQ answers one simple question: *"Is my solar panel producing as much power as it should, given the sunlight it is receiving right now?"*

It does this by measuring the light hitting the panel (in lux), calculating how much power the panel is expected to produce from that light, measuring how much power it is actually producing, and comparing the two. If the actual power is much lower than the expected power, the panel is losing performance, which can point to dirt, shading, damage, ageing or wiring faults.

---

## Table of Contents

1. [Images](#images)
2. [Features](#features)
3. [How It Works](#how-it-works)
4. [Hardware Required](#hardware-required)
5. [Circuit and Wiring](#circuit-and-wiring)
6. [Software and Libraries](#software-and-libraries)
7. [Getting Started](#getting-started)
8. [Configuration](#configuration)
9. [Data Sent to the Dashboard](#data-sent-to-the-dashboard)
10. [Deep Sleep Behaviour](#deep-sleep-behaviour)
11. [Understanding the Ratio](#understanding-the-ratio)
12. [Code Structure](#code-structure)
13. [Troubleshooting](#troubleshooting)
14. [Known Limitations and Future Improvements](#known-limitations-and-future-improvements)
15. [copyright](#copyright)


---

## Images

### Final Device

<!-- Replace the path below with your own image once uploaded -->
![SolarIQ final device](images/final-device.jpg)

### Circuit Diagram

<!-- Replace the path below with your own image once uploaded -->
![SolarIQ circuit diagram](images/circuit.jpg)

---

## Features

* **Light measurement** using a BH1750 digital light sensor (lux).
* **Electrical measurement** of panel voltage, current and power using an INA226 power monitor.
* **Expected power calculation** based on the measured light, panel area and panel efficiency.
* **Efficiency ratio** between actual and expected power, so panel losses are easy to spot.
* **Remote configuration**: panel area, panel efficiency and reporting interval are fetched from the dashboard database, so you never have to reflash the device to change them.
* **WiFi setup portal** using WiFiManager. If the device cannot connect to a network, it creates its own hotspot so you can enter WiFi details from your phone or laptop.
* **Automatic deep sleep** for reporting intervals longer than 30 seconds, which saves a lot of power.
* **Sensor health flags** that record whether each sensor was detected at startup.
* **Live cloud dashboard** through HTTP requests to a Firebase Realtime Database.

---

## How It Works

Each reporting cycle follows this flow:

```
Wake up or boot
      |
      v
Connect to WiFi (WiFiManager)
      |
      v
GET settings from the dashboard API
(panel area, panel efficiency, reporting interval)
      |
      v
Read light level (BH1750)  ->  lux
Read power data (INA226)   ->  voltage, current, actual power
      |
      v
Calculate expected power from lux
Calculate ratio = actual power / expected power
      |
      v
Send all values to the dashboard (HTTP PATCH)
      |
      v
Delay if interval <= 30 s, or deep sleep if interval > 30 s
```

### The calculation

1. **Lux to expected power.** The sunlight reading is converted to an estimate of the power the panel should generate:

   ```
   expected_power = (lux / 12,000,000) x panel_area x panel_efficiency x 1000
   ```

   Here `panel_area` is the panel area in square metres and `panel_efficiency` is the rated efficiency of the panel. The constant converts lux into approximate solar irradiance, and the final factor puts the result in the same unit as the measured power.

2. **Actual power.** The INA226 measures the bus voltage and the current through its shunt resistor, and reports power directly.

3. **Ratio.**

   ```
   ratio = actual_power / expected_power
   ```

   If expected power is zero (for example at night), the ratio is set to 0 to avoid dividing by zero.

---

## Hardware Required

| Component | Purpose |
|-----------|---------|
| ESP32 development board | Main controller with WiFi and deep sleep support |
| BH1750 light sensor module | Measures light intensity in lux (I2C address `0x23`) |
| INA226 current and power monitor module | Measures voltage, current and power (I2C address `0x40`) |
| Solar panel | The panel being monitored |
| Load (resistor, battery or charge controller) | Gives the panel something to power so current flows |
| Jumper wires and breadboard or PCB | Connections |
| Enclosure (optional) | Protects the electronics outdoors |

> Make sure the INA226 module and shunt resistor are rated for the voltage and current of your panel.

---

## Circuit and Wiring

Both sensors share the same I2C bus on the ESP32. The code uses the default ESP32 I2C pins.

### I2C connections

| Sensor pin | ESP32 pin |
|------------|-----------|
| VCC | 3.3V |
| GND | GND |
| SDA | GPIO 21 |
| SCL | GPIO 22 |

Connect the SDA, SCL, VCC and GND of both the BH1750 and the INA226 to the same pins.

### INA226 power measurement

The INA226 must be placed **in series** with the panel and the load:

```
Solar panel (+) ---> INA226 VIN+ ---[shunt]---> INA226 VIN- ---> Load (+)
Solar panel (-) -----------------------------------------------> Load (-)
```

The INA226 bus voltage pin should be connected to the load side so it can read the panel voltage.

> Mount the BH1750 next to the panel, facing the sun at the same angle as the panel, so that the light it reads matches what the panel is receiving.

*See the circuit image in the [Images](#images) section for the full wiring used in this project.*

---

## Software and Libraries

Developed with the Arduino framework for the ESP32 (Arduino IDE or PlatformIO).

Install the following libraries:

| Library | Use |
|---------|-----|
| `Wire` (built in) | I2C communication |
| `BH1750` | Light sensor driver |
| `INA226_WE` | INA226 power monitor driver |
| `WiFi` (built in with ESP32 core) | WiFi connection |
| `HTTPClient` (built in with ESP32 core) | GET and PATCH requests |
| `ArduinoJson` | Parsing the configuration JSON |
| `WiFiManager` | WiFi setup portal |
| `esp_sleep.h` (built in with ESP32 core) | Deep sleep |

---

## Getting Started

### 1. Clone the repository

```bash
git clone https://github.com/<your-username>/<your-repo-name>.git
```

### 2. Install the ESP32 board package and libraries

In the Arduino IDE, install the **ESP32** board package from the Boards Manager, then install the libraries listed above from the Library Manager.

### 3. Set up your dashboard database

The device reads its settings from one endpoint and writes readings to another. Set up your Firebase Realtime Database (or your own API) so that:

* The settings endpoint returns JSON with `panelArea`, `panelEfficiency` and `reportingInterval`.
* The readings endpoint accepts a PATCH request with the measurement fields.

### 4. Edit the code

Set the API address used to fetch settings:

```cpp
const char* serverName = "https://your-settings-endpoint.json";
```

Update the readings endpoint inside `sendData()` to point at your own database:

```cpp
const char* put_server = "yourdb";
```

### 5. Upload

Select your ESP32 board and port, then upload the sketch.

### 6. Connect to WiFi

On first boot, the device creates a WiFi hotspot named **`solariqwifi.com`**.

1. Connect to that hotspot with your phone or laptop.
2. A configuration page opens automatically (or go to `192.168.4.1`).
3. Choose your home or site WiFi network and enter the password.
4. The device saves the details, connects, and begins reporting.

If the connection fails, the device waits 60 seconds so the hotspot can be used, then restarts and tries again.

---

## Configuration

All tunable settings come from the dashboard, so you can change them at any time without touching the device.

| Setting | JSON key | Unit | Description |
|---------|----------|------|-------------|
| Panel area | `panelArea` | square metres | Surface area of the solar panel |
| Panel efficiency | `panelEfficiency` | as used in the formula | Rated efficiency of the panel |
| Reporting interval | `reportingInterval` | seconds | How often the device measures and reports |

Example settings response:

```json
{
  "panelArea": 0.5,
  "panelEfficiency": 0.18,
  "reportingInterval": 60
}
```

The reporting interval is converted to milliseconds inside the code.

---

## Data Sent to the Dashboard

Each cycle the device sends a PATCH request with this JSON:

```json
{
  "expectedPower": 12.345,
  "actualPower": 10.234,
  "voltage": 17.85,
  "current": 0.57,
  "lux": 54000.00,
  "ratio": 0.83
}
```

| Field | Type | Description |
|-------|------|-------------|
| `lux` | float | Light level measured by the BH1750 |
| `voltage` | float | Panel bus voltage in volts |
| `current` | float | Panel current in amps |
| `actualPower` | float | Power measured by the INA226 |
| `expectedPower` | float | Power the panel should produce for the measured light |
| `ratio` | float | `actualPower / expectedPower` |

The sensor status flags (`sensor1` for the BH1750 and `sensor2` for the INA226) are tracked in the firmware and can be added to the payload to show sensor health on the dashboard.

---

## Deep Sleep Behaviour

To save energy, the device chooses how to wait based on the reporting interval:

* **30 seconds or less:** the device stays awake and uses a normal `delay()`.
* **More than 30 seconds:** the device enters ESP32 deep sleep and wakes automatically when the interval is over. On waking it restarts, reconnects to WiFi, fetches fresh settings, measures and reports again.

This makes long interval monitoring suitable for battery powered or solar powered installations.

---

## Understanding the Ratio

| Ratio | Meaning |
|-------|---------|
| Close to 1.0 | The panel is performing as expected |
| 0.7 to 0.9 | Slight loss, possibly dust, partial shading or high panel temperature |
| Below 0.7 | Significant loss, worth inspecting the panel, connections and cleanliness |
| 0 | No expected power (very low light or night), or no reading available |

These ranges are a rough guide. Real values depend on temperature, panel angle, the load connected, and how well the lux conversion matches your panel type.

---

## Code Structure

| Function | Description |
|----------|-------------|
| `setup()` | Starts serial and I2C, connects WiFi through WiFiManager, initialises both sensors |
| `loop()` | Fetches settings, takes measurements, calculates results, sends data, then delays or sleeps |
| `measure_lux()` | Reads the light level from the BH1750 |
| `calculate_expected_power()` | Converts lux, panel area and efficiency into expected power |
| `get_data()` | HTTP GET request that loads panel area, efficiency and interval from the dashboard |
| `sendData()` | HTTP PATCH request that uploads measurements to the dashboard |

---

## Troubleshooting



**`BH1750` or `INA226 not found` message.**
Check SDA and SCL wiring, the 3.3V supply, and that the I2C addresses match (`0x23` and `0x40`).

**Lux always reads 0.**
Confirm the BH1750 is wired correctly and is not covered. The sensor is used in one time high resolution mode, so it needs a fresh measurement each cycle.

**Ratio is always 0.**
The settings fetch may have failed, leaving panel area or efficiency at 0. Check the settings endpoint and the serial monitor output.

**HTTP errors in the serial monitor.**
Check the endpoint URLs, your internet connection, and the database access rules.

**Current reads zero.**
Make sure the INA226 is wired in series with the load and that the load is actually drawing current.

---

## Known Limitations and Future Improvements

* The lux to irradiance conversion is an approximation and varies with the light source and spectrum. Calibrating against a reference solar meter will improve accuracy.
* Panel temperature is not measured. Adding a temperature sensor would allow temperature compensation.
* Add the sensor status flags to the data payload.
* Add alerts (email or push notification) when the ratio drops below a threshold.
* Support multiple panels with unique IDs.
* Store readings locally when WiFi is unavailable.

---

## Known Limitations and Future Improvements

* Copyright (c) 2026 Atolagbe Yusuf. All Rights Reserved. No part of this repository may be used, copied, modified, or distributed without explicit written permission from the author.

---

