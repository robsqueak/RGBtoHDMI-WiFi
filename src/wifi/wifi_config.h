/* Wi-Fi configuration parsing for RGBtoHDMI-WiFi.
 *
 * Pure C, no hardware dependencies. Parses the INI-style wifi.ini file
 * from the FAT SD card. Networking is disabled by default. Secrets are
 * never logged by this module (callers must not log them either).
 *
 * Licence: GPL-3.0 (same as the RGBtoHDMI project).
 */
#ifndef WIFI_CONFIG_H
#define WIFI_CONFIG_H

#include <stdint.h>
#include <stddef.h>

#define WIFI_SSID_MAX        32   /* bytes, excluding NUL */
#define WIFI_PASSWORD_MAX    63
#define WIFI_HOSTNAME_MAX    31
#define WIFI_TOKEN_MAX       63
#define WIFI_COUNTRY_MAX     2
#define WIFI_CONFIG_MAX_LEN  4096

typedef struct {
    int  wifi_enabled;          /* 0/1 */
    char ssid[WIFI_SSID_MAX + 1];
    char password[WIFI_PASSWORD_MAX + 1];
    char country[WIFI_COUNTRY_MAX + 1];   /* e.g. "GB" */
    char hostname[WIFI_HOSTNAME_MAX + 1];

    int  http_enabled;          /* 0/1 */
    int  http_port;             /* 1..65535, default 80 */
    char token[WIFI_TOKEN_MAX + 1];

    int  diagnostics_enabled;   /* 0/1 */
    int  valid;                 /* 1 if parsed and validated */
    int  error_count;           /* number of rejected/ignored bad lines */
} wifi_config_t;

void wifi_config_defaults(wifi_config_t *cfg);

/* Parse `len` bytes of INI text into cfg (initialised to defaults first).
 * Returns 0 on success (cfg->valid may still be 0 if wifi/http are
 * disabled or the file is empty), -1 on a hard parse failure.
 * Over-long values, bad booleans, bad ports and out-of-range values are
 * rejected per-line (error_count incremented) rather than overflowing. */
int wifi_config_parse(const char *text, size_t len, wifi_config_t *cfg);

/* Validate a parsed config for use. Returns 0 if usable, -1 if not.
 * Rules: wifi enabled requires SSID (1..32) and WPA2 password (8..63);
 * http enabled requires a token of at least 8 chars and a valid port;
 * country, when set, must be exactly two A-Z letters. */
int wifi_config_validate(const wifi_config_t *cfg);

/* Constant-time-ish comparison for bearer tokens. Returns 1 if equal. */
int wifi_token_equal(const char *a, const char *b);

#endif
