/* WLAN backend abstraction for RGBtoHDMI-WiFi.
 *
 * The capture firmware must never depend on a specific wireless driver.
 * A backend implements SDIO/WLAN/DHCP for one chipset; the service layer
 * only talks to this interface. If no backend is linked, the
 * "none" backend reports WIFI_BACKEND_UNSUPPORTED and networking stays
 * off while capture continues normally (fail-open).
 *
 * This release links only the "none" backend: Circle's WLAN driver has
 * no proven support for the Pi Zero 2 W's newer 43436s revision
 * (see docs/investigations/wireless-implementation.md). No backend in
 * this release claims to be connected.
 */
#ifndef WIFI_BACKEND_H
#define WIFI_BACKEND_H

#include <stdint.h>

typedef enum {
    WIFI_BACKEND_UNSUPPORTED = 0,  /* no driver linked / not present */
    WIFI_BACKEND_DISABLED,         /* driver present but disabled */
    WIFI_BACKEND_INIT_FAILED,
    WIFI_BACKEND_CONNECTING,
    WIFI_BACKEND_CONNECTED,        /* associated and DHCP lease held */
    WIFI_BACKEND_FAILED            /* bounded retries exhausted */
} wifi_backend_state_t;

typedef struct {
    wifi_backend_state_t state;
    char ip[16];                   /* dotted quad, "" if none */
    char hostname[32];
    int  rssi_dbm;                 /* 0 if unknown */
    int  last_error;               /* backend-specific, 0 = none */
} wifi_backend_status_t;

typedef struct wifi_backend {
    const char *name;
    /* Initialise with validated config. Must be bounded and must not
     * block indefinitely. Returns 0 on success, -1 on failure. */
    int  (*init)(void *ctx, const void *cfg);
    /* Non-blocking poll. Returns 0 always; state via status(). */
    void (*poll)(void *ctx);
    void (*status)(void *ctx, wifi_backend_status_t *out);
    void *ctx;
} wifi_backend_t;

/* The only backend linked in this release. */
extern const wifi_backend_t wifi_backend_none;

#endif
