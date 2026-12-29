# Changes in vscpl1drv-systeccan

## v26.12.10 - 2026-12-29

- CI: a release workflow (release.yml): pushing a version tag (v + the version in version.h) builds the Windows driver, checks the files, publishes the GitHub release with this file's section as its notes and the files and a checksum file attached, and starts the PDF manual. The Windows build builds branches only; tags are built by the release
- Docs: link to the documentation at the top of the README
- vscp library b77097bc: VSCP event dates read from JSON and XML were one month late, and the legacy JSON key `vscpObId` is read
- First version: a CANAL driver for SYS TEC USB-CANmodul interfaces
  (channels 0 and 1, both open at the same time, 10 kbit/s - 1 Mbit/s,
  listen only, own frames, bus state, restart after bus off), with the
  USB-CANmodul library loaded at run time. Windows. Made from
  vscpl1drv-template.
