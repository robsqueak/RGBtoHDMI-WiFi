/* Firmware glue for RGBtoHDMI-WiFi.
 *
 * Called from rgb_to_hdmi_main() only:
 *  - wifi_service_init() once, before the first capture call.
 *  - wifi_service_poll_between_frames(capinfo) after rgb_to_fb()
 *    returns and before the next capture starts.
 *
 * Never called from capture_line_* code, interrupts or the VideoCore
 * path. If wifi.ini is absent, invalid or disabled, or if the linked
 * backend is unsupported, this is a no-op and capture is unaffected.
 */
#ifndef WIFI_SERVICE_H
#define WIFI_SERVICE_H

#include "defs.h"

void wifi_service_init(void);
void wifi_service_poll_between_frames(capture_info_t *capinfo);
int  wifi_service_active(void);   /* 1 if config enabled and backend usable */

#endif
