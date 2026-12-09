# ESP32 demo node

The repository contains a complete ESP-IDF demo node in
[`vscp-demo-esp32-raw-eth/`](https://github.com/grodansparadis/vscpl2drv-raweth/tree/master/vscp-demo-esp32-raw-eth)
that talks to this driver over raw Ethernet:

* Receives VSCP CLASS1.CONTROL TurnOn (30,5) and TurnOff (30,6) events and
  switches an LED.
* Sends a CLASS1.INFORMATION Button event (20,1) on a debounced button press.

It uses the same compact 35-byte frame layout as the driver (`src/frame.h`,
EtherType `0x257e`, version byte 1), and the driver test suite
(`tests/frame-test.cpp`) verifies that the demo's frames and the driver's
encoder/decoder stay interoperable.

## Hardware verification

The demo has been verified end to end on real hardware: an ESP32-DevKitC
(ESP32-D0WDQ6) wired to a LAN8720 Ethernet daughter board, with a Linux host
on the same Layer-2 segment sending and capturing raw `0x257e` frames.

Verified behavior:

* Ethernet link comes up and stays up (10 Mbit/s limited auto-negotiation).
* TurnOn/TurnOff frames sent from the host switch the LED on and off.
* Button events arrive on the host as class 20, type 1 with data
  `01 zone subzone 00 00 00 00`.

Two configuration options were added during bring-up and are available in
`idf.py menuconfig` under **VSCP raw Ethernet demo**:

* **50 MHz oscillator enable GPIO** — driven high before Ethernet
  initialization for boards that gate the RMII reference clock (GPIO17 on the
  tested daughter board, GPIO16 on a WT32-ETH01). Without it the EMAC fails
  with `emac_esp32_init: reset timeout`.
* **Limit Ethernet link to 10 Mbit/s** — restricts auto-negotiation to
  10BASE-T. Use it when a 100 Mbit/s link flaps on jumper-wired modules or
  marginal supplies.

See the demo's
[README](https://github.com/grodansparadis/vscpl2drv-raweth/blob/master/vscp-demo-esp32-raw-eth/README.md)
for wiring tables, strapping-pin caveats, build and flash instructions, and
host-side testing with `tcpdump`.

Raw Ethernet frames are broadcast and unauthenticated: use a trusted network;
any peer on the segment can control the node.
