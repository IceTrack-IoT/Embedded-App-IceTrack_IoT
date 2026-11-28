/**
 * @file EdgeGatewayClient.cpp
 * @brief Implements the IceTrack Edge Service HTTP client.
 */

#include "EdgeGatewayClient.h"
#include <JsonParser.h>
#include <WiFi.h>
#include <cstring>

EdgeGatewayClient::EdgeGatewayClient(WiFiConnectivityDriver& driver, const char* baseUrl)
    : wirelessDriver(driver),
      readingsUrl{},
      buttonEventsUrl{},
      bodyBuffer{},
      responseBuffer{},
      wasConnected(false) {
    snprintf(readingsUrl, sizeof(readingsUrl), "%s%s", baseUrl, READINGS_PATH);
    snprintf(buttonEventsUrl, sizeof(buttonEventsUrl), "%s%s", baseUrl, BUTTON_EVENTS_PATH);
    httpClient.setReuse(false);
    httpClient.setConnectTimeout(static_cast<int32_t>(AppConfig::HTTP_TIMEOUT_MS));
    httpClient.setTimeout(static_cast<uint16_t>(AppConfig::HTTP_TIMEOUT_MS));
}

void EdgeGatewayClient::service() {
    const bool connected = wirelessDriver.isConnected();
    if (!connected) {
        wirelessDriver.connect(); // Non-blocking and rate-limited by the driver
    }
    if (connected != wasConnected) {
        wasConnected = connected;
        if (connected) {
            Serial.printf("[WiFi] Connected to %s, IP %s\n", WiFi.SSID().c_str(),
                          WiFi.localIP().toString().c_str());
        } else {
            Serial.println("[WiFi] Link down; readings stay buffered in RAM");
        }
    }
}

bool EdgeGatewayClient::isReachable() {
    return wirelessDriver.canTransmit();
}

bool EdgeGatewayClient::postReading(const ReadingPackage& package, EdgeResponse& response) {
    return post(readingsUrl, package, response);
}

bool EdgeGatewayClient::postButtonEvent(const ButtonEventPackage& package, EdgeResponse& response) {
    return post(buttonEventsUrl, package, response);
}

bool EdgeGatewayClient::post(const char* url, const IceTrackPackage& package, EdgeResponse& response) {
    response = EdgeResponse();
    if (package.serializeBody(bodyBuffer, sizeof(bodyBuffer)) == 0) {
        Serial.println("[Edge] Payload does not fit the request buffer");
        response.statusCode = 413;
        return false;
    }
    if (!httpClient.begin(url)) {
        Serial.printf("[Edge] Invalid endpoint URL: %s\n", url);
        return false;
    }
    httpClient.addHeader("Content-Type", "application/json");
    httpClient.addHeader("Accept", "application/json");
    httpClient.addHeader("X-Device-Key", Provisioning::DEVICE_API_KEY);

    const int status = httpClient.POST(reinterpret_cast<uint8_t*>(bodyBuffer), strlen(bodyBuffer));
    if (status > 0) {
        const String body = httpClient.getString();
        const size_t length = body.length() < RESPONSE_BUFFER_SIZE ? body.length() : RESPONSE_BUFFER_SIZE - 1;
        memcpy(responseBuffer, body.c_str(), length);
        responseBuffer[length] = '\0';
        response.statusCode = status;
        decodeResponse(responseBuffer, response);
    } else {
        Serial.printf("[Edge] Request failed: %s\n", HTTPClient::errorToString(status).c_str());
    }
    httpClient.end();
    return response.isSuccess();
}

void EdgeGatewayClient::decodeResponse(const char* body, EdgeResponse& response) {
    response.hasAlarm = JsonParser::parseBool(body, "alarmActive", &response.alarmActive);
    response.hasBuzzerMuted = JsonParser::parseBool(body, "buzzerMuted", &response.buzzerMuted);
    bool signalTest = false;
    if (JsonParser::parseBool(body, "signalTest", &signalTest)) {
        response.signalTest = signalTest;
    }
    // maintenanceMode is a nested object; its keys are unique within the response
    response.hasMaintenance = JsonParser::parseBool(body, "active", &response.maintenanceActive);
    JsonParser::parseString(body, "origin", response.maintenanceOrigin, sizeof(response.maintenanceOrigin));
    JsonParser::parseString(body, "expiresAt", response.maintenanceExpiresAt,
                            sizeof(response.maintenanceExpiresAt));

    char feedback[24] = {0};
    if (JsonParser::parseString(body, "feedback", feedback, sizeof(feedback))) {
        if (strcmp(feedback, "ACTIVATED") == 0) {
            response.feedback = ButtonFeedback::Activated;
        } else if (strcmp(feedback, "DEACTIVATED") == 0) {
            response.feedback = ButtonFeedback::Deactivated;
        } else if (strcmp(feedback, "REJECTED_DAILY_LIMIT") == 0) {
            response.feedback = ButtonFeedback::RejectedDailyLimit;
        }
    }
}
