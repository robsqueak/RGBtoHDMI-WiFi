/* See wifi_http.h. */
#include "wifi_http.h"
#include <string.h>
#include <stdio.h>
#include <ctype.h>

static const char *const kIndexHtml =
"<!DOCTYPE html>\n<html lang=\"en\"><head><meta charset=\"utf-8\">\n"
"<title>RGBtoHDMI Wi-Fi Screenshot</title>\n"
"<style>body{font-family:sans-serif;margin:2em}button{font-size:1.1em;padding:.5em 1em}</style></head>\n"
"<body><h1>RGBtoHDMI Wi-Fi Screenshot</h1>\n"
"<p>Enter the bearer token from <code>wifi.ini</code> (stored only in this browser tab):</p>\n"
"<input id=\"token\" type=\"password\" size=\"32\" autocomplete=\"off\"> <button id=\"save\">Save token</button>\n"
"<p><button id=\"capture\">Capture Screenshot</button> "
"<button id=\"download\" disabled>Download PNG</button> "
"<button id=\"status\">Refresh status</button></p>\n"
"<pre id=\"statusOut\"></pre><img id=\"preview\" alt=\"Latest screenshot\">\n"
"<script>\n"
"let token = sessionStorage.getItem('rgb2hdmi-token') || '';\n"
"document.getElementById('save').onclick = () => { token = document.getElementById('token').value; sessionStorage.setItem('rgb2hdmi-token', token); };\n"
"async function get(path) { const r = await fetch(path, {headers: {'Authorization': 'Bearer ' + token}}); if (!r.ok) throw new Error('HTTP ' + r.status); return r; }\n"
"document.getElementById('capture').onclick = async () => { try { const r = await get('/screenshot.png'); const blob = await r.blob(); const url = URL.createObjectURL(blob); document.getElementById('preview').src = url; document.getElementById('download').disabled = false; document.getElementById('download').onclick = () => { const a = document.createElement('a'); a.href = url; a.download = 'amiga.png'; a.click(); }; } catch (e) { document.getElementById('statusOut').textContent = String(e); } };\n"
"document.getElementById('status').onclick = async () => { try { document.getElementById('statusOut').textContent = await (await get('/status')).text(); } catch (e) { document.getElementById('statusOut').textContent = String(e); } };\n"
"</script></body></html>\n";

static int ci_equal(const char *a, const char *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return 0;
    }
    return 1;
}

static int send_text(uint8_t *resp, size_t cap, int code, const char *reason,
                     const char *ctype, const char *body, size_t body_len)
{
    int n = snprintf((char *)resp, cap,
        "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
        "Cache-Control: no-store\r\nConnection: close\r\n\r\n",
        code, reason, ctype, body_len);
    if (n < 0 || (size_t)n + body_len > cap) return -1;
    memcpy(resp + n, body, body_len);
    return n + (int)body_len;
}

static int send_error(uint8_t *resp, size_t cap, int code, const char *reason)
{
    return send_text(resp, cap, code, reason, "text/plain", reason, strlen(reason));
}

static int authorised(const char *auth, const wifi_config_t *cfg)
{
    if (!cfg || !cfg->token[0]) return 1; /* no token configured: open (config validation requires one when http enabled) */
    if (!auth) return 0;
    if (strncmp(auth, "Bearer ", 7) != 0) return 0;
    return wifi_token_equal(auth + 7, cfg->token);
}

static void json_escape(char *dst, size_t cap, const char *src)
{
    size_t o = 0;
    if (!src) src = "";
    for (size_t i = 0; src[i] && o + 2 < cap; i++) {
        if (src[i] == '"' || src[i] == '\\') dst[o++] = '\\';
        dst[o++] = src[i];
    }
    dst[o] = '\0';
}

int wifi_http_handle(const uint8_t *req, size_t req_len,
                     uint8_t *resp, size_t resp_cap,
                     const wifi_config_t *cfg,
                     const wifi_http_status_t *status,
                     wifi_shot_t *shot,
                     const wifi_frame_source_t *src,
                     const uint8_t palette[256][3],
                     uint32_t now_ms)
{
    char method[16], path[128], auth[128];
    const char *line_end, *p;
    size_t line_len;
    int is_get = 0;

    if (!req || !resp || !cfg || req_len == 0 || req_len > WIFI_HTTP_MAX_REQUEST)
        return send_error(resp, resp_cap, 400, "Bad Request");
    if (!cfg->http_enabled) return send_error(resp, resp_cap, 503, "Service Unavailable");

    line_end = memchr(req, '\n', req_len);
    if (!line_end) return send_error(resp, resp_cap, 400, "Bad Request");
    line_len = (size_t)(line_end - (const char *)req);
    if (line_len >= sizeof(method) + sizeof(path) + 16)
        return send_error(resp, resp_cap, 414, "URI Too Long");
    {
        char line[256];
        if (line_len >= sizeof(line)) return send_error(resp, resp_cap, 400, "Bad Request");
        memcpy(line, req, line_len);
        line[line_len] = '\0';
        if (sscanf(line, "%15s %127s", method, path) != 2)
            return send_error(resp, resp_cap, 400, "Bad Request");
    }
    is_get = !strcmp(method, "GET");
    if (!is_get) return send_error(resp, resp_cap, 405, "Method Not Allowed");

    /* Scan headers for Authorization (bounded, case-insensitive). */
    auth[0] = '\0';
    p = (const char *)line_end + 1;
    while ((size_t)(p - (const char *)req) < req_len && *p && *p != '\n') {
        const char *eol = memchr(p, '\n', req_len - (size_t)(p - (const char *)req));
        const char *colon;
        if (!eol) break;
        colon = memchr(p, ':', (size_t)(eol - p));
        if (colon && (size_t)(colon - p) >= 13 && ci_equal(p, "Authorization", 13)) {
            const char *v = colon + 1;
            while (*v == ' ' || *v == '\t') v++;
            strncpy(auth, v, sizeof(auth) - 1);
            auth[sizeof(auth) - 1] = '\0';
            {
                size_t al = strlen(auth);
                while (al && (auth[al - 1] == '\r' || auth[al - 1] == '\n' || auth[al - 1] == ' ' || auth[al - 1] == '\t'))
                    auth[--al] = '\0';
            }
        }
        p = eol + 1;
    }

    if (!strcmp(path, "/health"))
        return send_text(resp, resp_cap, 200, "OK", "text/plain", "ok\n", 3);

    if (!authorised(auth, cfg))
        return send_error(resp, resp_cap, 401, "Unauthorized");

    if (!strcmp(path, "/")) {
        return send_text(resp, resp_cap, 200, "OK", "text/html",
                         kIndexHtml, strlen(kIndexHtml));
    }

    if (!strcmp(path, "/status")) {
        char body[1024], ip[16] = "", host[32] = "", ver[64] = "", git[64] = "";
        const wifi_backend_status_t *b = status ? &status->backend : NULL;
        if (b) { strncpy(ip, b->ip, sizeof(ip) - 1); strncpy(host, b->hostname, sizeof(host) - 1); }
        if (status) {
            if (status->firmware_version) strncpy(ver, status->firmware_version, sizeof(ver) - 1);
            if (status->git_version) strncpy(git, status->git_version, sizeof(git) - 1);
        }
        {
            char ipj[32], hostj[40], verj[72], gitj[72];
            json_escape(ipj, sizeof(ipj), ip);
            json_escape(hostj, sizeof(hostj), host);
            json_escape(verj, sizeof(verj), ver);
            json_escape(gitj, sizeof(gitj), git);
            snprintf(body, sizeof(body),
                "{\"firmware\":\"%s\",\"git\":\"%s\",\"hostname\":\"%s\",\"ip\":\"%s\","
                "\"backend_state\":%d,\"rssi_dbm\":%d,\"video\":{%d,%d,%d},\"sync\":%d,"
                "\"uptime_s\":%u,\"shots\":{%u,%u,%u},\"last_error\":%d}\n",
                verj, gitj, hostj, ipj,
                b ? (int)b->state : 0, b ? b->rssi_dbm : 0,
                status ? status->video_width : 0, status ? status->video_height : 0,
                status ? status->video_bpp : 0, status ? status->sync_detected : 0,
                (unsigned)(status ? status->uptime_s : 0),
                (unsigned)((status && status->shot) ? status->shot->requests : 0),
                (unsigned)((status && status->shot) ? status->shot->successes : 0),
                (unsigned)((status && status->shot) ? status->shot->failures : 0),
                (status && status->shot) ? status->shot->last_error : 0);
        }
        return send_text(resp, resp_cap, 200, "OK", "application/json", body, strlen(body));
    }

    if (!strcmp(path, "/screenshot.png")) {
        const uint8_t *png = NULL;
        size_t png_len = 0;
        int n;
        if (!shot || !src) return send_error(resp, resp_cap, 503, "Service Unavailable");
        if (wifi_shot_request(shot, now_ms) != 0)
            return send_error(resp, resp_cap, 409, "Conflict");
        wifi_shot_poll(shot, now_ms, src, palette);
        if (shot->state == WIFI_SHOT_FAILED)
            return send_error(resp, resp_cap, 503, "Service Unavailable");
        if (!wifi_shot_take(shot, &png, &png_len) || !png || png_len == 0)
            return send_error(resp, resp_cap, 503, "Service Unavailable");
        n = snprintf((char *)resp, resp_cap,
            "HTTP/1.1 200 OK\r\nContent-Type: image/png\r\nContent-Length: %zu\r\n"
            "Cache-Control: no-store\r\nContent-Disposition: inline; filename=\"amiga.png\"\r\n"
            "Connection: close\r\n\r\n", png_len);
        if (n < 0 || (size_t)n + png_len > resp_cap) return -1;
        memcpy(resp + n, png, png_len);
        return n + (int)png_len;
    }

    return send_error(resp, resp_cap, 404, "Not Found");
}
