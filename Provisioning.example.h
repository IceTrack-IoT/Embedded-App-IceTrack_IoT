#ifndef ICETRACK_PROVISIONING_H
#define ICETRACK_PROVISIONING_H

/**
 * @file Provisioning.example.h
 * @brief Template of the per-installation provisioning values.
 *
 * Copy this file to Provisioning.h (tools/build.ps1 does it on the first build) and edit
 * the copy. Provisioning.h is ignored by git because it holds the Wi-Fi password and the
 * device credential.
 */

/**
 * @namespace Provisioning
 * @brief Values that change between the Wokwi simulation and a site installation.
 */
namespace Provisioning {

/**
 * @brief Selects the Wokwi simulation (true) or the physical device (false).
 *
 * The simulation reads the Wokwi DHT22 part; the physical device reads the DHT11 probe.
 */
constexpr bool SIMULATION = true;

/** @brief Wi-Fi network. Wokwi only offers the open "Wokwi-GUEST" network. */
constexpr const char* WIFI_SSID = "Wokwi-GUEST";

/** @brief Wi-Fi password (empty for open networks). */
constexpr const char* WIFI_PASSWORD = "";

/**
 * @brief Base URL of the IceTrack Edge Service, without trailing slash.
 *
 * Simulation through a Cloudflare quick tunnel: "https://<name>.trycloudflare.com".
 * Physical device on the site LAN: "http://<edge LAN IP>:5000".
 */
constexpr const char* EDGE_BASE_URL = "https://example.trycloudflare.com";

/** @brief Device identifier registered in the edge (EDGE_DEVICE_UID). */
constexpr const char* DEVICE_ID = "ESP32-ICE-001";

/** @brief Device credential sent as X-Device-Key (EDGE_DEVICE_API_KEY). */
constexpr const char* DEVICE_API_KEY = "local-development-only-key";

} // namespace Provisioning

#endif // ICETRACK_PROVISIONING_H
