# VSCP Level II Raw Ethernet Driver

[![License](https://img.shields.io/github/license/grodansparadis/vscpl2drv-raweth)](./LICENSE)
[![GitHub stars](https://img.shields.io/github/stars/grodansparadis/vscpl2drv-raweth)](https://github.com/grodansparadis/vscpl2drv-raweth/stargazers)
[![Last commit](https://img.shields.io/github/last-commit/grodansparadis/vscpl2drv-raweth)](https://github.com/grodansparadis/vscpl2drv-raweth/commits/master)
[![Documentation](https://img.shields.io/badge/docs-Docsify-blue)](./docs/)

This is a VSCP Level II driver for sending and receiving VSCP events over raw
Ethernet.

## Requirements

On Linux, install the libpcap development package:

```bash
sudo apt install libpcap-dev
```

See the [Docsify documentation](./docs/README.md) for driver configuration and
source layout. The platform-specific source and project files are in
[`linux/`](./linux/) and [`win32/`](./win32/).

For additional background, see the
[legacy driver documentation](http://www.vscp.org/docs/vscpd/doku.php?id=level2_driver_raw_ethernet).

## License

This project is released under the [MIT license](./LICENSE).

Copyright (C) 2000-2020 Ake Hedman, Grodans Paradis AB.
