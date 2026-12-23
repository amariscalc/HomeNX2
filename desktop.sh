#!/bin/sh
set -eu
cd "$(dirname "$0")"
c++ -std=c++20 -O1 -Ivendor src/main.cpp src/qrcodegen.cpp -o HomeNX2-linux -lSDL2 -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -lz -pthread
