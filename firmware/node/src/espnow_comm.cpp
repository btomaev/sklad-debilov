/**
 * @file espnow_comm.cpp
 * @brief Реализация протокола связи ESP-NOW.
 */
#include "espnow_comm.h"
#include <ESP8266WiFi.h>
#include <espnow.h>

/**
 * @brief Callback-функция, вызываемая после попытки отправки пакета.
 */
void OnDataSent(uint8_t *mac_addr, uint8_t sendStatus) {
    Serial.print("Last Packet Send Status: ");
    Serial.println(sendStatus == 0 ? "Delivery Success" : "Delivery Fail");
}

void espnow_init() {
    WiFi.mode(WIFI_STA);
    if (esp_now_init() != 0) {
        Serial.println("Error initializing ESP-NOW");
        return;
    }
    esp_now_set_self_role(ESP_NOW_ROLE_CONTROLLER);
    esp_now_register_send_cb(OnDataSent);
    esp_now_add_peer((uint8_t *)GATEWAY_MAC, ESP_NOW_ROLE_SLAVE, 1, NULL, 0);
}

void espnow_send_data(SensorPayload *payload) {
    String mac = WiFi.macAddress();
    mac.toCharArray(payload->node_id, sizeof(payload->node_id));
    esp_now_send((uint8_t *)GATEWAY_MAC, (uint8_t *)payload, sizeof(SensorPayload));
}