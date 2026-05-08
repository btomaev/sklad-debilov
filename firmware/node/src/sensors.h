/**
 * @file sensors.h
 * @brief Заголовочный файл для работы с сенсорами BME680 и MH-Z19.
 */
#ifndef SENSORS_H
#define SENSORS_H

#include "config.h"

/**
 * @brief Инициализация всех подключенных сенсоров (Шина I2C и UART).
 */
void sensors_init();

/**
 * @brief Считывание актуальных данных с датчиков и заполнение структуры.
 * @param payload Указатель на структуру Payload, куда будут записаны данные.
 */
void sensors_read(SensorPayload *payload);

#endif // SENSORS_H