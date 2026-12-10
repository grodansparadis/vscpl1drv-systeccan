# Test and use

## The tests

```bat
ctest --test-dir build -C Release --output-on-failure
```

| Test | What it checks |
| :--- | :------------- |
| `driver` | `tests/test-driver.cpp` loads the built library, finds every CANAL function by name and checks them against `fake-usbcan`, a stand-in for the USB-CANmodul library with two modules whose channels 0 and 1 are wired together: invalid configurations, a library that can not be loaded, a missing module, both channels of one module open at the same time, frames both ways, standard, extended and remote frames, no CAN FD, 300 frames in order, filter/mask, bit rates (also while open), bus state per channel and the restart after bus off, separate modules, any module, the flags, closing while another thread waits, and that a module is closed after its last channel. |
| `update_version` | The version updater used by the *Update version* workflow. |

## Use it in VSCP Works

* As a VSCP connection: add a *CANAL* connection with this driver.
* As a raw CAN bus: add a *Raw CAN* connection with this driver as a CANAL
  driver, or with the Qt CAN bus plugin `systeccan`.

## Use it in the VSCP daemon (Windows)

```json
"drivers": {
  "level1": [
    {
      "enable": true,
      "name": "systec",
      "config": "0.0;125",
      "flags": 0,
      "translation": 0,
      "path": "C:/vscp/drivers/level1/vscpl1drv-systeccan.dll",
      "guid": "FF:FF:FF:FF:FF:FF:FF:F5:00:00:00:00:00:00:00:00"
    }
  ]
}
```
