#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Apple Notification Center Service (ANCS) client.
 *
 * After the link with an iPhone is encrypted, ancs_start() discovers the ANCS
 * service, subscribes to Data Source and Notification Source, and for every new
 * notification asks only for its AppIdentifier (bundle ID). Message content is
 * never requested. The result is posted to the notify engine. */

struct os_mbuf;

/* Called once discovery finishes: found=true when ANCS is ready (iPhone),
 * false when the peer has no ANCS (Android or other). */
typedef void (*ancs_result_cb_t)(bool found);

void ancs_set_result_cb(ancs_result_cb_t cb);
void ancs_start(uint16_t conn_handle);
void ancs_reset(void);
bool ancs_ready(void);

/* Feed every BLE_GAP_EVENT_NOTIFY_RX here. Returns true if it was an ANCS packet. */
bool ancs_on_notify_rx(uint16_t conn_handle, uint16_t attr_handle, struct os_mbuf *om);
