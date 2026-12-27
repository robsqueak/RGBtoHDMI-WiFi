#define _POSIX_C_SOURCE 200809L
/* See wifi_config.h. */
#include "wifi_config.h"
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <ctype.h>

static void copy_bounded(char *dst, size_t cap, const char *src, size_t len, int *ok)
{
    if (len >= cap) { *ok = 0; return; }
    memcpy(dst, src, len);
    dst[len] = '\0';
    *ok = 1;
}

/* Trim leading/trailing space, tab and CR in place; returns new start. */
static char *trim(char *s)
{
    size_t n;
    while (*s == ' ' || *s == '\t' || *s == '\r') s++;
    n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r'))
        s[--n] = '\0';
    return s;
}

static int parse_bool(const char *v, int *out)
{
    if (!strcmp(v, "1") || !strcasecmp(v, "true") || !strcasecmp(v, "yes")) { *out = 1; return 0; }
    if (!strcmp(v, "0") || !strcasecmp(v, "false") || !strcasecmp(v, "no")) { *out = 0; return 0; }
    return -1;
}

static int parse_port(const char *v, int *out)
{
    char *endp = NULL;
    long n;
    if (!*v) return -1;
    n = strtol(v, &endp, 10);
    if (endp == v || *endp != '\0' || n < 1 || n > 65535) return -1;
    *out = (int)n;
    return 0;
}

void wifi_config_defaults(wifi_config_t *cfg)
{
    memset(cfg, 0, sizeof(*cfg));
    cfg->wifi_enabled = 0;
    cfg->http_enabled = 0;
    cfg->diagnostics_enabled = 0;
    cfg->http_port = 80;
    strcpy(cfg->country, "GB");
    strcpy(cfg->hostname, "rgb2hdmi");
}

int wifi_config_parse(const char *text, size_t len, wifi_config_t *cfg)
{
    const char *section = "";
    size_t i = 0;
    if (!text || !cfg) return -1;
    wifi_config_defaults(cfg);
    while (i < len) {
        size_t j = i;
        char line[256];
        size_t llen;
        while (j < len && text[j] != '\n') j++;
        llen = j - i;
        if (llen >= sizeof(line)) { cfg->error_count++; i = (j < len) ? j + 1 : j; continue; }
        memcpy(line, text + i, llen);
        line[llen] = '\0';
        i = (j < len) ? j + 1 : j;

        /* strip comment */
        for (size_t k = 0; line[k]; k++) {
            if (line[k] == ';' || line[k] == '#') { line[k] = '\0'; break; }
        }
        {
            char *p = trim(line);
            char *eq;
            if (!*p) continue;
            if (*p == '[') {
                char *close = strchr(p, ']');
                if (!close) { cfg->error_count++; continue; }
                *close = '\0';
                section = p + 1;
                /* section name is copied into a static-ish buffer below via strncpy into a local */
                /* Use a small persistent buffer: store in a static array. */
                static char secbuf[32];
                strncpy(secbuf, section, sizeof(secbuf) - 1);
                secbuf[sizeof(secbuf) - 1] = '\0';
                section = secbuf;
                continue;
            }
            eq = strchr(p, '=');
            if (!eq) { cfg->error_count++; continue; }
            *eq = '\0';
            {
                char *vp = trim(eq + 1);
                char *kp = p;
                *eq = '\0';
                kp = trim(kp);
                /* strip surrounding quotes */
                if (vp[0] == '"' && vp[strlen(vp) - 1] == '"' && strlen(vp) >= 2) {
                    vp[strlen(vp) - 1] = '\0'; vp++;
                }
                if (!strcmp(section, "wifi")) {
                    int ok = 1, b;
                    if (!strcmp(kp, "enabled")) { if (parse_bool(vp, &b)) ok = 0; else cfg->wifi_enabled = b; }
                    else if (!strcmp(kp, "ssid")) copy_bounded(cfg->ssid, sizeof(cfg->ssid), vp, strlen(vp), &ok);
                    else if (!strcmp(kp, "password")) copy_bounded(cfg->password, sizeof(cfg->password), vp, strlen(vp), &ok);
                    else if (!strcmp(kp, "country")) copy_bounded(cfg->country, sizeof(cfg->country), vp, strlen(vp), &ok);
                    else if (!strcmp(kp, "hostname")) copy_bounded(cfg->hostname, sizeof(cfg->hostname), vp, strlen(vp), &ok);
                    if (!ok) cfg->error_count++;
                } else if (!strcmp(section, "http")) {
                    int ok = 1, b;
                    if (!strcmp(kp, "enabled")) { if (parse_bool(vp, &b)) ok = 0; else cfg->http_enabled = b; }
                    else if (!strcmp(kp, "port")) { if (parse_port(vp, &cfg->http_port)) ok = 0; }
                    else if (!strcmp(kp, "token")) copy_bounded(cfg->token, sizeof(cfg->token), vp, strlen(vp), &ok);
                    if (!ok) cfg->error_count++;
                } else if (!strcmp(section, "diagnostics")) {
                    int b;
                    if (!strcmp(kp, "enabled") && !parse_bool(vp, &b)) cfg->diagnostics_enabled = b;
                    else cfg->error_count++;
                } else {
                    /* unknown section: ignore, not an error */
                }
            }
        }
    }
    cfg->valid = 1;
    return 0;
}

int wifi_config_validate(const wifi_config_t *cfg)
{
    if (!cfg || !cfg->valid) return -1;
    if (cfg->country[0] && (strlen(cfg->country) != 2 ||
        !isupper((unsigned char)cfg->country[0]) || !isupper((unsigned char)cfg->country[1])))
        return -1;
    if (cfg->hostname[0] && strlen(cfg->hostname) > WIFI_HOSTNAME_MAX) return -1;
    if (cfg->wifi_enabled) {
        if (!cfg->ssid[0] || strlen(cfg->ssid) > WIFI_SSID_MAX) return -1;
        if (strlen(cfg->password) < 8 || strlen(cfg->password) > WIFI_PASSWORD_MAX) return -1;
    }
    if (cfg->http_enabled) {
        if (cfg->http_port < 1 || cfg->http_port > 65535) return -1;
        if (strlen(cfg->token) < 8) return -1;
    }
    return 0;
}

int wifi_token_equal(const char *a, const char *b)
{
    size_t la, lb, n;
    unsigned char diff = 0;
    if (!a || !b) return 0;
    la = strlen(a); lb = strlen(b);
    n = la > lb ? la : lb;
    for (size_t i = 0; i < n; i++) {
        unsigned char ca = i < la ? (unsigned char)a[i] : 0;
        unsigned char cb = i < lb ? (unsigned char)b[i] : 0;
        diff |= (unsigned char)(ca ^ cb);
    }
    return (diff == 0 && la == lb) ? 1 : 0;
}
