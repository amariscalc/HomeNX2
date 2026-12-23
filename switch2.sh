#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
docker run --rm -v "$PWD:/work/HomeNX2" -w /work/HomeNX2 --entrypoint /bin/bash "${IMAGE:-ounce-devkit}" -ec '
test -f "$DEVKITPRO/libounce/switch2_rules" || { echo "Se necesita ounce-devkit actualizado"; exit 1; }
if ! command -v pkg-config >/dev/null; then apt-get update && apt-get install -y pkg-config; fi
export PKG_CONFIG_LIBDIR="$DEVKITPRO/portlibs/switch/lib/pkgconfig"
export PKG_CONFIG_PATH=
prefix="$DEVKITPRO/portlibs/switch"
if ! pkg-config --exists sdl2 libcurl || ! test -s "$prefix/lib/libmbedtls.a"; then
 dkp-pacman -Sy --needed --noconfirm switch-sdl2 switch-curl switch-mbedtls
fi
dkp-pacman -Q switch-mbedtls
for f in include/mbedtls/ssl.h include/mbedtls/constant_time.h lib/libmbedtls.a lib/libmbedx509.a lib/libmbedcrypto.a; do
 test -s "$prefix/$f" || { echo "Falta $prefix/$f en las portlibs. Comprueba switch-mbedtls 2.28.10."; exit 1; }
done
pkg-config --static --libs sdl2 libcurl
make clean && make -j2
test -s HomeNX2.nro
mkdir -p dist/switch/HomeNX2
cp HomeNX2.nro dist/switch/HomeNX2/
'
if [ -f HomeNX2-CasaHolo.json ]; then cp HomeNX2-CasaHolo.json dist/switch/HomeNX2/; fi
if command -v python3 >/dev/null; then
  python3 tests/metadata.py dist/switch/HomeNX2/HomeNX2.nro
fi
printf 'NRO: %s/dist/switch/HomeNX2/HomeNX2.nro\n' "$PWD"
