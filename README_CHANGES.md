# Changes in vscpl2drv-raweth

Every change that goes into a release is listed here, newest release first.
Add each change under **Unreleased** when it is made. When a release is
tagged, rename **Unreleased** to the version and date, and start a new
**Unreleased** section above it.

## v1.2.0 - 2026-12-29

- Packages: Debian packages for amd64, arm64 and armhf (Raspberry Pi OS, ARMv6), which install the driver in `/var/lib/vscp/drivers/level2/`, also in the VSCP apt repository, https://apt.vscp.org. The version (1.2.0) is in CMakeLists.txt. The CI uses spdlog with its own fmt, so the packages do not depend on a fmt library.
- CI: a version tag makes the release, with the changes, the packages and libraries, and the PDF manual (`.github/workflows/release.yml`; run by hand it is a dry run)
- Docs: link to the documentation at the top of the README
- vscp library b77097bc: VSCP event dates read from JSON and XML were one month late, and the legacy JSON key `vscpObId` is read


## 1.1.0 - 2026-12-09

- Added the hardware-verified `vscp-demo-esp32-raw-eth` ESP-IDF demo node:
  an ESP32 + LAN8720A board that switches an LED on CLASS1.CONTROL
  TurnOn/TurnOff and sends CLASS1.INFORMATION Button events using the
  driver's compact frame layout (79a4991)
- Demo menuconfig options for a gated 50 MHz RMII oscillator enable GPIO
  and a 10 Mbit/s auto-negotiation limit for marginal wiring (79a4991)
- Demo interoperability checks added to the frame test suite (79a4991)
- Docsify documentation page for the demo and verified hardware (79a4991)
- Linked the Frankfurt Ethernet module repository for connection diagrams
  (93f5c2e)

## 1.0.0 - 2026-12-08

- Ported the raw Ethernet driver to the current VSCP Level II driver
  interface with libpcap transport (c5d8641)
- Added CI artifact builds for Linux x86-64, Raspberry Pi 32/64-bit and
  macOS (c5d8641, 6dc6650)
- Added development presets and repository settings (73fa254)
- Removed the unused VSCP submodule; pinned VSCP sources are downloaded at
  configure time (5c5eff4)
- Docsify documentation and updated funding and copyright information
  (f3a7ebc)
