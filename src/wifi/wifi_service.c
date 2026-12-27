/* See wifi_service.h. */
#include "wifi_service.h"
#include "wifi_config.h"
#include "wifi_backend.h"
#include "wifi_screenshot.h"
#include "wifi_http.h"
#include "filesystem.h"
#include "logging.h"
#include "osd.h"
#include <string.h>

static wifi_config_t cfg;
static wifi_shot_t shot;
static int initialised = 0;
static int active = 0;

void wifi_service_init(void)
{
    char buf[WIFI_CONFIG_MAX_LEN + 1];
    unsigned int n;
    wifi_backend_status_t st;

    if (initialised) return;
    initialised = 1;
    wifi_config_defaults(&cfg);
    wifi_shot_init(&shot);

    n = file_load("/wifi.ini", buf, WIFI_CONFIG_MAX_LEN);
    if (n == 0) {
        log_info("Wi-Fi: no wifi.ini, networking disabled");
        return;
    }
    buf[n] = '\0';
    if (wifi_config_parse(buf, n, &cfg) != 0 || wifi_config_validate(&cfg) != 0) {
        log_warn("Wi-Fi: wifi.ini invalid, networking disabled");
        return;
    }
    if (!cfg.wifi_enabled) {
        log_info("Wi-Fi: disabled in wifi.ini");
        return;
    }
    /* Probe the linked backend. The only backend in this release is
     * "none", which reports UNSUPPORTED; that is a normal, fail-open
     * outcome, not a capture error. */
    wifi_backend_none.status(NULL, &st);
    if (st.state != WIFI_BACKEND_UNSUPPORTED) {
        log_warn("Wi-Fi: unexpected backend state %d", (int)st.state);
    }
    log_info("Wi-Fi: config ok (ssid set, http=%d) but backend '%s' is unsupported; capture only",
             cfg.http_enabled, wifi_backend_none.name);
    active = 0; /* no transport until a real WLAN backend is linked */
}

int wifi_service_active(void)
{
    return active;
}

void wifi_service_poll_between_frames(capture_info_t *capinfo)
{
    wifi_frame_source_t src;
    uint8_t palette[256][3];
    if (!initialised || !active || !capinfo) return;
    if (shot.state != WIFI_SHOT_PENDING) return;
    /* Between rgb_to_fb() calls the source framebuffer is not being
     * written, so it is safe to snapshot it here. */
    src.fb = capinfo->fb;
    src.pitch = capinfo->pitch;
    src.width = capinfo->width;
    src.height = capinfo->height;
    src.bpp = capinfo->bpp;
    if (capinfo->bpp < 16) {
        for (int i = 0; i < 256; i++) {
            uint32_t t = osd_get_palette(i);
            palette[i][0] = (uint8_t)(t & 0xff);
            palette[i][1] = (uint8_t)((t >> 8) & 0xff);
            palette[i][2] = (uint8_t)((t >> 16) & 0xff);
        }
    } else {
        memset(palette, 0, sizeof(palette));
    }
    wifi_shot_poll(&shot, 0, &src, palette);
}
