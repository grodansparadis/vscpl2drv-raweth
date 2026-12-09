# VSCP Level II Raw Ethernet Driver

This driver carries VSCP events over raw Ethernet using libpcap. The current
Level II implementation is in the repository's `src/` directory. The `linux/`
and `win32/` directories contain legacy implementations.

* [Configure the driver](configuration.md)
* [Build files and requirements](build.md)
* [ESP32 demo node](demo.md)
* [VSCP Level II driver interface](https://grodansparadis.github.io/vscp-doc-spec/#/./vscp_driver_interfaces)
* [Legacy driver documentation](http://www.vscp.org/docs/vscpd/doku.php?id=level2_driver_raw_ethernet)

The source code is available in the
[GitHub repository](https://github.com/grodansparadis/vscpl2drv-raweth).
