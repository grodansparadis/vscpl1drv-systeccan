# vscpl1drv-systeccan

![License](https://img.shields.io/badge/license-MIT-blue.svg)
[![Windows](https://github.com/grodansparadis/vscpl1drv-systeccan/actions/workflows/build-windows.yml/badge.svg?branch=master)](https://github.com/grodansparadis/vscpl1drv-systeccan/actions/workflows/build-windows.yml?query=branch%3Amaster+is%3Asuccess)
[![Project Status: Active](https://www.repostatus.org/badges/latest/active.svg)](https://www.repostatus.org/#active)

**Documentation:** <https://grodansparadis.github.io/vscpl1drv-systeccan/>

A VSCP Level I ([CANAL](https://grodansparadis.github.io/vscp-doc-canal))
driver for the **USB-CANmodul** interfaces from
[SYS TEC electronic](https://www.systec-electronic.com) (USB-CANmodul1,
USB-CANmodul2, USB-CANmodul8/16, Multiport CAN-to-USB). The VSCP daemon,
VSCP Works, vscp-cli, the VSCP simulator and any other CANAL host can use a
USB-CANmodul with it.

* Windows (x64 and x86), where SYS TEC supplies the USB-CANmodul library.
  On Linux, use the SYS TEC SocketCAN driver and the VSCP SocketCAN support
  instead.
* Channels 0 and 1 of a module, any module or one by device number,
  10 kbit/s to 1 Mbit/s, standard and extended ids and remote frames. Both
  channels of a module can be open at the same time.
* Listen only, receiving own frames, the bus state (warning, passive, bus
  off) in the CANAL status and a restart after bus off.
* The USB-CANmodul library (`usbcan64.dll` / `usbcan32.dll`) is loaded when
  the driver opens an interface: the driver builds without the SYS TEC SDK.
* The whole CANAL API (1.0.6) plus the CAN FD functions (1.1, classic
  frames only), with blocking calls, filter/mask, statistics and status.
  Made from [vscpl1drv-template](https://github.com/grodansparadis/vscpl1drv-template).

## Install the USB-CANmodul software

Install the *USB-CANmodul Utility Disk* from
[SYS TEC electronic](https://www.systec-electronic.com). It installs the
device driver and `usbcan64.dll` / `usbcan32.dll`. If the DLL is not on the
`PATH`, give its path in the configuration.

## Build

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

`-A Win32` builds the 32-bit driver for 32-bit hosts. See
[Build](docs/build.md). The tests use a stand-in for the USB-CANmodul
library; no interface is needed. (The driver and its tests also build on
Linux, for development.)

## Configuration

```
device.channel;bitrate;library;queue-size
```

All parts are optional: the module and channel (`can0.0` as in Qt, `0.1`,
`any`; default any module, channel 0), the bit rate in kbit/s (10, 20, 50,
100, 125, 250, 500, 800 or 1000, default 125), the path of the USB-CANmodul
library and the size of the receive queue (default 1000). Flags: bit 0 listen
only, bit 1 receive own frames, bit 2 no restart after bus off. See
[Configuration and flags](docs/configure.md).

```bat
vscp-dump -i canal --driver vscpl1drv-systeccan.dll --driver-config "0.0;125"
```

## Download

Click the Windows badge above to see the successful runs and download a
build from a run page: `vscpl1drv-systeccan-windows-x64` and `-windows-x86`. Each has a
`SHA256SUMS-<artifact>` file.

## Documentation

Read it at <https://grodansparadis.github.io/vscpl1drv-systeccan/>. The [docs](docs/README.md) folder (a docsify site): overview, configuration,
how the driver works, the CANAL API, building and testing.

## License

MIT, see [LICENSE](LICENSE). Changes are listed in
[README_CHANGES.md](README_CHANGES.md). USB-CANmodul is a trademark of SYS
TEC electronic; this driver is not made by SYS TEC electronic.

Copyright (C) 2000-2027 Ake Hedman, Grodans Paradis AB.

## Manual as PDF

The whole manual is available as a PDF:
[vscpl1drv-systeccan.pdf](https://github.com/grodansparadis/vscpl1drv-systeccan/releases/download/docs-latest/vscpl1drv-systeccan.pdf) (latest, made from the docs on master).
Every release includes the PDF manual of its own version, made by the
**PDF manual** workflow; see [docs/tools/README.md](docs/tools/README.md).
