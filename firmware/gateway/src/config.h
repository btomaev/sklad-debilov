/**
 * @file config.h
 * @author Gemini Code Assist
 * @brief Configuration file for the AQMon Gateway.
 * @version 0.2
 * @date 2024-05-21
 *
 * @copyright Copyright (c) 2024
 */

#pragma once

// --- MQTT Configuration ---
/** @brief Default MQTT Broker IP if not set by WiFiManager. */
const char* MQTT_SERVER_DEFAULT = "192.168.1.100";
/** @brief Default MQTT Broker Port if not set by WiFiManager. */
const char* MQTT_PORT_DEFAULT = "1883";
/** @brief MQTT topic to publish data to. */
const char* MQTT_TOPIC = "aqmon/data";

// --- ESP-NOW Configuration ---
/** @brief Default 16-byte ESP-NOW Primary Master Key (PMK). */
const char* PMK_KEY_DEFAULT = "ThisIsAKey12345";