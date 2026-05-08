/**
 * @file sensors.cpp
 * @brief Реализация функций опроса сенсоров.
 */
#include "sensors.h"
#include <Wire.h>
#include <MHZ19.h>
#include <SoftwareSerial.h>
#include <Adafruit_BME680.h>

MHZ19 myMHZ19;
SoftwareSerial mySerial(MHZ19_RX, MHZ19_TX);
Adafruit_BME680 bme; 

void sensors_init() {
    // Инициализация MH-Z19
    mySerial.begin(9600);
    myMHZ19.begin(mySerial);
    myMHZ19.autoCalibration(false);

    // Инициализация BME680
    if (!bme.begin()) {
        Serial.println("Could not find a valid BME680 sensor, check wiring!");
    } else {
        bme.setTemperatureOversampling(BME680_OS_8X);
        bme.setHumidityOversampling(BME680_OS_2X);
    }
}

void sensors_read(SensorPayload *payload) {
    payload->co2 = myMHZ19.getCO2();
    if (bme.performReading()) {
        payload->temperature = bme.temperature;
        payload->humidity = bme.humidity;
        payload->voc_gas = bme.gas_resistance / 1000.0; // kOhms
    }
}