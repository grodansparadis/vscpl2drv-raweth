# ESP32 NodeMCU raw Ethernet demo

This ESP-IDF demo receives VSCP CLASS1.CONTROL TurnOn (30,5) and TurnOff
(30,6) events to control an LED. A debounced button press sends a
CLASS1.INFORMATION Button event (20,1). It uses the wire layout implemented by
this repository's driver in `src/frame.h`, including its version byte of 1 and
the compact 35-byte header. This is **not** the newer, differently laid out
version-1 frame in the published VSCP raw Ethernet specification.

## Hardware

Use an original ESP32 NodeMCU/ESP32-WROOM development board (not an ESP32-S2,
S3, C3, or C6), an SMSC/Microchip LAN8720A RMII PHY module with RJ45/magnetics,
and a stable 50 MHz RMII reference clock shared by the PHY and the ESP32.
The PHY must provide a 3.3 V-compatible 50 MHz output to GPIO0; a module with
only a 25 MHz crystal and no 50 MHz output is insufficient without an
appropriate external clock. Check the actual module schematic and supply
requirements; don't apply 5 V to ESP32 GPIOs.
The demo uses ESP-IDF's generic IEEE 802.3 PHY driver for the LAN8720A.
Connection diagrams and schematics for comparable ESP32 + Ethernet hardware
are available in the
[Frankfurt Ethernet module repository](https://github.com/grodansparadis/can4vscp-frankfurt-eth)
(see its [`esp32-version`](https://github.com/grodansparadis/can4vscp-frankfurt-eth/tree/master/esp32-version)
and [`esp32-version-poe`](https://github.com/grodansparadis/can4vscp-frankfurt-eth/tree/master/esp32-version-poe)
directories).

| LAN8720A signal | ESP32 GPIO |
| --- | --- |
| REF_CLK, 50 MHz output | 0 |
| TXD0 | 19 |
| TXD1 | 22 |
| TX_EN | 21 |
| RXD0 | 25 |
| RXD1 | 26 |
| CRS_DV | 27 |
| MDC | 23 |
| MDIO | 18 |
| GND | GND |

Power the module according to its board schematic and connect grounds. The PHY
reset is assumed to be handled by the module; optionally connect it to a free
GPIO and configure that pin. The PHY address defaults to auto-detection.
If the module's 50 MHz oscillator is gated by a GPIO, set
**50 MHz oscillator enable GPIO** in menuconfig; the demo drives it high
before Ethernet initialization.

On an integrated **WT32-ETH01** board no wiring is needed: set the oscillator
enable GPIO to 16 and the PHY address to 1 in menuconfig. The LED (GPIO2,
active high) and button (GPIO32, active low to GND) defaults match free header
pins.
GPIO0 is a boot strapping pin: an active external clock during reset can
prevent normal boot or flashing. Gate the clock off during reset/boot according
to the PHY module's schematic, then enable it before Ethernet initialization.
Some PHYs keep driving the clock while in reset; do not assume reset alone gates
it. GPIO2 is also a strapping pin; ensure the LED circuit does not interfere
with boot. GPIO16/17 may be unavailable on boards with PSRAM.

Connect an LED and appropriate series resistor to GPIO2 and ground (active
high), or configure active-low for a differently wired/onboard LED. Connect a
normally open button between GPIO32 and ground; the internal pull-up is enabled.
LED and button GPIOs, LED polarity, PHY address/reset, oscillator enable,
10 Mbit/s limiting, zone and subzone are configurable via `idf.py menuconfig`
under **VSCP raw Ethernet demo**. Avoid pin conflicts and input-only pins when
changing the wiring.

If a 100 Mbit/s link comes up but drops and renegotiates every few seconds —
common with jumper-wired modules or marginal 3.3 V supplies — enable
**Limit Ethernet link to 10 Mbit/s**. It restricts auto-negotiation to
10BASE-T, which tolerates marginal wiring far better.

## Verified hardware

The demo has been tested end to end on an ESP32-DevKitC (ESP32-D0WDQ6) with a
LAN8720 Ethernet daughter board whose 50 MHz oscillator has a GPIO-gated
enable pin:

| LAN8720 daughter board signal | ESP32 GPIO | Note |
| --- | --- | --- |
| Oscillator enable | 17 | 4k7 pulldown on the board |
| nINT/REFCLK, 50 MHz output | 0 | 4k7 pullup on the board |
| TX0 | 19 | |
| TX1 | 22 | |
| TX_EN | 21 | |
| RX0 | 25 | |
| RX1 | 26 | |
| CRS | 27 | |
| MDC | 23 | |
| MDIO | 18 | |
| GND, 3.3 V | GND, 3.3 V | |

menuconfig settings for this setup: oscillator enable GPIO 17, PHY address -1
(auto-detection) and **Limit Ethernet link to 10 Mbit/s** enabled. Without the
oscillator enable the EMAC fails with `emac_esp32_init: reset timeout`;
without the 10 Mbit/s limit the 100 Mbit/s link flapped every few seconds on
this jumper wiring. With both set the link is stable, received TurnOn/TurnOff
frames switch the LED, and button frames `20,1` with data
`01 zone subzone 00 00 00 00` arrive correctly on a Linux host. Note that the
DevKitC BOOT button is GPIO0 — the RMII clock input here — so it cannot be
used as the demo button; wire the button to GPIO32.

## Build and flash

With ESP-IDF 6.1 installed and its environment activated:

```sh
cd vscp-demo-esp32-raw-eth
idf.py -DIDF_TARGET=esp32 reconfigure
cmake --build build --parallel 4
idf.py -p /dev/ttyUSB0 flash monitor
```

Replace the serial port as appropriate. Building needs no connected hardware;
flashing and end-to-end testing need the board and wired PHY. Connect Ethernet
to the same Layer-2 network as the raw Ethernet driver. No IP address is used.
The MAC is derived from the ESP32 Ethernet MAC, and the driver derives the
event GUID from that MAC with subaddress 0.

## Events and testing

The LED starts off. It accepts `30,5` and `30,6` with at least three data
bytes: `[index, zone, subzone]`. Index is ignored. The configured zone and
subzone default to 0; event values 255 are wildcards. Invalid/truncated frames,
other classes/types, and the node's own frames are ignored.

Each stable button press sends `20,1` with seven data bytes
`[1, zone, subzone, 0, 0, 0, 0]`: pressed, configured zone/subzone, button
code 0 and code page 0. No release event is sent. A press while the link is down
is logged and dropped, not queued.

To check on a Linux host on the same Ethernet segment, run
`sudo tcpdump -i eth0 -e -xx 'ether proto 0x257e'` (replace `eth0`) and press
the button. Send TurnOn/TurnOff events through the driver or another sender
using this repository's compact frame layout and check the LED and serial log.
Raw frames are broadcast and unauthenticated: use a trusted network; any peer
on the segment can control the LED.
