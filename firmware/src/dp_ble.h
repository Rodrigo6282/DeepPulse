#pragma once
#include <stdbool.h>
#include "esp_err.h"

/* BLE peripheral (NimBLE):
 *  - Advertises as "DeepPulse", soliciting ANCS so iOS offers it, and exposing the
 *    DeepPulse GATT service for the Android companion app.
 *  - Bonding with Just Works (no display/keyboard on the device). Bonds in NVS.
 *  - Up to two phones at once (CONFIG_BT_NIMBLE_MAX_CONNECTIONS): typically an
 *    iPhone using ANCS and an Android phone using the companion app.
 * Protocol for the Android app: docs/ble_protocol.md */

typedef enum {
    DP_PEER_NONE = 0,      /* not connected */
    DP_PEER_PENDING,       /* connected, identifying */
    DP_PEER_IOS,           /* ANCS ready */
    DP_PEER_ANDROID,       /* no ANCS; companion app wrote to our service */
    DP_PEER_UNKNOWN,       /* no ANCS and no companion data yet */
} dp_peer_t;

#include "version.h"        /* DP_FW_VERSION */
#define DP_PROTO_VERSION 2      /* service version: v2 adds the Control/Response config channel */
#define DP_NOTIFY_FRAME_VERSION 1 /* byte 0 of a notification frame (unchanged since v1) */
#define DP_STR_(x) #x
#define DP_STR(x) DP_STR_(x)

esp_err_t dp_ble_init(void);
/* Best identified peer among the connected phones. */
dp_peer_t dp_ble_peer(void);
/* Every connected phone, e.g. "iPhone (ANCS) + Android (app)". */
const char *dp_ble_peers_str(void);
const char *dp_ble_peer_str(dp_peer_t p);
/* True if at least one link is encrypted. */
bool dp_ble_encrypted(void);
int dp_ble_bond_count(void);
/* Disconnects and deletes every stored bond. */
esp_err_t dp_ble_forget_all(void);
