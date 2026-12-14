#pragma once

/* Single source of the firmware version.
 * - Shown in the console, portal, app and BLE Info characteristic.
 * - Copied into the app image descriptor (PROJECT_VER, read by CMakeLists.txt).
 * - Compared with the GitHub release tag ("v" + DP_FW_VERSION) by the OTA updater.
 * Bump it for every release and tag the commit as v<version>. */
#define DP_FW_VERSION "0.4.4"
