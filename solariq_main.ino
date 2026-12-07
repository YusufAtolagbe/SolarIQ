/*
 Code for solar iq, the user inputs the option of how often he/she gets a post request(time delay),the
 user also has option to input the panel Area and Panel efficiency. The code then receives these parameters and then do its stuff.
 during time delays abve 30 seconds, the device goes into deepsleep until next event time. 
 The code caculates expcted power using lux value calculated from a light sensor and compares this to the actual power the sensor
 receives to calculate the panel's efficiency. If the panel is inefficient,  then it's loosing power. The device sends the lux value(float),
 voltage(float), current(float), actual power(float), expected power(float), ratio(float), sensor1(bool) and sensor2 status( bool) to a 
 web dashboard api using http request. 
*/

///////////INNCLUDES//////////////////
#include <Wire.h>
#include <BH1750.h>
#include <INA226_WE.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <WiFiManager.h>         // ADDED → for automatic AP config portal
#include "esp_sleep.h"           // ADDED → for deep sleep

///////////DEFINES////////////////////
#define INA226_I2C_ADDR 0x40  
#define BH1750_I2C_ADDR 0x23  

//////////CONSTANTS//////////
// ===== WIFI CONFIG =====
const char* ssid = "u wan connect keh";
const char* password = "Sumayyah10";

//// API
const char* serverName = "https://solariq-d9ad0-default-rtdb.europe-west1.firebasedatabase.app/panels/panel-001.json";

////////API GET REQUEST PARAMETERS (UPDATED FROM DASHBOARD DATABASE)///////////////
float PANEL_AREA = 0.0;
float PANEL_EFFICIENCY = 0.0;
float DELAY = 0.0;

///API POST REQUEST PARAMETERS//
float lux;
float expected_power;
float actual_power;
float ratio;
float voltage;
float current;
bool sensor1 = true;
bool sensor2 = true;

/////OBJECTS AND INITIALIZATIONS
BH1750 lightMeter(BH1750_I2C_ADDR);
INA226_WE ina226 = INA226_WE(INA226_I2C_ADDR);

/////setup/////
void setup() {
  Serial.begin(115200);
  Wire.begin();

  ////////////////// WIFI MANAGER CONNECTION //////////////////
  WiFiManager wm;   // ADDED → create WiFiManager object

  if (!wm.autoConnect("solariqwifi.com")) {   // ADDED → creates hotspot if WiFi fails
    Serial.println("Initial connection failed.");

    Serial.println("Waiting 60 seconds to allow hotspot to be used...");
    unsigned long startAttemptTime = millis();

    while ((WiFi.status() != WL_CONNECTED) && (millis() - startAttemptTime < 60000)) {
      delay(500);
      Serial.print(".");
    }

    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("\nConnected successfully after waiting.");
    } 
    else {
      Serial.println("\nStill not connected. Restarting...");
      ESP.restart();
      delay(1000);
    }
  }

  Serial.println("\nConnected!");

  ////////////////// BH1750 //////////////////
  if (lightMeter.begin(BH1750::ONE_TIME_HIGH_RES_MODE)) {
    Serial.println("BH1750 Ready");
  } 
  else {
    sensor1 = false;
  }

  ////////////////// INA226 //////////////////
  if (!ina226.init()) {
    Serial.println("INA226 not found");
    sensor2 = false;
  }

  ina226.setAverage(INA226_AVERAGE_16);
  ina226.setConversionTime(INA226_CONV_TIME_1100);
  ina226.setMeasureMode(INA226_CONTINUOUS);
  ina226.waitUntilConversionCompleted();

  Serial.println("INA226 Ready");
}

///// LOOP/////
void loop() {

  get_data();

  lux = measure_lux();
  actual_power = ina226.getBusPower() / 1000.0;
  current = ina226.getCurrent_mA()/1000;
  voltage = ina226.getBusVoltage_V();

  expected_power = calculate_expected_power(lux);

  ratio = 0;
  if (expected_power > 0) {
    ratio = actual_power / expected_power;
  }

  Serial.println("==== Solar Data ====");
  Serial.println(lux);
  Serial.println(expected_power);
  Serial.println(actual_power);
  Serial.println(voltage);
  Serial.println(current);
  Serial.println(ratio);

  sendData(expected_power, actual_power, ratio, voltage, current);

  ////////////////// DEEP SLEEP LOGIC //////////////////
  if (DELAY > 30000) {   // ADDED → if delay is greater than 30 seconds

    Serial.println("Delay above 30 seconds.");
    Serial.println("Entering deep sleep...");

    esp_sleep_enable_timer_wakeup(DELAY * 1000);  
    // ADDED → convert milliseconds to microseconds

    esp_deep_sleep_start();   
    // ADDED → ESP sleeps and wakes after DELAY period
  }
  else {
    delay(DELAY);   // normal delay if under 30 seconds
  }
}

//////FUNCTIONS////////////////////////////////

///Measure lux value
float measure_lux() {   
  if (lightMeter.measurementReady()) {
    return lightMeter.readLightLevel();
  }
  return 0;
}

////calculate expeted power using lux
float calculate_expected_power(float lux) {
  return (lux / 12000000.0) * PANEL_AREA * PANEL_EFFICIENCY * 1000.0;
}

////// HTTP GET FUNCTION////////////////
void get_data(){

  ////////HTTP GET REQUEST//////////
  HTTPClient http;
  http.begin(serverName);

  int httpCode = http.GET();

  if (httpCode == 200) {
    String payload = http.getString();

    DynamicJsonDocument doc(1024);
    DeserializationError error = deserializeJson(doc, payload);

    if (error) {
      Serial.println("JSON parse failed");
      return;
    }

    PANEL_AREA = doc["panelArea"].as<float>();
    PANEL_EFFICIENCY = doc["panelEfficiency"].as<float>();
    DELAY = doc["reportingInterval"].as<float>() * 1000;

    Serial.println("==== CONFIG FROM API ====");
    Serial.println(PANEL_AREA);
    Serial.println(PANEL_EFFICIENCY);
    Serial.println(DELAY);

  } 
  else {
    Serial.println("Error: " + String(httpCode));
  }

  http.end();
}

////// HTTP POST(PATCH) FUNCTION////////////////
void sendData(float expected_power, float actual_power, float ratio, float voltage, float current) {

  const char* put_server = "https://solariq-d9ad0-default-rtdb.europe-west1.firebasedatabase.app/panels/panel-001/latest.json";

  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;

    http.begin(put_server);
    http.addHeader("Content-Type", "application/json");

    String jsonData = "{";
    jsonData += "\"expectedPower\":" + String(expected_power, 3) + ",";
    jsonData += "\"actualPower\":" + String(actual_power, 3) + ",";
    jsonData += "\"voltage\":" + String(voltage, 2) + ",";
    jsonData += "\"current\":" + String(current, 2) + ",";
    jsonData += "\"lux\":" + String(lux, 2) + ",";
    jsonData += "\"ratio\":" + String(ratio, 2);
    jsonData += "}";

    int httpResponseCode = http.PATCH(jsonData);

    Serial.print("HTTP Response: ");
    Serial.println(httpResponseCode);

    http.end();
  } 
  else {
    Serial.println("WiFi Disconnected");
  }
}
