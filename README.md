# VSCP Level II Raw Ethernet Driver

[![License](https://img.shields.io/github/license/grodansparadis/vscpl2drv-raweth)](./LICENSE)
[![Linux](https://github.com/grodansparadis/vscpl2drv-raweth/actions/workflows/build-linux.yml/badge.svg)](https://github.com/grodansparadis/vscpl2drv-raweth/actions/workflows/build-linux.yml)
[![Raspberry Pi](https://github.com/grodansparadis/vscpl2drv-raweth/actions/workflows/build-raspberry-pi.yml/badge.svg)](https://github.com/grodansparadis/vscpl2drv-raweth/actions/workflows/build-raspberry-pi.yml)
[![macOS](https://github.com/grodansparadis/vscpl2drv-raweth/actions/workflows/build-macos.yml/badge.svg)](https://github.com/grodansparadis/vscpl2drv-raweth/actions/workflows/build-macos.yml)
[![GitHub stars](https://img.shields.io/github/stars/grodansparadis/vscpl2drv-raweth)](https://github.com/grodansparadis/vscpl2drv-raweth/stargazers)
[![Last commit](https://img.shields.io/github/last-commit/grodansparadis/vscpl2drv-raweth)](https://github.com/grodansparadis/vscpl2drv-raweth/commits/master)
[![Documentation](https://img.shields.io/badge/docs-Docsify-blue)](./docs/)

**Documentation:** <https://grodansparadis.github.io/vscpl2drv-raweth/>

This is a VSCP Level II driver for sending and receiving VSCP events over raw
Ethernet.

## Requirements

On Debian or Raspberry Pi OS, install the build dependencies:

```bash
sudo apt install build-essential cmake pkg-config libpcap-dev libexpat1-dev \
  libssl-dev libspdlog-dev nlohmann-json3-dev
```

Build and test with:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

The first CMake configure downloads the pinned VSCP sources automatically.
The shared library is `build/libvscpl2drv-raweth.so`. CI uploads Linux x86-64,
Raspberry Pi 32-bit ARMv6, Raspberry Pi 64-bit, and macOS artifacts. The ARMv6
build also supports the original Raspberry Pi and Pi Zero. macOS build
instructions are in the [documentation](./docs/build.md).

See the [Docsify documentation](./docs/README.md) for driver configuration.
The directories [`linux/`](./linux/) and [`win32/`](./win32/) contain the legacy
implementations.

For a hardware-verified ESP32 and LAN8720A example node, see
[`vscp-demo-esp32-raw-eth/`](./vscp-demo-esp32-raw-eth/) and the
[demo documentation](./docs/demo.md). Connection diagrams and related
ESP32 Ethernet hardware are available in the
[Frankfurt Ethernet module repository](https://github.com/grodansparadis/can4vscp-frankfurt-eth).

For additional background, see the
[legacy driver documentation](http://www.vscp.org/docs/vscpd/doku.php?id=level2_driver_raw_ethernet).

## License

This project is released under the [MIT license](./LICENSE).

Copyright (C) 2000-2026 Ake Hedman and contributors, Grodans Paradis AB.

## Manual as PDF

The whole manual is available as a PDF:
[vscpl2drv-raweth.pdf](https://github.com/grodansparadis/vscpl2drv-raweth/releases/download/docs-latest/vscpl2drv-raweth.pdf) (latest, made from the docs on master).
Every release includes the PDF manual of its own version, made by the
**PDF manual** workflow; see [docs/tools/README.md](docs/tools/README.md).
