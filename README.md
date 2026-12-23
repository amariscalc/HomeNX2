<div align="center">
  <img src="icon.jpg" width="100" alt="HomeNX2">
  <h1>HomeNX2</h1>
  <p><strong>A native Home Assistant client for Nintendo Switch 2</strong></p>
  <p>0.4.8 alpha · C++20 and SDL2 · English / Español · No WebKit</p>
  <p><a href="docs/README.es.md">Leer en español</a> · <a href="#build-for-switch-2">Build</a> · <a href="#connect-your-home">Connect</a> · <a href="#controls">Controls</a></p>
  <img src="docs/images/exterior-048.png" width="900" alt="Home dashboard with interactive presence, lights and alerts">
</div>

HomeNX2 connects to your existing Home Assistant server using its REST API. It does not need a browser or a Lovelace dashboard. Use the controller or touchscreen to browse your home and operate supported accessories.

> **Alpha:** source code only. Screenshots in this README are desktop SDL2 renders with fictional devices; Switch 2 hardware, real integrations and return to hbmenu require verification.

## What's new in 0.4.8

### One climate control panel

Set the target temperature with a slider and select the supported HVAC, fan, preset and swing modes in the same panel. Change the temperature with Left/Right or drag the slider, then press A or Apply. Other actions remain accessible without pressing B. The active options are marked and the panel stays open while a command refreshes. Available controls are discovered from each climate entity; not every device exposes every mode or temperature range.

<img src="docs/images/climate-048.png" width="900" alt="Climate control with slider and mode buttons in one panel">

### Your rooms, not a fixed house layout

Switch between exterior and interior with Y or the view button. The interior illustration matches the exterior's visual style; the room buttons are generated from Home Assistant's areas and floors and show the actual accessories in each area. There is no imported floor plan. Unassigned accessories appear in an Unassigned group. If area lookup fails, the Rooms tab displays a warning.

<img src="docs/images/interior-048.png" width="900" alt="Illustrative cutaway house with Home Assistant room shortcuts">

### Interactive home summary

Select Alerts, At home or Lights with the controller or touch.
- **Alerts:** view active alerts, such as an open door, low battery or offline accessory.
- **At home:** view the known people and their presence states.
- **Lights:** see on/off states and toggle individual lights directly.
- The six readings on the right can be assigned or controlled, depending on their entity.

| Presence | Lights |
| --- | --- |
| <img src="docs/images/presence-048.png" width="440" alt="Presence popup"> | <img src="docs/images/lights-048.png" width="440" alt="Light control popup"> |

[Alert details](docs/images/alerts-048.png) · [Room accessories](docs/images/room-048.png)

Counts can be partial or unavailable. Alerts are not a substitute for a dedicated safety or alarm system.

## Build for Switch 2

Use Linux or WSL2 with Docker and a working [ounce-devkit](https://github.com/ouncebrew/ounce-devkit) image containing libounce and `switch2_rules`.

```bash
git clone https://github.com/amariscalc/HomeNX2.git
cd HomeNX2
bash switch2.sh
```

The script uses the local image `ounce-devkit`, installs missing SDL2, curl and Mbed TLS portlibs, builds the NRO and checks its metadata. Use `IMAGE=my-image:tag bash switch2.sh` for another local image.

Copy `dist/switch/HomeNX2/HomeNX2.nro` to `sdmc:/switch/HomeNX2/HomeNX2.nro`. Keep your existing configuration.

## Connect your home

Use the Home Assistant base URL (no Lovelace or API suffix) and a long-lived access token from your profile. Use a dedicated account with the minimum permissions required.

- Configure by QR, manual entry or `servidor.json` (see [example](servidor.ejemplo.json)).
- For QR setup, use the same trusted Wi-Fi network. Verify the complete certificate fingerprint displayed by the console against the certificate shown by the browser before entering credentials. If you cannot verify it, cancel and use manual entry.
- After a successful connection, settings are saved beside the NRO and **Enter my home** appears on the next launch.
- The configuration stores the token in plaintext. Never share it, screenshots of credentials, QR codes or private home profiles. Revoke a lost device's token.
- Prefer HTTPS. Local HTTP requires explicit opt-in and sends the token unencrypted.

## Controls

| Input | Action |
| --- | --- |
| D-pad / touch | Navigate controls and room buttons |
| A / B | Select or apply / go back |
| L / R | Change tab |
| ZL / ZR | Previous / next page; on exterior ZL restores automatic selection for the focused metric |
| Y | Switch exterior / interior, or favorite an accessory |
| X / − | More actions (list) / refresh (home) / search |
| + | Request exit |

Accessories are filtered by supported device domains. Favorites and assigned summary readings are saved per server URL. The client refreshes states about every ten seconds outside modal controls. Devices are operated through the Home Assistant API.

## Desktop development

See [build and test instructions](docs/development.md). Report bugs with the version, platform, reproduction steps and sanitized log text. Never include a real token, QR, private address or home layout.

## Credits

Created by [Alberto Antonio Mariscal Casado](https://github.com/amariscalc). Independent community project, not affiliated with Nintendo or Home Assistant. Thanks to ounce-devkit, SDL2, curl, Mbed TLS, Project Nayuki's QR Code generator, nlohmann/json, stb and Outfit. See licenses in `vendor/`.
