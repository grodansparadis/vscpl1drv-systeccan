# vscpl1drv-systeccan

A VSCP Level I driver, a *CANAL driver*, for the **USB-CANmodul** CAN
interfaces from [SYS TEC electronic](https://www.systec-electronic.com). A
CANAL driver is a shared library with a small, fixed set of C functions —
the [CANAL API](https://grodansparadis.github.io/vscp-doc-canal) — that
hosts such as the VSCP daemon, VSCP Works, vscp-cli and the VSCP simulator
load at run time to talk to a CAN bus.

* Windows (x64 and x86), where SYS TEC supplies the USB-CANmodul library.
  On Linux, SYS TEC has a SocketCAN driver: use the VSCP SocketCAN support
  instead of this driver.
* Channels 0 and 1, any module or one by device number, 10 kbit/s to
  1 Mbit/s, standard and extended ids and remote frames.
* Listen only, own frames, the bus state in the CANAL status and a restart
  after bus off.
* The USB-CANmodul library is loaded at run time: no SYS TEC SDK is needed
  to build the driver.
* All CANAL 1.0.6 functions plus the CAN FD functions of CANAL 1.1 (classic
  frames only).
* Tested against a stand-in for the USB-CANmodul library, so the tests need
  no interface.

The driver was made from
[vscpl1drv-template](https://github.com/grodansparadis/vscpl1drv-template).

## Files

| File | What it is |
| :--- | :--------- |
| `src/canal-api.cpp` | The exported CANAL functions. They look up the driver object for a handle and call it. |
| `src/systeccan-driver.h/.cpp` | The driver object. The `HARDWARE` section at the end uses the USB-CANmodul library. |
| `src/systec-lib.h/.cpp` | The parts of the USB-CANmodul API the driver uses, loaded at run time; one open per module. |
| `src/dynlib.h/.cpp` | Loads a shared library at run time. |
| `src/driverinfo.h` | The XML returned by `CanalGetDriverInfo`. |
| `src/version.h` | The driver version, also returned by `CanalGetDllVersion`. |
| `src/vscpl1drv-systeccan.def` | The export list of the DLL. |
| `tests/test-driver.cpp` | Loads the built driver and tests the CANAL API. |
| `tests/fake-usbcan.cpp` | A stand-in for the USB-CANmodul library. |
| `cmake/dependencies.cmake` | Fetches the VSCP sources (for `canal.h`). |

## License

MIT. USB-CANmodul is a trademark of SYS TEC electronic; this driver is not
made by SYS TEC electronic.
