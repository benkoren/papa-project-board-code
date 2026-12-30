#ifndef WIFI_INIT_H
#define WIFI_INIT_H

#include "esp_err.h"
#include "stdbool.h"


#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Callback function type for WiFi connection events
 * 
 * This callback is invoked when WiFi successfully connects and obtains an IP address.
 */
typedef void (*wifi_connected_callback_t)(void);

/**
 * @brief Initialize WiFi in station mode and connect to access point
 * 
 * This function will:
 * - Initialize the TCP/IP stack and WiFi driver
 * - Configure WiFi in station mode
 * - Attempt to connect to the specified access point
 * - Block until connection succeeds or fails (after maximum retries)
 * 
 * The function will retry up to WIFI_MAXIMUM_RETRY times before giving up.
 * 
 * @param connected_cb Optional callback function to be called when connected.
 *                     Pass NULL if no callback is needed.
 * @return esp_err_t 
 *         - ESP_OK: Successfully connected to WiFi
 *         - ESP_FAIL: Failed to connect after maximum retries
 * 
 * @note This function blocks until connection succeeds or fails.
 * @note NVS must be initialized before calling this function.
 * @note The event loop must not already be created when calling this function,
 *       as it creates the default event loop internally.
 */
esp_err_t wifi_init(wifi_connected_callback_t connected_cb);

/**
 * @brief Check if WiFi is currently connected
 * 
 * @return true if WiFi is connected and has an IP address
 * @return false if WiFi is not connected or not initialized
 */
bool is_wifi_connected(void);

#ifdef __cplusplus
}
#endif

#endif // WIFI_INIT_H