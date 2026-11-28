#ifndef ICETRACK_EDGE_GATEWAY_CLIENT_H
#define ICETRACK_EDGE_GATEWAY_CLIENT_H

/**
 * @file EdgeGatewayClient.h
 * @brief HTTP client of the IceTrack Edge Service local API.
 */

#include <HTTPClient.h>
#include <WiFiConnectivityDriver.h>
#include "EdgeResponse.h"
#include "IceTrackTelemetry.h"

/**
 * @class EdgeGatewayClient
 * @brief Posts readings and button events to the Edge Service and decodes its directives.
 *
 * The Wi-Fi link is managed by the framework WiFiConnectivityDriver. Requests use the
 * ESP32 HTTPClient directly because the Edge Service authenticates the device through
 * the X-Device-Key header. Both http:// (site LAN) and https:// (Cloudflare tunnel)
 * base URLs are accepted; https uses TLS without certificate pinning.
 *
 * Every method runs in the framework network task.
 */
class EdgeGatewayClient {
private:
    static constexpr size_t URL_BUFFER_SIZE = 160;   ///< Capacity of each endpoint URL.
    static constexpr size_t BODY_BUFFER_SIZE = 512;  ///< Capacity of a serialized request body.
    static constexpr size_t RESPONSE_BUFFER_SIZE = 640; ///< Capacity of a response body copy.
    static constexpr auto READINGS_PATH = "/edge/api/v1/readings";           ///< Readings endpoint.
    static constexpr auto BUTTON_EVENTS_PATH = "/edge/api/v1/button-events"; ///< Button endpoint.

    WiFiConnectivityDriver& wirelessDriver;   ///< Site Wi-Fi transport.
    HTTPClient httpClient;                    ///< ESP32 HTTP/HTTPS client.
    char readingsUrl[URL_BUFFER_SIZE];        ///< Absolute readings endpoint URL.
    char buttonEventsUrl[URL_BUFFER_SIZE];    ///< Absolute button events endpoint URL.
    char bodyBuffer[BODY_BUFFER_SIZE];        ///< Request body scratch buffer.
    char responseBuffer[RESPONSE_BUFFER_SIZE]; ///< Response body scratch buffer.
    bool wasConnected;                        ///< Last observed Wi-Fi state, for logs.

    /**
     * @brief Posts one package and decodes the response.
     * @param url Absolute endpoint URL.
     * @param package Package to serialize.
     * @param response Filled with the status and the decoded directives.
     * @return True on a 2xx response.
     */
    bool post(const char* url, const IceTrackPackage& package, EdgeResponse& response);

    /**
     * @brief Decodes the signalling directives of a response body.
     * @param body Null-terminated JSON body.
     * @param response Destination.
     */
    static void decodeResponse(const char* body, EdgeResponse& response);

public:
    /**
     * @brief Builds the client.
     * @param driver Site Wi-Fi transport.
     * @param baseUrl Edge Service base URL, without trailing slash.
     */
    EdgeGatewayClient(WiFiConnectivityDriver& driver, const char* baseUrl);

    /** @brief Keeps the Wi-Fi link alive and logs its transitions. */
    void service();

    /** @brief Returns true when the Wi-Fi link can carry a request. */
    [[nodiscard]] bool isReachable();

    /**
     * @brief Posts one reading.
     * @param package Reading to post.
     * @param response Filled with the status and the signalling directives.
     * @return True on a 2xx response.
     */
    bool postReading(const ReadingPackage& package, EdgeResponse& response);

    /**
     * @brief Posts one maintenance button long press.
     * @param package Event to post.
     * @param response Filled with the status, the feedback and the maintenance window.
     * @return True on a 2xx response.
     */
    bool postButtonEvent(const ButtonEventPackage& package, EdgeResponse& response);
};

#endif // ICETRACK_EDGE_GATEWAY_CLIENT_H
