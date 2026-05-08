# Distributed Air Quality Monitoring System for Industrial Facilities

This document provides a complete description of the hardware and software solutions for building a scalable air quality monitoring system based on ESP8266/ESP32 microcontrollers, the ESP-NOW protocol, and the Grafana/PostgreSQL stack.

---

## 1. System Architecture
The system is built on a hierarchical principle:
1.  **Measurement Nodes**: Collect data from sensors and transmit it using the ESP-NOW protocol. These are low-power devices placed at various points.
2.  **Repeaters (Optional)**: Nodes that forward data "in a chain" to extend the coverage area of the ESP-NOW network.
3.  **Gateways**: Receive data from the ESP-NOW network and relay it to the IP network (Wi-Fi/Ethernet) via the MQTT protocol.
4.  **Central Server**: Processes the data, stores it in a database, and provides an interface for visualization and alerting.

```
[Node] --(ESP-NOW)--> [Node] --(ESP-NOW)--> [Gateway] --(MQTT over Wi-Fi/Eth)--> [MQTT Broker]
                                                                                    |
                                                                                    V
                                                                    [Backend] -> [Database]
                                                                                    ^
                                                                                    |
                                                                                [Grafana]
```

---

## 2. Hardware Solutions

### 2.1. Microcontrollers
*   **ESP8266 (NodeMCU / Wemos D1 Mini)**: The primary platform for measurement nodes. Chosen for its low cost, ESP-NOW support, and sufficient performance for sensor interfacing.
*   **ESP32 (DevKit / WT32-ETH01)**: Recommended for use as gateways. It has dual cores to separate communication and processing tasks, and the WT32-ETH01 version offers Ethernet for a reliable server connection.

### 2.2. Sensors and Measurement Modules
*   **Carbon Dioxide (CO2)**: MH-Z19B (infrared NDIR sensor).
*   **Particulate Matter (PM2.5/PM10)**: PMS5003 or SDS011 (laser-based dust sensors).
*   **Volatile Organic Compounds (VOC) & Climate**: BME680 (4-in-1: temperature, humidity, pressure, air quality index).
*   **Other Gases**: MQ-series sensors (e.g., MQ-7 for Carbon Monoxide).

---

## 3. Software Stack

### 3.1. Firmware
*   **Development Environment**: PlatformIO within VS Code.
*   **Framework**: Arduino Core for ESP8266/ESP32.
*   **Key Libraries**:
    *   `espnow.h`: For direct peer-to-peer communication.
    *   `PubSubClient`: For MQTT communication on the gateway.
    *   `ArduinoJson`: For serializing data into JSON format for server transmission.
    *   `WiFiManager`: To create a Captive Portal for initial node configuration (Wi-Fi credentials, encryption keys).

### 3.2. Communication Protocols
*   **Radio Layer**: ESP-NOW. For implementing the "chain" of repeaters, a custom routing layer can be added where each packet contains the MAC address of the target gateway and intermediate hops.
*   **Transport Layer**: MQTT (via the gateway). This allows for easy scaling of the number of gateways and decouples the sensor network from the backend.
*   **Security**: Utilizes built-in ESP-NOW encryption (AES-128). The keys (PMK/LMK) are provisioned to the node during its initial setup.

---

## 4. Server and Database

### 4.1. Infrastructure
*   **Containerization**: Docker & Docker Compose to orchestrate all services.
*   **MQTT Broker**: Eclipse Mosquitto - a lightweight and reliable broker for receiving messages from gateways.
*   **Backend**: A Python application (e.g., using FastAPI) that subscribes to MQTT topics, parses the messages, and writes them to the database.

### 4.2. Data Storage
*   **PostgreSQL**: The core RDBMS for storing metadata (building structure, node locations, sensor configurations).
*   **TimescaleDB**: A PostgreSQL extension for efficiently handling time-series data. It enables fast analytical queries over large time periods.

---

## 5. Visualization and Monitoring
*   **Grafana**: The primary platform for dashboards.
    *   **Map Plugins**: *Geomap* or similar plugins to display data on a building floor plan.
    *   **Alerting**: Configuration of alerts to be sent to Slack, Telegram, or Email when concentration thresholds are exceeded.

---

## 6. Management and Provisioning
*   **Node Onboarding**: On first boot, a node enters Access Point (AP) mode. A technician connects to it via a web interface (Captive Portal) to provide its configuration (Wi-Fi credentials for the gateway, ESP-NOW keys, location metadata).
*   **Inventory Management**: The PostgreSQL database maintains a table linking MAC addresses to their physical location (e.g., floor, X/Y coordinates) and the types of sensors installed.

---

## 7. Project Structure

```
/
├── firmware/
│   ├── measurement_node/
│   │   ├── platformio.ini
│   │   └── src/main.cpp
│   └── gateway/
│       ├── platformio.ini
│       └── src/main.cpp
├── server/
│   ├── docker-compose.yml
│   ├── backend/
│   │   ├── Dockerfile
│   │   ├── main.py
│   │   └── requirements.txt
│   └── db/
│       └── init.sql
└── README.md
```