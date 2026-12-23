<div align="center">
  <img src="icon.jpg" width="100" alt="HomeNX2">
  <h1>HomeNX2</h1>
  <p><strong>A native Home Assistant client for Nintendo Switch 2</strong></p>
  <p>0.4.0 alpha · C++20 and SDL2 · English and Spanish · No WebKit required</p>
  <p><a href="docs/README.es.md">Leer en español</a> · <a href="#build-for-switch-2">Build</a> · <a href="#connect-your-home">Connect</a> · <a href="#controls">Controls</a> · <a href="docs/development.md">Development</a></p>
  <img src="docs/images/home.png" width="900" alt="HomeNX2 home screen showing presence, lights, weather and six readings">
  <p><em>Desktop capture at 1280 × 720 with simulated devices.</em></p>
</div>

Check which lights are on, see who's home and toggle a device with a Joy-Con. HomeNX2 draws its own interface and connects directly to your existing Home Assistant server through the REST API. You can try the demo without an account.

> **Alpha status** — This repository ships source code. Desktop tests use simulated data. The Switch 2 build, networking and return to hbmenu still need verification on hardware for this version.

## Make the dashboard yours

HomeNX2 starts with six readings instead of a list of every entity. Pick a tile with **A** to assign any entity. Your choices take priority, followed by HomeNX2 favorites and a mix of available devices. Press **ZL** to return a tile to automatic selection. Favorites and assignments are stored separately for each server URL.

<img src="docs/images/interior.png" width="820" alt="Interior view with six isometric tiles for the selected entities">

**Y** switches between the house and an isometric overview. Both are illustrations. The app does not import Lovelace cards, areas or the physical layout of your home. No specific brand, solar installation or vehicle is required.

- Home refreshes from `/api/states` about every ten seconds. Press **X** to request a fresh reading.
- Lights, switches, fans and input booleans support confirmed on/off actions. Other entities are read-only.
- The sidebar shows up to three available groups. A dash means no reading. A question mark indicates a partial count. Check Home Assistant directly if the connection drops.

## Build for Switch 2

Use Linux or WSL2 with Docker and a working [ounce-devkit](https://github.com/ouncebrew/ounce-devkit) image containing libounce and `switch2_rules`. The default image name is `ounce-devkit`. This client assumes you already have a compatible homebrew environment.

```bash
git clone https://github.com/amariscalc/HomeNX2.git
cd HomeNX2
bash switch2.sh
```

The script mounts the project in a temporary container and installs missing SDL2, curl and Mbed TLS portlibs. Internet access may be required. To use a different local image, run `IMAGE=my-image:tag bash switch2.sh`.

Copy **`dist/switch/HomeNX2/HomeNX2.nro`** to **`sdmc:/switch/HomeNX2/HomeNX2.nro`**. Keep any existing settings. Launch HomeNX2 from hbmenu and select the demo or connect your server.

## Connect your home

Use your Home Assistant base URL, such as `https://ha.example.org`, without a dashboard path. In your Home Assistant profile, create a long-lived access token for this device. Use an account with only the permissions you need.

1. Choose phone setup and scan the QR code on the same trusted Wi-Fi network. The console serves a temporary HTTPS page for three minutes. The QR contains a one-time pairing secret. Keep it private.
2. Before entering credentials, compare the full SHA-256 certificate fingerprint in the phone browser with the one on the console. If you cannot verify it, cancel and use manual entry.
3. Enter the server URL and token on the phone. Send them and confirm the displayed address on the console with **A**. Press **B** to cancel.

QR and manual entry keep the token in memory for the session. For file setup, copy [servidor.ejemplo.json](servidor.ejemplo.json) to `servidor.json` next to the NRO. **That file stores the token in plain text.** Never share it or upload the contents of your SD card. Revoke a lost device's token in Home Assistant.

Prefer HTTPS. Local HTTP requires explicit opt-in and sends the token unencrypted between the console and Home Assistant, even when phone pairing uses HTTPS. Only private IPv4 addresses and supported `.local` names are accepted for HTTP.

## Controls

| Input | Action |
| --- | --- |
| D-pad / touch | Navigate or select a tile |
| A / B | Select or confirm / go back |
| L / R | Change tab |
| ZL / ZR | Previous / next list page. ZL on Home restores automatic selection |
| Y | Switch home view or toggle a favorite in a list |
| X / − | Refresh / search all entities |
| + | Request exit |

## Troubleshooting

| Symptom | First check |
| --- | --- |
| Cannot resolve a `.local` host | Try the server's private IPv4 address for local HTTP. Keep the matching hostname for HTTPS. |
| 401 | Verify the token belongs to this server and has not been revoked. |
| TLS error | Check the console clock, hostname and certificate chain. For a private CA, add its trusted root to `romfs/cacert.pem` before building. |
| QR page won't open | Check Wi-Fi client isolation and generate a fresh QR. No router port forwarding is required. |
| Missing NRO | Read the last build error and check `dist/switch/HomeNX2/` in the project directory. |

[Build and test on Linux](docs/development.md) · [Report a bug](https://github.com/amariscalc/HomeNX2/issues)

Include the version, platform, steps and sanitized error text. Remove tokens, QR codes, home layouts, personal names and private URLs from reports.

## Credits

Created by [Alberto Antonio Mariscal Casado](https://github.com/amariscalc). Independent community project, unaffiliated with Nintendo and Home Assistant.

Thanks to [ounce-devkit](https://github.com/ouncebrew/ounce-devkit), SDL2, curl, Mbed TLS, Project Nayuki's QR Code generator, nlohmann/json, stb and Outfit. See the [third-party notices](docs/development.md#third-party-notices).
