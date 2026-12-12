#pragma once
#include <stdbool.h>
#include "esp_err.h"

/* BLE peripheral (NimBLE):
 *  - Advertises as "DeepPulse", soliciting ANCS so iOS offers it, and exposing the
 *    DeepPulse GATT service for the Android companion app.
 *  - Bonding with Just Works (no display/keyboard on the device). Bonds in NVS.
 *  - One phone at a time.
 * Protocol for the Android app: docs/ble_protocol.md */

typedef enum {
    DP_PEER_NONE = 0,      /* not connected */
    DP_PEER_PENDING,       /* connected, identifying */
    DP_PEER_IOS,           /* ANCS ready */
    DP_PEER_ANDROID,       /* no ANCS; companion app wrote to our service */
    DP_PEER_UNKNOWN,       /* no ANCS and no companion data yet */
} dp_peer_t;

#define DP_FW_VERSION    "0.3.2"
#define DP_PROTO_VERSION 1

esp_err_t dp_ble_init(void);
dp_peer_t dp_ble_peer(void);
const char *dp_ble_peer_str(dp_peer_t p);
bool dp_ble_encrypted(void);
int dp_ble_bond_count(void);
/* Disconnects and deletes every stored bond. */
esp_err_t dp_ble_forget_all(void);
