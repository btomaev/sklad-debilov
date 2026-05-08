/**
 * @file espnow_comm.h
 * @brief Заголовочный файл для работы с протоколом ESP-NOW.
 */
#ifndef ESPNOW_COMM_H
#define ESPNOW_COMM_H

#include "config.h"

/**
 * @brief Инициализация интерфейса ESP-NOW.
 * Настраивает WiFi в режим Station и регистрирует пиры.
 */
void espnow_init();

/**
 * @brief Отправка структуры с данными на шлюз.
 * @param payload Указатель на структуру с данными сенсоров.
 */
void espnow_send_data(SensorPayload *payload);

#endif // ESPNOW_COMM_H