% VSCPL1DRV-SYSTECCAN(1) VSCP Level I driver
% Åke Hedman, Grodans Paradis AB
% December 2026

# NAME

vscpl1drv-systeccan - VSCP Level I (CANAL) driver for SYS TEC USB-CANmodul interfaces

# SYNOPSIS

**vscpl1drv-systeccan.dll** (Windows)

A CANAL driver. It is loaded by the VSCP daemon, VSCP Works, **vscp-cli**,
the VSCP simulator or any other program that uses the CANAL API. The host
passes a configuration string and flags to **CanalOpen**.

# DESCRIPTION

**vscpl1drv-systeccan** connects a CANAL host to a USB-CANmodul from SYS TEC electronic. It
uses the USB-CANmodul library (*usbcan64.dll* or *usbcan32.dll*), which is
loaded when an interface is opened and must be installed with the
USB-CANmodul Utility Disk.

Channels 0 and 1, 10 kbit/s to 1 Mbit/s, standard and extended ids and
remote frames are supported. Both channels of a module can be open at the
same time.

# CONFIGURATION STRING

    device.channel;bitrate;library;queue-size

*device.channel*
:   Device number (0-254) and channel (0 or 1) of the module, for example
    *0.1* or *can0.1*. *any* or empty: the first module, channel 0.

*bitrate*
:   Bit rate in kbit/s: 10, 20, 50, 100, 125 (default), 250, 500, 800 or
    1000. Also accepted in bit/s.

*library*
:   Path of the USB-CANmodul library. Default *usbcan64.dll* (64-bit) or
    *usbcan32.dll* (32-bit).

*queue-size*
:   Size of the receive queue in frames, 1 to 1000000, default 1000.

# FLAGS

Bit 0 (1)
:   Listen only. The channel never sends.

Bit 1 (2)
:   Receive own frames.

Bit 2 (4)
:   Do not restart the channel after bus off.

# SEE ALSO

The CANAL API: <https://grodansparadis.github.io/vscp-doc-canal>

SYS TEC electronic: <https://www.systec-electronic.com>

The source code and the documentation:
<https://github.com/grodansparadis/vscpl1drv-systeccan>

# COPYRIGHT

Copyright 2000-2026 Åke Hedman, Grodans Paradis AB. MIT license.
