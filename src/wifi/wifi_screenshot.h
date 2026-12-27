/* Remote screenshot pipeline for RGBtoHDMI-WiFi.
 *
 * Design (see docs/decisions/0002-capture-synchronisation.md):
 *  - A request is only serviced between capture calls (the main loop
 *    calls wifi_shot_poll() after rgb_to_fb() returns, before the next
 *    capture starts), so the source framebuffer is not being written.
 *  - The frame is copied into an owned snapshot buffer honouring the
 *    source pitch, then encoded to PNG outside the capture path.
 *  - One outstanding request at a time; a second request is BUSY.
 *  - Remote screenshots are 1:1 captured pixels (no HDMI scaling or
 *    overscan padding, unlike the SD-card screenshot in filesystem.c).
 *
 * Pure C apart from lodepng (already used by the firmware). Host-tested.
 */
#ifndef WIFI_SCREENSHOT_H
#define WIFI_SCREENSHOT_H

#include <stdint.h>
#include <stddef.h>

#define WIFI_SHOT_MAX_WIDTH   4096
#define WIFI_SHOT_MAX_HEIGHT  2048
#define WIFI_SHOT_TIMEOUT_MS  2000

typedef struct {
    const uint8_t *fb;   /* source framebuffer */
    int pitch;           /* bytes per row */
    int width, height;   /* pixels */
    int bpp;             /* 4, 8 or 16 */
} wifi_frame_source_t;

typedef enum {
    WIFI_SHOT_IDLE = 0,
    WIFI_SHOT_PENDING,   /* requested, waiting for a frame boundary */
    WIFI_SHOT_READY,     /* PNG encoded, waiting to be taken */
    WIFI_SHOT_FAILED     /* timed out / encode failed */
} wifi_shot_state_t;

typedef struct {
    wifi_shot_state_t state;
    uint32_t requested_tick_ms;
    uint32_t timeout_ms;
    uint32_t requests, successes, failures;
    uint32_t last_duration_ms;
    int      last_error;         /* 0 ok, 1 timeout, 2 bad source, 3 encode */
    /* Owned snapshot + PNG (malloc'd). Valid only in READY state. */
    uint8_t *snapshot;
    size_t   snapshot_len;
    uint8_t *png;
    size_t   png_len;
    int      png_width, png_height, png_bpp;
} wifi_shot_t;

void wifi_shot_init(wifi_shot_t *sh);
/* Free owned snapshot/PNG buffers and reset to IDLE. */
void wifi_shot_dispose(wifi_shot_t *sh);

/* Request a fresh screenshot. Returns 0 if accepted, -1 if one is
 * already pending/ready (BUSY). Never touches the framebuffer. */
int wifi_shot_request(wifi_shot_t *sh, uint32_t now_ms);

/* Service a pending request at a frame boundary. `palette` holds
 * 256 RGB triplets (r,g,b bytes) for bpp<16, or NULL for 16bpp.
 * Returns the new state. No-op unless PENDING. */
wifi_shot_state_t wifi_shot_poll(wifi_shot_t *sh, uint32_t now_ms,
                                 const wifi_frame_source_t *src,
                                 const uint8_t palette[256][3]);

/* Take the encoded PNG. Returns 1 and sets png and len (valid until the
 * next request), or 0 if not READY. Resets the machine to IDLE. */
int wifi_shot_take(wifi_shot_t *sh, const uint8_t **png, size_t *len);

/* Validate a source description. Returns 0 if usable, -1 otherwise. */
int wifi_frame_source_valid(const wifi_frame_source_t *src);

/* Copy one frame honouring pitch into a freshly malloc'd buffer.
 * Returns 0 on success (out and out_len set), -1 on bad source/overflow/OOM. */
int wifi_snapshot_copy(const wifi_frame_source_t *src,
                       uint8_t **out, size_t *out_len);

/* Encode a snapshot (as produced by wifi_snapshot_copy) to PNG using
 * lodepng. Returns 0 on success (png and len set), -1 on failure. */
int wifi_png_encode(const uint8_t *snapshot, size_t snapshot_len,
                    int width, int height, int bpp,
                    const uint8_t palette[256][3],
                    uint8_t **png, size_t *len);

#endif
