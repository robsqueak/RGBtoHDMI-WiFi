/* HTTP request handling for RGBtoHDMI-WiFi (transport-independent).
 *
 * Parses one bounded HTTP/1.0 or 1.1 request from a byte buffer and
 * builds a response into a caller-supplied buffer. No sockets, no
 * dynamic allocation, no logging of secrets. The screenshot endpoint
 * drives the wifi_shot_t state machine supplied by the caller.
 *
 * Endpoints:
 *   GET /              browser UI (requires bearer token if configured)
 *   GET /screenshot.png fresh PNG (requires token; 409 if busy)
 *   GET /status        JSON status (requires token)
 *   GET /health        minimal unauthenticated health check
 */
#ifndef WIFI_HTTP_H
#define WIFI_HTTP_H

#include <stdint.h>
#include <stddef.h>
#include "wifi_config.h"
#include "wifi_screenshot.h"
#include "wifi_backend.h"

#define WIFI_HTTP_MAX_REQUEST  8192
#define WIFI_HTTP_MAX_RESPONSE 65536

typedef struct {
    const char *firmware_version;
    const char *git_version;
    wifi_backend_status_t backend;
    int video_width, video_height, video_bpp;
    int sync_detected;
    uint32_t uptime_s;
    const wifi_shot_t *shot;   /* may be NULL */
} wifi_http_status_t;

/* Handle one request. Returns response length written to `resp`
 * (resp_cap must be >= WIFI_HTTP_MAX_RESPONSE for PNG responses), or
 * -1 if the request is too large for the supplied buffers.
 * `now_ms` is used for screenshot request timeout accounting. */
int wifi_http_handle(const uint8_t *req, size_t req_len,
                     uint8_t *resp, size_t resp_cap,
                     const wifi_config_t *cfg,
                     const wifi_http_status_t *status,
                     wifi_shot_t *shot,
                     const wifi_frame_source_t *src,
                     const uint8_t palette[256][3],
                     uint32_t now_ms);

#endif
