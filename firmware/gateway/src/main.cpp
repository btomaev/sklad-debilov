/**
 * @file main.cpp
 * @author Gemini Code Assist
 * @brief Firmware for the ESP-NOW to MQTT Gateway.
 * @version 0.1
 * @date 2024-05-21
 *
 * @copyright Copyright (c) 2024
 *
 * @details This firmware receives sensor data from measurement nodes via
 * ESP-NOW, serializes it into a JSON object, and publishes it to an
 * MQTT broker.
 */

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <WiFiManager.h>
#include <ArduinoOTA.h>
#include "config.h"

// --- Configuration ---
// These will be populated by WiFiManager
char mqtt_server[40];
char mqtt_port_str[6];
char pmk_key_str[17];

/** @brief Onboard LED pin for status indication. */
#define STATUS_LED 2

enum SystemState {
    STATE_BOOTING,
    STATE_WIFI_CONNECTING,
    STATE_MQTT_CONNECTING,
    STATE_ALL_OK,
    STATE_OTA_UPDATE
};
SystemState currentState = STATE_BOOTING;

// --- Global Objects ---
WiFiClient espClient;
PubSubClient client(espClient);
bool shouldSaveConfig = false;
unsigned long lastPacketTime = 0;

/**
 * @brief Structure to hold sensor data.
 * @details This structure is received over ESP-NOW. It must be identical
 * on both the sender (node) and receiver (gateway).
 */
typedef struct SensorData {
    float temperature;
    float humidity;
    float pressure;
    float gas_resistance;
    int co2_ppm;
    uint16_t pm25;
    uint16_t pm10;
} SensorData;

/**
 * @brief Callback function that will be executed when data is received.
 * @param mac MAC address of the sender.
 * @param incomingData Pointer to the incoming data.
 * @param len Length of the incoming data.
 */
void OnDataRecv(const uint8_t *mac, const uint8_t *incomingData, int len) {
    // Mark that we have received a packet
    lastPacketTime = millis();

    // Check if the peer is already known. If not, add it dynamically.
    if (!esp_now_is_peer_exist(mac)) {
        Serial.print("New peer found: ");
        // Add peer with encryption
        esp_now_peer_info_t peerInfo = {};
        memcpy(peerInfo.peer_addr, mac, 6);
        peerInfo.channel = 0;
        peerInfo.encrypt = true;
        memcpy(peerInfo.lmk, pmk_key_str, 16);
        if (esp_now_add_peer(&peerInfo) != ESP_OK) {
            Serial.println("Failed to add peer");
            return;
        }
        Serial.println("Peer added successfully.");
    }

    SensorData data;
    memcpy(&data, incomingData, sizeof(data));

    char macStr[18];
    snprintf(macStr, sizeof(macStr), "%02x:%02x:%02x:%02x:%02x:%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    Serial.print("Packet received from: ");
    Serial.println(macStr);

    // Create a JSON document
    StaticJsonDocument<384> doc;
    doc["node_mac"] = macStr;
    doc["temperature"] = data.temperature;
    doc["humidity"] = data.humidity;
    doc["pressure"] = data.pressure;
    doc["gas_resistance"] = data.gas_resistance;
    doc["co2_ppm"] = data.co2_ppm;
    doc["pm25"] = data.pm25;
    doc["pm10"] = data.pm10;


    char buffer[384];
    size_t n = serializeJson(doc, buffer);

    // Publish to MQTT
    if (client.connected()) {
        if (client.publish(mqtt_topic, buffer, n)) {
            Serial.println("Published to MQTT topic");
        } else {
            Serial.println("MQTT publish failed");
        }
    } else {
        Serial.println("MQTT client not connected. Cannot publish.");
    }
}

/**
 * @brief Callback notifying us of the need to save configuration.
 */
void saveConfigCallback() {
    Serial.println("Should save config");
    shouldSaveConfig = true;
}

/**
 * @brief Sets up WiFi and MQTT configuration via a captive portal.
 */
void setup_config_portal() {
    currentState = STATE_WIFI_CONNECTING;
    WiFiManager wm;

    // Set config save callback
    wm.setSaveConfigCallback(saveConfigCallback);

    // Add custom parameters for MQTT
    WiFiManagerParameter custom_mqtt_server("server", "MQTT Server", MQTT_SERVER_DEFAULT, 40);
    WiFiManagerParameter custom_mqtt_port("port", "MQTT Port", MQTT_PORT_DEFAULT, 6);
    WiFiManagerParameter custom_pmk_key("pmk", "ESP-NOW Key (16 chars)", PMK_KEY_DEFAULT, 17);
    wm.addParameter(&custom_mqtt_server);
    wm.addParameter(&custom_mqtt_port);
    wm.addParameter(&custom_pmk_key);

    // Fetches SSID and pass and tries to connect
    // if it does not connect it starts an access point with the name "AutoConnectAP"
    if (!wm.autoConnect("AQMon-Gateway-Setup")) {
        Serial.println("Failed to connect and hit timeout");
        ESP.restart();
    }

    // Read the values
    strcpy(mqtt_server, custom_mqtt_server.getValue());
    strcpy(mqtt_port_str, custom_mqtt_port.getValue());
    strcpy(pmk_key_str, custom_pmk_key.getValue());

    Serial.println("WiFi connected!");
    Serial.print("Gateway IP: ");
    Serial.println(WiFi.localIP());
    Serial.print("MQTT Server: ");
    Serial.println(mqtt_server);
}
/**
 * @brief Configures and starts Over-The-Air (OTA) update service.
 */
void setup_ota() {
    ArduinoOTA.setHostname("aqmon-gateway");
    ArduinoOTA.onStart([]() {
        currentState = STATE_OTA_UPDATE;
        String type;
        if (ArduinoOTA.getCommand() == U_FLASH)
            type = "sketch";
        else // U_SPIFFS
            type = "filesystem";
        Serial.println("Start updating " + type);
    }).onEnd([]() {
        Serial.println("\nEnd");
    }).onProgress([](unsigned int progress, unsigned int total) {
        Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
    }).onError([](ota_error_t error) {
        Serial.printf("Error[%u]: ", error);
        if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed");
        else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed");
        else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed");
        else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed");
        else if (error == OTA_END_ERROR) Serial.println("End Failed");
    });
    ArduinoOTA.begin();
    Serial.println("OTA Ready");
}

/**
 * @brief Handles the status LED blinking patterns.
 */
void handle_led_status() {
    static unsigned long lastToggle = 0;
    unsigned long interval = 1000;

    switch (currentState) {
        case STATE_WIFI_CONNECTING:
            interval = 250; // Fast blink
            break;
        case STATE_MQTT_CONNECTING:
            interval = 500; // Medium blink
            break;
        case STATE_ALL_OK:
            // "Heartbeat" blink when a packet is received
            if (millis() - lastPacketTime < 100) {
                digitalWrite(STATUS_LED, HIGH);
            } else {
                digitalWrite(STATUS_LED, LOW);
            }
            return; // Exit function, no timed toggle needed
        case STATE_OTA_UPDATE:
            interval = 50; // Very fast blink
            break;
        default:
            digitalWrite(STATUS_LED, LOW); // Off by default
            return;
    }

    if (millis() - lastToggle > interval) {
        digitalWrite(STATUS_LED, !digitalRead(STATUS_LED));
        lastToggle = millis();
    }
}

/**
 * @brief Reconnects to the MQTT broker if the connection is lost.
 */
void reconnect_mqtt() {
    currentState = STATE_MQTT_CONNECTING;
    while (!client.connected()) {
        Serial.print("Attempting MQTT connection...");
        if (client.connect("AQMonGateway")) {
            Serial.println("connected");
        } else {
            Serial.print("failed, rc=");
            Serial.print(client.state());
            Serial.println(" try again in 5 seconds");
            delay(5000);
        }
    }
}

void setup() {
    Serial.begin(115200);
    pinMode(STATUS_LED, OUTPUT);
    digitalWrite(STATUS_LED, HIGH); // LED on during boot

    setup_config_portal();

    client.setServer(mqtt_server, atoi(mqtt_port_str));

    // ESP-NOW must be initialized after WiFi.
    WiFi.mode(WIFI_STA);
    if (esp_now_init() != ESP_OK) {
        Serial.println("Error initializing ESP-NOW");
        return;
    }

    // Set the PMK for encryption
    if (esp_now_set_pmk((uint8_t *)pmk_key_str) != ESP_OK) {
        Serial.println("Error setting PMK");
    }

    esp_now_register_recv_cb(OnDataRecv);

    setup_ota();

    digitalWrite(STATUS_LED, LOW); // LED off after boot
}

void loop() {
    ArduinoOTA.handle();

    if (!client.connected()) {
        // Check WiFi connection first
        if (WiFi.status() != WL_CONNECTED) {
            Serial.println("WiFi disconnected. Trying to reconnect...");
            currentState = STATE_WIFI_CONNECTING;
            // WiFiManager should handle this, or we can force a reconnect.
        } else {
            reconnect_mqtt();
        }
    } else {
        currentState = STATE_ALL_OK;
    }

    client.loop();
    handle_led_status();
}
        reconnect_mqtt();
    }
    client.loop();
}