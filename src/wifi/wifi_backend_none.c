/* Fail-open backend: no WLAN driver is linked in this release.
 * It never reports a connection. The service layer treats
 * WIFI_BACKEND_UNSUPPORTED as "networking unavailable, capture only". */
#include "wifi_backend.h"
#include "wifi_config.h"
#include <string.h>

static int none_init(void *ctx, const void *cfg)
{
    (void)ctx; (void)cfg;
    return -1; /* unsupported: deliberately not a success */
}

static void none_poll(void *ctx) { (void)ctx; }

static void none_status(void *ctx, wifi_backend_status_t *out)
{
    (void)ctx;
    if (out) {
        memset(out, 0, sizeof(*out));
        out->state = WIFI_BACKEND_UNSUPPORTED;
    }
}

const wifi_backend_t wifi_backend_none = {
    .name = "none",
    .init = none_init,
    .poll = none_poll,
    .status = none_status,
    .ctx = NULL,
};
