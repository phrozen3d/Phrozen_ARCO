# ota (ota_control)

Online update service. It checks Phrozen's update server for new firmware, downloads
packages to `/tmp`, reports progress to `voronFDM` over TCP `127.0.0.1:8809`, and
registers the printer with the Phrozen cloud. Uses libcurl/OpenSSL (HTTPS) and
Eclipse Paho MQTT C (`third_party/paho-mqtt`).

**Source version: V1.9.9** (`SW_VER 16.16.25099`). It contains every function of the
official V1.9.9 `ota_control`; see
[docs/verification.md](../docs/verification.md).

## Device credentials

The API token and the request-signing key are **not** in this repository. They are
read on the printer at run time:

| Credential | Source (first match wins) |
| --- | --- |
| API token | `$PRZ_OTA_TOKEN`, file `$PRZ_OTA_TOKEN_FILE`, `/etc/phrozen/ota_token` |
| Signing key (PEM) | file `$PRZ_OTA_KEY_FILE`, `/etc/phrozen/ota_private_key.pem` |

Without them the service still runs, but the server rejects update checks. Printing
and USB updates are not affected. The default paths can be changed at build time with
`-DPRZ_OTA_TOKEN_FILE=...` and `-DPRZ_OTA_KEY_FILE=...`.

Build: `make` (see [docs/building.md](../docs/building.md)).
