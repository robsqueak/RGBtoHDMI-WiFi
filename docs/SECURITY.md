# Security

Local-network appliance only. Plain HTTP with a configurable bearer
token (`wifi.ini` `[http] token`, minimum 8 chars, required when HTTP
is enabled). The token is stored only in the browser tab
(`sessionStorage`) and sent as `Authorization: Bearer`. Plain HTTP
does not protect the token or screenshots from interception on the
LAN — do not expose this device to untrusted networks or the
Internet. No UPnP, no remote shell, no file browsing, no capture
configuration over the network. Request size (8 KiB), response size,
single outstanding screenshot and 2 s timeout are bounded. Passwords
and tokens are never logged. This release links no transport, so no
network service is actually exposed yet.
