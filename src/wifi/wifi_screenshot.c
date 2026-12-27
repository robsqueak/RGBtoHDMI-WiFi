/* See wifi_screenshot.h. */
#include "wifi_screenshot.h"
#include "lodepng.h"
#include <stdlib.h>
#include <string.h>

static size_t row_bytes(int width, int bpp)
{
    switch (bpp) {
    case 4:  return (size_t)((width + 1) / 2);
    case 8:  return (size_t)width;
    case 16: return (size_t)width * 2;
    default: return 0;
    }
}

int wifi_frame_source_valid(const wifi_frame_source_t *src)
{
    size_t rb;
    if (!src || !src->fb) return -1;
    if (src->width < 1 || src->width > WIFI_SHOT_MAX_WIDTH) return -1;
    if (src->height < 1 || src->height > WIFI_SHOT_MAX_HEIGHT) return -1;
    if (src->bpp != 4 && src->bpp != 8 && src->bpp != 16) return -1;
    rb = row_bytes(src->width, src->bpp);
    if (rb == 0 || src->pitch < (int)rb) return -1;
    /* overflow: pitch*height must fit in size_t and be sane */
    if ((size_t)src->pitch > (SIZE_MAX / (size_t)src->height)) return -1;
    return 0;
}

int wifi_snapshot_copy(const wifi_frame_source_t *src,
                       uint8_t **out, size_t *out_len)
{
    size_t rb, total;
    uint8_t *buf;
    if (wifi_frame_source_valid(src) != 0 || !out || !out_len) return -1;
    rb = row_bytes(src->width, src->bpp);
    total = rb * (size_t)src->height;
    buf = (uint8_t *)malloc(total);
    if (!buf) return -1;
    for (int y = 0; y < src->height; y++) {
        memcpy(buf + (size_t)y * rb,
               src->fb + (size_t)y * (size_t)src->pitch, rb);
    }
    *out = buf;
    *out_len = total;
    return 0;
}

int wifi_png_encode(const uint8_t *snapshot, size_t snapshot_len,
                    int width, int height, int bpp,
                    const uint8_t palette[256][3],
                    uint8_t **png, size_t *len)
{
    LodePNGState state;
    uint8_t *raw = NULL;
    size_t raw_len = 0;
    unsigned result;
    if (!snapshot || !png || !len || width < 1 || height < 1) return -1;
    if (bpp != 4 && bpp != 8 && bpp != 16) return -1;
    if (bpp < 16 && !palette) return -1;
    if (snapshot_len < row_bytes(width, bpp) * (size_t)height) return -1;

    lodepng_state_init(&state);
    if (bpp < 16) {
        int count = 1 << bpp;
        state.info_raw.colortype = LCT_PALETTE;
        state.info_raw.bitdepth = 8;
        state.info_png.color.colortype = LCT_PALETTE;
        state.info_png.color.bitdepth = 8;
        for (int i = 0; i < count; i++) {
            lodepng_palette_add(&state.info_png.color,
                                palette[i][0], palette[i][1], palette[i][2], 255);
            lodepng_palette_add(&state.info_raw,
                                palette[i][0], palette[i][1], palette[i][2], 255);
        }
        /* Expand 4bpp packed pixels to one index byte per pixel. */
        if (bpp == 4) {
            raw_len = (size_t)width * (size_t)height;
            raw = (uint8_t *)malloc(raw_len);
            if (!raw) return -1;
            for (int y = 0; y < height; y++) {
                const uint8_t *row = snapshot + (size_t)y * ((width + 1) / 2);
                uint8_t *dst = raw + (size_t)y * width;
                for (int x = 0; x < width; x++) {
                    uint8_t packed = row[x / 2];
                    dst[x] = (x & 1) ? (packed & 0x0f) : (packed >> 4);
                }
            }
        } else {
            raw = (uint8_t *)snapshot;
            raw_len = (size_t)width * (size_t)height;
        }
    } else {
        state.info_raw.colortype = LCT_RGB;
        state.info_raw.bitdepth = 8;
        state.info_png.color.colortype = LCT_RGB;
        state.info_png.color.bitdepth = 8;
        raw_len = (size_t)width * (size_t)height * 3;
        raw = (uint8_t *)malloc(raw_len);
        if (!raw) return -1;
        for (int y = 0; y < height; y++) {
            const uint8_t *row = snapshot + (size_t)y * (size_t)width * 2;
            uint8_t *dst = raw + (size_t)y * (size_t)width * 3;
            for (int x = 0; x < width; x++) {
                uint16_t px = (uint16_t)row[x * 2] | ((uint16_t)row[x * 2 + 1] << 8);
                int a = (px >> 12) & 0x0f, r = (px >> 8) & 0x0f,
                    g = (px >> 4) & 0x0f, b = px & 0x0f;
                if (a != 0x0f) { r = r * a / 15; g = g * a / 15; b = b * a / 15; }
                dst[x * 3 + 0] = (uint8_t)(r | (r << 4));
                dst[x * 3 + 1] = (uint8_t)(g | (g << 4));
                dst[x * 3 + 2] = (uint8_t)(b | (b << 4));
            }
        }
    }
    result = lodepng_encode(png, len, raw, (unsigned)width, (unsigned)height, &state);
    lodepng_state_cleanup(&state);
    if (raw != snapshot) free(raw);
    if (result != 0) { *png = NULL; *len = 0; return -1; }
    return 0;
}

void wifi_shot_init(wifi_shot_t *sh)
{
    if (!sh) return;
    memset(sh, 0, sizeof(*sh));
    sh->state = WIFI_SHOT_IDLE;
    sh->timeout_ms = WIFI_SHOT_TIMEOUT_MS;
}

void wifi_shot_dispose(wifi_shot_t *sh)
{
    if (!sh) return;
    free(sh->snapshot); sh->snapshot = NULL; sh->snapshot_len = 0;
    free(sh->png); sh->png = NULL; sh->png_len = 0;
    sh->state = WIFI_SHOT_IDLE;
}

int wifi_shot_request(wifi_shot_t *sh, uint32_t now_ms)
{
    if (!sh) return -1;
    if (sh->state == WIFI_SHOT_PENDING || sh->state == WIFI_SHOT_READY) return -1;
    sh->state = WIFI_SHOT_PENDING;
    sh->requested_tick_ms = now_ms;
    sh->requests++;
    return 0;
}

wifi_shot_state_t wifi_shot_poll(wifi_shot_t *sh, uint32_t now_ms,
                                 const wifi_frame_source_t *src,
                                 const uint8_t palette[256][3])
{
    uint8_t *snap = NULL, *png = NULL;
    size_t snap_len = 0, png_len = 0;
    if (!sh || sh->state != WIFI_SHOT_PENDING) return sh ? sh->state : WIFI_SHOT_IDLE;
    if ((uint32_t)(now_ms - sh->requested_tick_ms) > sh->timeout_ms) {
        sh->state = WIFI_SHOT_FAILED;
        sh->failures++;
        sh->last_error = 1;
        return sh->state;
    }
    if (wifi_snapshot_copy(src, &snap, &snap_len) != 0) {
        sh->state = WIFI_SHOT_FAILED;
        sh->failures++;
        sh->last_error = 2;
        return sh->state;
    }
    if (wifi_png_encode(snap, snap_len, src->width, src->height, src->bpp,
                        palette, &png, &png_len) != 0) {
        free(snap);
        sh->state = WIFI_SHOT_FAILED;
        sh->failures++;
        sh->last_error = 3;
        return sh->state;
    }
    free(sh->snapshot);
    free(sh->png);
    sh->snapshot = snap; sh->snapshot_len = snap_len;
    sh->png = png;       sh->png_len = png_len;
    sh->png_width = src->width; sh->png_height = src->height; sh->png_bpp = src->bpp;
    sh->last_duration_ms = (uint32_t)(now_ms - sh->requested_tick_ms);
    sh->last_error = 0;
    sh->successes++;
    sh->state = WIFI_SHOT_READY;
    return sh->state;
}

int wifi_shot_take(wifi_shot_t *sh, const uint8_t **png, size_t *len)
{
    if (!sh || sh->state != WIFI_SHOT_READY || !png || !len) return 0;
    *png = sh->png;
    *len = sh->png_len;
    sh->state = WIFI_SHOT_IDLE;
    return 1;
}
