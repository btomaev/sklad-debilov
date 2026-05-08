#ifndef ESPNOW_RX_H
#define ESPNOW_RX_H

#include "config.h"

void espnow_rx_init();
bool espnow_has_data(SensorPayload *out_payload);

#endif // ESPNOW_RX_H