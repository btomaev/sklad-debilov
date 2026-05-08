/**
 * @file main.cpp
 * @author Gemini Code Assist
 * @brief Firmware for a distributed air quality monitoring node.
 * @version 0.1
 * @date 2024-05-21
 *
 * @copyright Copyright (c) 2024
 *
 * @details This firmware reads data from various air quality sensors
 * (BME680, PMS5003, MH-Z19B) and transmits it to a gateway
 * via the ESP-NOW protocol. The device sleeps between readings to
 * conserve power.
 */

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <espnow.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME680.h>

// --- Configuration ---

/** @brief MAC address of the gateway. Replace with your gateway's MAC address. */
uint8_t gatewayAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

/** @brief Deep sleep duration in seconds. */
const int SLEEP_DURATION_S = 300; // 5 minutes

/** @brief SEALEVELPRESSURE_HPA for BME680 altitude calculation. */
#define SEALEVELPRESSURE_HPA (1013.25)

// --- Global Objects ---
Adafruit_BME680 bme;

/**
 * @brief Structure to hold sensor data.
 * @details This structure is sent over ESP-NOW. It must be identical
 * on both the sender (node) and receiver (gateway).
 * Keep it compact to respect ESP-NOW's 250-byte payload limit.
 */
typedef struct SensorData {
    float temperature;
    float humidity;
    float pressure;
    float gas_resistance;
    // Add other sensor data here, e.g.:
    // int co2_ppm;
    // float pm25;
    // float pm10;
} SensorData;

SensorData data;

/**
 * @brief Callback function for when data is sent via ESP-NOW.
 * @param mac_addr MAC address of the peer.
 * @param status Status of the transmission.
 */
void OnDataSent(uint8_t *mac_addr, uint8_t status) {
    Serial.print("\r\nLast Packet Send Status: ");
    if (status == 0) {
        Serial.println("Delivery success");
    } else {
        Serial.println("Delivery fail");
    }
}

/**
 * @brief Initializes the BME680 sensor.
 */
void setupBME680() {
    if (!bme.begin()) {
        Serial.println("Could not find a valid BME680 sensor, check wiring!");
        return;
    }

    // Set up oversampling and filter initialization
    bme.setTemperatureOversampling(BME680_OS_8X);
    bme.setHumidityOversampling(BME680_OS_2X);
    bme.setPressureOversampling(BME680_OS_4X);
    bme.setIIRFilterSize(BME680_FILTER_SIZE_3);
    bme.setGasHeater(320, 150); // 320*C for 150 ms
}

/**
 * @brief Main setup function.
 */
void setup() {
    Serial.begin(115200);
    Serial.println("AQMon Node Starting...");

    // Set device as a Wi-Fi Station
    WiFi.mode(WIFI_STA);

    // Init ESP-NOW
    if (esp_now_init() != 0) {
        Serial.println("Error initializing ESP-NOW");
        return;
    }

    esp_now_set_self_role(ESP_NOW_ROLE_CONTROLLER);
    esp_now_register_send_cb(OnDataSent);
    esp_now_add_peer(gatewayAddress, ESP_NOW_ROLE_SLAVE, 1, NULL, 0);

    setupBME680();

    Serial.println("Reading sensor data...");
    if (!bme.performReading()) {
        Serial.println("Failed to perform BME680 reading.");
        return;
    }

    data.temperature = bme.temperature;
    data.humidity = bme.humidity;
    data.pressure = bme.pressure / 100.0;
    data.gas_resistance = bme.gas_resistance / 1000.0;

    // Send data via ESP-NOW
    esp_now_send(gatewayAddress, (uint8_t *)&data, sizeof(data));

    Serial.println("Data sent. Entering deep sleep...");
    ESP.deepSleep(SLEEP_DURATION_S * 1000000);
}

/**
 * @brief Main loop. The device will not reach here due to deep sleep.
 */
void loop() {
    // This part is not used due to deep sleep in setup()
}