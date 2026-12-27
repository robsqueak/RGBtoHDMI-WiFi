/* Host tests for the Wi-Fi screenshot subsystem.
 * Build: gcc -std=c11 -Wall -Wextra -fsanitize=address,undefined
 *        -Isrc -Isrc/wifi tests/wifi/test_wifi.c src/wifi sources src/lodepng.c
 * (wifi_service.c is firmware-only and is not linked here.)
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>
#include "wifi_config.h"
#include "wifi_screenshot.h"
#include "wifi_http.h"
#include "wifi_backend.h"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static void test_config(void)
{
    wifi_config_t c;
    const char *good =
        "[wifi]\nenabled=1\nssid=TestNet\npassword=correct-horse\ncountry=GB\nhostname=rgb2hdmi\n"
        "[http]\nenabled=1\nport=80\ntoken=0123456789abcdef\n[diagnostics]\nenabled=0\n";
    CHECK(wifi_config_parse(good, strlen(good), &c) == 0);
    CHECK(c.valid && c.wifi_enabled && c.http_enabled && c.http_port == 80);
    CHECK(!strcmp(c.ssid, "TestNet") && !strcmp(c.hostname, "rgb2hdmi"));
    CHECK(wifi_config_validate(&c) == 0);

    /* disabled by default / missing file semantics */
    wifi_config_defaults(&c);
    CHECK(!c.wifi_enabled && !c.http_enabled && c.http_port == 80);

    /* short password rejected by validation */
    {
        const char *bad = "[wifi]\nenabled=1\nssid=X\npassword=short\n[http]\nenabled=1\ntoken=0123456789abcdef\n";
        CHECK(wifi_config_parse(bad, strlen(bad), &c) == 0);
        CHECK(wifi_config_validate(&c) != 0);
    }
    /* over-long SSID rejected per-line, no overflow */
    {
        char longssid[80]; memset(longssid, 'A', 70); longssid[70] = 0;
        char buf[512]; snprintf(buf, sizeof(buf),
            "[wifi]\nenabled=1\nssid=%s\npassword=correct-horse\n[http]\nenabled=1\ntoken=0123456789abcdef\n", longssid);
        CHECK(wifi_config_parse(buf, strlen(buf), &c) == 0);
        CHECK(c.error_count >= 1 && c.ssid[0] == '\0');
        CHECK(wifi_config_validate(&c) != 0);
    }
    /* bad port / bad bool */
    {
        const char *bad = "[http]\nenabled=maybe\nport=99999\ntoken=0123456789abcdef\n";
        CHECK(wifi_config_parse(bad, strlen(bad), &c) == 0);
        CHECK(c.error_count >= 2 && c.http_port == 80);
    }
    /* CRLF + comments + quotes */
    {
        const char *crlf = "[wifi]\r\n; comment\r\nenabled=1\r\nssid=\"QuotedNet\"\r\npassword=correct-horse\r\n";
        CHECK(wifi_config_parse(crlf, strlen(crlf), &c) == 0);
        CHECK(!strcmp(c.ssid, "QuotedNet"));
    }
    /* token compare */
    CHECK(wifi_token_equal("secret123", "secret123") == 1);
    CHECK(wifi_token_equal("secret123", "secret124") == 0);
    CHECK(wifi_token_equal("secret123", "secret12") == 0);
    CHECK(wifi_token_equal(NULL, "x") == 0);
}

static void make_palette(uint8_t pal[256][3])
{
    for (int i = 0; i < 256; i++) {
        pal[i][0] = (uint8_t)i;
        pal[i][1] = (uint8_t)(255 - i);
        pal[i][2] = (uint8_t)((i * 7) & 0xff);
    }
}

static void test_screenshot(void)
{
    uint8_t pal[256][3];
    make_palette(pal);

    /* 8bpp, odd pitch (width 5, pitch 8) */
    {
        uint8_t fb[3 * 8] = {0};
        wifi_frame_source_t src = { fb, 8, 5, 3, 8 };
        uint8_t *snap = NULL; size_t len = 0;
        fb[0] = 1; fb[1] = 2; fb[2] = 3; fb[3] = 4; fb[4] = 5;
        fb[8] = 10; fb[9] = 11; fb[10] = 12; fb[11] = 13; fb[12] = 14;
        CHECK(wifi_frame_source_valid(&src) == 0);
        CHECK(wifi_snapshot_copy(&src, &snap, &len) == 0);
        CHECK(len == 15 && snap[0] == 1 && snap[4] == 5 && snap[5] == 10 && snap[9] == 14 && snap[14] == 0);
        {
            uint8_t *png = NULL; size_t plen = 0;
            CHECK(wifi_png_encode(snap, len, 5, 3, 8, pal, &png, &plen) == 0);
            CHECK(plen > 8 && png[0] == 0x89 && png[1] == 'P' && png[2] == 'N' && png[3] == 'G');
            FILE *f = fopen("test_8bpp.png", "wb"); CHECK(f != NULL);
            if (f) { fwrite(png, 1, plen, f); fclose(f); }
            free(png);
        }
        free(snap);
    }
    /* 4bpp packed, width 5 (pitch 3) */
    {
        uint8_t fb[3 * 3] = { 0x12, 0x34, 0x50,  0xAB, 0xCD, 0xEF,  0x01, 0x23, 0x45 };
        wifi_frame_source_t src = { fb, 3, 5, 3, 4 };
        uint8_t *png = NULL; size_t plen = 0;
        CHECK(wifi_frame_source_valid(&src) == 0);
        {
            uint8_t *snap = NULL; size_t len = 0;
            CHECK(wifi_snapshot_copy(&src, &snap, &len) == 0 && len == 9);
            CHECK(wifi_png_encode(snap, len, 5, 3, 4, pal, &png, &plen) == 0);
            FILE *f = fopen("test_4bpp.png", "wb"); CHECK(f != NULL);
            if (f) { fwrite(png, 1, plen, f); fclose(f); }
            free(snap);
        }
        free(png);
    }
    /* 16bpp ARGB4444: 0xF123 -> R=0x11,G=0x22,B=0x33 */
    {
        uint8_t fb[2 * 2] = { 0x23, 0xF1,  0x00, 0x00 };
        wifi_frame_source_t src = { fb, 4, 2, 1, 16 };
        uint8_t *png = NULL; size_t plen = 0;
        CHECK(wifi_frame_source_valid(&src) == 0);
        {
            uint8_t *snap = NULL; size_t len = 0;
            CHECK(wifi_snapshot_copy(&src, &snap, &len) == 0);
            CHECK(wifi_png_encode(snap, len, 2, 1, 16, NULL, &png, &plen) == 0);
            FILE *f = fopen("test_16bpp.png", "wb"); CHECK(f != NULL);
            if (f) { fwrite(png, 1, plen, f); fclose(f); }
            free(snap);
        }
        free(png);
    }
    /* invalid sources */
    {
        uint8_t fb[4] = {0};
        wifi_frame_source_t bad1 = { fb, 1, 5, 1, 8 };   /* pitch too small */
        wifi_frame_source_t bad2 = { fb, 4, 0, 1, 8 };   /* width 0 */
        wifi_frame_source_t bad3 = { fb, 4, 4, 1, 12 };  /* bpp unsupported */
        wifi_frame_source_t bad4 = { NULL, 4, 4, 1, 8 };
        CHECK(wifi_frame_source_valid(&bad1) != 0);
        CHECK(wifi_frame_source_valid(&bad2) != 0);
        CHECK(wifi_frame_source_valid(&bad3) != 0);
        CHECK(wifi_frame_source_valid(&bad4) != 0);
    }
    /* state machine: busy, timeout, success */
    {
        wifi_shot_t sh; wifi_shot_init(&sh);
        uint8_t fb[4] = { 1, 2, 3, 4 };
        wifi_frame_source_t src = { fb, 4, 4, 1, 8 };
        const uint8_t *png = NULL; size_t plen = 0;
        CHECK(wifi_shot_request(&sh, 100) == 0);
        CHECK(wifi_shot_request(&sh, 101) != 0); /* busy */
        CHECK(wifi_shot_poll(&sh, 100 + WIFI_SHOT_TIMEOUT_MS + 1, &src, pal) == WIFI_SHOT_FAILED);
        CHECK(sh.failures == 1);
        CHECK(wifi_shot_request(&sh, 2000) == 0);
        CHECK(wifi_shot_poll(&sh, 2001, &src, pal) == WIFI_SHOT_READY);
        CHECK(sh.successes == 1);
        CHECK(wifi_shot_take(&sh, &png, &plen) == 1 && plen > 0);
        CHECK(wifi_shot_take(&sh, &png, &plen) == 0); /* already taken */
        wifi_shot_dispose(&sh);
    }
}

static void test_http(void)
{
    wifi_config_t c;
    const char *cfgtext = "[wifi]\nenabled=1\nssid=T\npassword=correct-horse\n[http]\nenabled=1\nport=80\ntoken=0123456789abcdef\n";
    uint8_t pal[256][3]; make_palette(pal);
    uint8_t fb[4] = { 1, 2, 3, 4 };
    wifi_frame_source_t src = { fb, 4, 4, 1, 8 };
    wifi_shot_t sh; wifi_shot_init(&sh);
    wifi_http_status_t st; memset(&st, 0, sizeof(st));
    st.firmware_version = "test"; st.git_version = "abc123";
    st.video_width = 4; st.video_height = 1; st.video_bpp = 8;
    st.shot = &sh;
    uint8_t resp[WIFI_HTTP_MAX_RESPONSE];
    int n;

    CHECK(wifi_config_parse(cfgtext, strlen(cfgtext), &c) == 0);
    CHECK(wifi_config_validate(&c) == 0);

    /* health: unauthenticated */
    n = wifi_http_handle((const uint8_t *)"GET /health HTTP/1.1\r\n\r\n", 26, resp, sizeof(resp), &c, &st, &sh, &src, pal, 0);
    CHECK(n > 0 && memcmp(resp, "HTTP/1.1 200", 12) == 0);
    /* status without token -> 401 */
    n = wifi_http_handle((const uint8_t *)"GET /status HTTP/1.1\r\n\r\n", 27, resp, sizeof(resp), &c, &st, &sh, &src, pal, 0);
    CHECK(n > 0 && memcmp(resp, "HTTP/1.1 401", 12) == 0);
    /* status with token -> JSON, no secrets */
    {
        const char *req = "GET /status HTTP/1.1\r\nAuthorization: Bearer 0123456789abcdef\r\n\r\n";
        n = wifi_http_handle((const uint8_t *)req, strlen(req), resp, sizeof(resp), &c, &st, &sh, &src, pal, 0);
        CHECK(n > 0 && memcmp(resp, "HTTP/1.1 200", 12) == 0);
        CHECK(strstr((char *)resp, "\"video\"") != NULL);
        CHECK(strstr((char *)resp, "correct-horse") == NULL);
        CHECK(strstr((char *)resp, "0123456789abcdef") == NULL);
    }
    /* screenshot with token -> PNG */
    {
        const char *req = "GET /screenshot.png HTTP/1.1\r\nAuthorization: Bearer 0123456789abcdef\r\n\r\n";
        n = wifi_http_handle((const uint8_t *)req, strlen(req), resp, sizeof(resp), &c, &st, &sh, &src, pal, 10);
        CHECK(n > 0 && memcmp(resp, "HTTP/1.1 200", 12) == 0);
        CHECK(strstr((char *)resp, "Content-Type: image/png") != NULL);
        CHECK(strstr((char *)resp, "Content-Length:") != NULL);
        CHECK(sh.successes == 1);
    }
    /* unknown path -> 404, POST -> 405, garbage -> 400 */
    {
        const char *req = "GET /nope HTTP/1.1\r\nAuthorization: Bearer 0123456789abcdef\r\n\r\n";
        CHECK(wifi_http_handle((const uint8_t *)req, strlen(req), resp, sizeof(resp), &c, &st, &sh, &src, pal, 0) > 0);
        CHECK(memcmp(resp, "HTTP/1.1 404", 12) == 0);
    }
    {
        const char *req = "POST /status HTTP/1.1\r\nAuthorization: Bearer 0123456789abcdef\r\n\r\n";
        CHECK(wifi_http_handle((const uint8_t *)req, strlen(req), resp, sizeof(resp), &c, &st, &sh, &src, pal, 0) > 0);
        CHECK(memcmp(resp, "HTTP/1.1 405", 12) == 0);
    }
    CHECK(wifi_http_handle((const uint8_t *)"garbage", 7, resp, sizeof(resp), &c, &st, &sh, &src, pal, 0) > 0);
    CHECK(memcmp(resp, "HTTP/1.1 400", 12) == 0);
    /* oversized request rejected */
    {
        static uint8_t big[WIFI_HTTP_MAX_REQUEST + 1];
        memset(big, 'A', sizeof(big));
        CHECK(wifi_http_handle(big, sizeof(big), resp, sizeof(resp), &c, &st, &sh, &src, pal, 0) > 0);
        CHECK(memcmp(resp, "HTTP/1.1 400", 12) == 0);
    }
    wifi_shot_dispose(&sh);
    /* backend none never claims connected */
    {
        wifi_backend_status_t bs;
        wifi_backend_none.status(NULL, &bs);
        CHECK(bs.state == WIFI_BACKEND_UNSUPPORTED);
        CHECK(wifi_backend_none.init(NULL, &c) != 0);
    }
}

int main(void)
{
    test_config();
    test_screenshot();
    test_http();
    if (failures) { printf("%d FAILURES\n", failures); return 1; }
    printf("all wifi host tests passed\n");
    return 0;
}
