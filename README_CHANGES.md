# Changes in vscpl1drv-systeccan

## Unreleased

- Docs: link to the documentation at the top of the README
- vscp library b77097bc: VSCP event dates read from JSON and XML were one month late, and the legacy JSON key `vscpObId` is read
- First version: a CANAL driver for SYS TEC USB-CANmodul interfaces
  (channels 0 and 1, both open at the same time, 10 kbit/s - 1 Mbit/s,
  listen only, own frames, bus state, restart after bus off), with the
  USB-CANmodul library loaded at run time. Windows. Made from
  vscpl1drv-template.
