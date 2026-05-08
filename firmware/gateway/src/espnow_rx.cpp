#include "espnow_rx.h"
#include <esp_now.h>
#include <WiFi.h>

volatile bool data_ready = false;
SensorPayload rx_buffer;

void OnDataRecv(const uint8_t * mac, const uint8_t *incomingData, int len) {
    memcpy(&rx_buffer, incomingData, sizeof(SensorPayload));
    data_ready = true;
}

void espnow_rx_init() {
    WiFi.mode(WIFI_MODE_APSTA);
    if (esp_now_init() != ESP_OK) {
        Serial.println("Error initializing ESP-NOW");
        return;
    }
    esp_now_register_recv_cb(OnDataRecv);
}

bool espnow_has_data(SensorPayload *out_payload) {
    if (data_ready) {
        memcpy(out_payload, &rx_buffer, sizeof(SensorPayload));
        data_ready = false;
        return true;
    }
    return false;
}