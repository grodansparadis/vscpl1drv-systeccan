# Configuration and flags

A host opens a CANAL driver with two values: a **configuration string** and
**flags**. Both are passed to `CanalOpen(const char *pDevice, unsigned long
flags)`. In the VSCP daemon they are `config` and `flags` in the driver's
entry, in vscp-cli `--driver-config` and `--flags`.

## Configuration string

A semicolon separated list. All parts are optional; numbers are decimal or
hex with `0x`.

```
device.channel;bitrate;library;queue-size
```

| Part | Range | Default | Description |
| :--- | :---- | :------ | :---------- |
| `device.channel` | `canD.C`, `D.C`, `D`, `any` | any module, channel 0 | The device number of the module (0-254, set with the USB-CANmodul Control program) and its channel (0 or 1). `can0.1` is the name Qt's `systeccan` plugin uses. `any` (or empty) is the first module found. |
| `bitrate` | 10, 20, 50, 100, 125, 250, 500, 800, 1000 | 125 | Bit rate in kbit/s. Also accepted in bit/s (125000). |
| `library` | path | `usbcan64.dll` (64-bit), `usbcan32.dll` (32-bit) | The USB-CANmodul library. Without a folder it is searched for the way Windows does. |
| `queue-size` | 1-1000000 | 1000 | Frames the receive queue holds. Frames that arrive when it is full are counted as overruns. |

Examples:

| String | Means |
| :----- | :---- |
| *(empty)* | Channel 0 of the first module, 125 kbit/s |
| `0.1;500` | Channel 1 of module 0, 500 kbit/s |
| `can3.0;250` | Channel 0 of module 3, 250 kbit/s |
| `any;125;D:\drivers\usbcan64.dll` | The library from a folder that is not on the `PATH` |

An invalid string, a library that can not be loaded, or a module that is not
connected makes `CanalOpen` fail and return 0.

Both channels of a module can be open at the same time, also from different
hosts in the same process: the module is opened once and closed after its
last channel.

`CanalSetBaudrate` changes the bit rate of an open channel: the channel is
started again with the new bit rate. It takes kbit/s, bit/s or the
`CANAL_BAUD_...` codes of `canal.h`.

## Flags

| Bit | Value | Description |
| :-: | :---: | :---------- |
| 0 | 1 | Listen only: the channel never sends, not even acknowledges. `CanalSend` returns `CANAL_ERROR_NOT_SUPPORTED`. |
| 1 | 2 | Receive own frames: frames sent on this channel are also received on it. |
| 2 | 4 | Do not restart the CAN channel after bus off. Without it the driver restarts it. |

## Bus state

The driver asks the library for the bus state of the channel four times a
second. `CanalGetStatus` reports it in `channel_status`
(`CANAL_STATUS_ACTIVE`, `..._BUS_WARN`, `..._PASSIVE`, `..._BUS_OFF`).
`CanalGetStatistics` counts the times the bus reached the warning level
(`cntBusWarnings`), bus off (`cntBusOff`) and overruns.

## Filter and mask

`CanalSetFilter` and `CanalSetMask` select the received frames by id. A frame
is received when

```
((id XOR filter) AND mask) == 0
```

that is, the bits that are one in the mask must be equal in the id and the
filter. The default mask 0 receives everything. The filter is applied in the
driver, not in the module.

## Driver information

`CanalGetDriverInfo` returns an XML description of the configuration string
and the flags (`src/driverinfo.h`). VSCP Works uses it to show a dialog for
them.
