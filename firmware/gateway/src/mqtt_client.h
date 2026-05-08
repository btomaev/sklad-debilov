#ifndef MQTT_CLIENT_H
#define MQTT_CLIENT_H

#include "config.h"

void mqtt_init();
void mqtt_loop();
void mqtt_publish_data(SensorPayload *payload);

#endif // MQTT_CLIENT_H