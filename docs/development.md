# Development

[Home](../README.md) · [Español](README.es.md)

## Desktop build

Run from the root directory so the executable can find `romfs/`. Use a C++20 compiler and Mbed TLS 2.28.x headers and libraries. The reference build uses 2.28.10. Check the version supplied by your distribution.

```bash
sudo apt install g++ libsdl2-dev libcurl4-openssl-dev libmbedtls-dev zlib1g-dev python3-venv openssl
bash desktop.sh
./HomeNX2-linux
```

Choose the demo with the arrow keys and Enter. Escape goes back. Q and E cycle tabs. Page Up and Page Down navigate lists.

## Reproduce the checks

Use a fresh checkout. The UI tests write local preferences, fixtures and BMP captures. The network tests use loopback and temporary credentials.

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install Pillow zxing-cpp
SDL_VIDEODRIVER=dummy ./HomeNX2-linux --auto
SDL_VIDEODRIVER=dummy ./HomeNX2-linux --dashboard
python tests/render.py
python tests/pair.py
python tests/local_pair.py
python tests/run.py
python tests/shutdown.py
```

The automatic dashboard test exercises two simulated servers. The large dashboard test includes 818 entities. The other tests cover rendering, QR transfer, HTTPS requests, service confirmation, certificate rejection and shutdown. Test exit from the demo, pairing and an active connection on hardware before reporting hbmenu compatibility.

## Where to start

| File | Responsibility |
| --- | --- |
| [main.cpp](../src/main.cpp) | UI, navigation, worker lifecycle and desktop fixtures |
| [api.hpp](../src/api.hpp) | URL checks, REST requests and state parsing |
| [automatic.hpp](../src/automatic.hpp) and [dashboard.hpp](../src/dashboard.hpp) | Automatic selection, tabs, search and preferences |
| [pair.hpp](../src/pair.hpp) and [pair_tls.hpp](../src/pair_tls.hpp) | Temporary phone setup |
| [profile.hpp](../src/profile.hpp) and [holo.hpp](../src/holo.hpp) | Optional custom geometry and rendering |

The optional Casa Holo importer is experimental and expects a specific JSON schema including ten inverter entries. It requires two matching inverter IDs. It is independent of the automatic dashboard. Keep private profiles outside shared builds. The build script copies a local `HomeNX2-CasaHolo.json` into the output directory if present.

## Third-party notices

- [Makefile template](../vendor/MAKEFILE-LICENSE) and [nlohmann/json](../vendor/JSON-LICENSE) — MIT.
- [Project Nayuki QR Code generator](../src/qrcodegen.hpp) — MIT.
- [Mbed TLS](../vendor/MBEDTLS-LICENSE) — Apache 2.0.
- [Outfit](../vendor/OUTFIT-LICENSE) — SIL Open Font License.
- [stb_image](../vendor/stb_image.h) and [stb_truetype](../vendor/stb_truetype.h) include their license options.
- [Mozilla CA bundle distributed by curl](https://curl.se/docs/caextract.html).
