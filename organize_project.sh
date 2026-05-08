#!/bin/bash

BASE_DIR="/home/fox/dev/AQMon"

echo "Переходим в директорию проекта: $BASE_DIR"
cd "$BASE_DIR" || exit 1

echo "Создаем структуру директорий..."
mkdir -p mosquitto
mkdir -p firmware/node/src
mkdir -p firmware/gateway/src
mkdir -p server/app

echo "Перемещаем файлы инфраструктуры (MQTT)..."
[ -f "mosquitto.conf" ] && mv mosquitto.conf mosquitto/

echo "Перемещаем файлы прошивки шлюза (ESP32)..."
# Согласно текущим файлам, config.h, platformio.ini и main.cpp в корне относятся к шлюзу
[ -f "platformio.ini" ] && mv platformio.ini firmware/gateway/
[ -f "config.h" ] && mv config.h firmware/gateway/src/
[ -f "main.cpp" ] && mv main.cpp firmware/gateway/src/
[ -f "mqtt_client.h" ] && mv mqtt_client.h firmware/gateway/src/
[ -f "mqtt_client.cpp" ] && mv mqtt_client.cpp firmware/gateway/src/
[ -f "espnow_rx.h" ] && mv espnow_rx.h firmware/gateway/src/
[ -f "espnow_rx.cpp" ] && mv espnow_rx.cpp firmware/gateway/src/

echo "Перемещаем файлы прошивки ноды (ESP8266)..."
# Файлы config.h, platformio.ini и main.cpp для ноды уже лежат в firmware/node/src/
[ -f "sensors.h" ] && mv sensors.h firmware/node/src/
[ -f "sensors.cpp" ] && mv sensors.cpp firmware/node/src/
[ -f "espnow_comm.h" ] && mv espnow_comm.h firmware/node/src/
[ -f "espnow_comm.cpp" ] && mv espnow_comm.cpp firmware/node/src/

echo "Перемещаем файлы сервера (FastAPI + Backend)..."
[ -f "Dockerfile" ] && mv Dockerfile server/
[ -f "requirements.txt" ] && mv requirements.txt server/
[ -f "database.py" ] && mv database.py server/app/
[ -f "models.py" ] && mv models.py server/app/
[ -f "mqtt_worker.py" ] && mv mqtt_worker.py server/app/
[ -f "main.py" ] && mv main.py server/app/

echo "Организация файлов завершена!"
echo ""
echo "Файлы docker-compose.yml и README.md оставлены в корневой директории."
echo "Для проверки структуры выполните команду 'tree' или 'ls -R'."