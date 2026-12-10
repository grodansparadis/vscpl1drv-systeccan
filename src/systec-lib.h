// systec-lib.h
//
// The USB-CANmodul API of SYS TEC electronic (usbcan64.dll / usbcan32.dll),
// loaded at run time. Only the parts this driver uses. The types and values
// are those of the USB-CANmodul API (usbcan32.h of the SYS TEC software).
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#ifndef SYSTEC_LIB_H
#define SYSTEC_LIB_H

#include <cstdint>
#include <string>

#ifdef _WIN32
#define UCAN_CALL __stdcall
#else
#define UCAN_CALL
#endif

namespace systec {

typedef uint8_t UCANRET;
typedef uint8_t tUcanHandle;

const uint8_t USBCAN_ANY_MODULE = 255; // Device number: the first one found

#pragma pack(push, 1)

/// tUcanInitCanParam
struct tUcanInitCanParam {
  uint32_t m_dwSize;
  uint8_t m_bMode; // kUcanMode*
  uint8_t m_bBTR0; // SJA1000 bus timing (USB-CANmodul G1/G2)
  uint8_t m_bBTR1;
  uint8_t m_bOCR;
  uint32_t m_dwAMR;
  uint32_t m_dwACR;
  uint32_t m_dwBaudrate; // USBCAN_BAUDEX_* (G3 and later)
  uint16_t m_wNrOfRxBufferEntries;
  uint16_t m_wNrOfTxBufferEntries;
};

/// tCanMsgStruct
struct tCanMsgStruct {
  uint32_t m_dwID;
  uint8_t m_bFF; // USBCAN_MSG_FF_*
  uint8_t m_bDLC;
  uint8_t m_bData[8];
  uint32_t m_dwTime; // ms
};

/// tStatusStruct
struct tStatusStruct {
  uint16_t m_wCanStatus; // USBCAN_CANERR_*
  uint16_t m_wUsbStatus;
};

#pragma pack(pop)

// tUcanInitCanParam.m_bMode
const uint8_t kUcanModeNormal     = 0x00;
const uint8_t kUcanModeListenOnly = 0x01;
const uint8_t kUcanModeTxEcho     = 0x02; // Sent frames are also received

const uint8_t USBCAN_OCR_DEFAULT          = 0x1a;
const uint32_t USBCAN_AMR_ALL             = 0xffffffff;
const uint32_t USBCAN_ACR_ALL             = 0x00000000;
const uint16_t USBCAN_DEFAULT_BUFFER_ENTRIES = 4096;

// tCanMsgStruct.m_bFF
const uint8_t USBCAN_MSG_FF_STD  = 0x00;
const uint8_t USBCAN_MSG_FF_ECHO = 0x20; // A frame this channel sent (kUcanModeTxEcho)
const uint8_t USBCAN_MSG_FF_RTR  = 0x40;
const uint8_t USBCAN_MSG_FF_EXT  = 0x80;

// tStatusStruct.m_wCanStatus
const uint16_t USBCAN_CANERR_OVERRUN  = 0x0002;
const uint16_t USBCAN_CANERR_BUSLIGHT = 0x0004; // Error warning limit
const uint16_t USBCAN_CANERR_BUSHEAVY = 0x0008; // Error passive
const uint16_t USBCAN_CANERR_BUSOFF   = 0x0010;
const uint16_t USBCAN_CANERR_QOVERRUN = 0x0040;

// Return values
const UCANRET USBCAN_SUCCESSFUL       = 0x00;
const UCANRET USBCAN_ERR_DLL_TXFULL   = 0x0b;
const UCANRET USBCAN_WARNING          = 0x80; // And above: done, with a warning
const UCANRET USBCAN_WARN_NODATA      = 0x80;
const UCANRET USBCAN_WARN_SYS_RXOVERRUN = 0x81;
const UCANRET USBCAN_WARN_DLL_RXOVERRUN = 0x82;
const UCANRET USBCAN_WARN_FW_RXOVERRUN  = 0x86;

/// Is a return value a success (possibly with a warning)?
inline bool
ok(UCANRET rv)
{
  return (USBCAN_SUCCESSFUL == rv) || (rv >= USBCAN_WARNING);
}

typedef void(UCAN_CALL *tCallbackFktEx)(tUcanHandle handle, uint32_t event, uint8_t channel, void *arg);

typedef UCANRET(UCAN_CALL *fnUcanInitHardwareEx)(tUcanHandle *handle, uint8_t device, tCallbackFktEx callback,
                                                 void *arg);
typedef UCANRET(UCAN_CALL *fnUcanDeinitHardware)(tUcanHandle handle);
typedef UCANRET(UCAN_CALL *fnUcanInitCanEx2)(tUcanHandle handle, uint8_t channel, tUcanInitCanParam *param);
typedef UCANRET(UCAN_CALL *fnUcanDeinitCanEx)(tUcanHandle handle, uint8_t channel);
typedef UCANRET(UCAN_CALL *fnUcanReadCanMsgEx)(tUcanHandle handle, uint8_t *channel, tCanMsgStruct *msg,
                                               uint32_t *count);
typedef UCANRET(UCAN_CALL *fnUcanWriteCanMsgEx)(tUcanHandle handle, uint8_t channel, tCanMsgStruct *msg,
                                                uint32_t *count);
typedef UCANRET(UCAN_CALL *fnUcanGetStatus)(tUcanHandle handle, tStatusStruct *status);
typedef UCANRET(UCAN_CALL *fnUcanGetStatusEx)(tUcanHandle handle, uint8_t channel, tStatusStruct *status);
typedef UCANRET(UCAN_CALL *fnUcanResetCan)(tUcanHandle handle);
typedef UCANRET(UCAN_CALL *fnUcanResetCanEx)(tUcanHandle handle, uint8_t channel, uint32_t flags);

/// The functions of the loaded library. The *Ex functions for channel 1
/// may be missing in old libraries (nullptr).
struct Api {
  fnUcanInitHardwareEx UcanInitHardwareEx;
  fnUcanDeinitHardware UcanDeinitHardware;
  fnUcanInitCanEx2 UcanInitCanEx2;
  fnUcanDeinitCanEx UcanDeinitCanEx;
  fnUcanReadCanMsgEx UcanReadCanMsgEx;
  fnUcanWriteCanMsgEx UcanWriteCanMsgEx;
  fnUcanGetStatus UcanGetStatus;
  fnUcanResetCan UcanResetCan;
  fnUcanGetStatusEx UcanGetStatusEx; // Optional
  fnUcanResetCanEx UcanResetCanEx;   // Optional
};

/*!
  Load the library (once for the process) and open a USB-CANmodul (once for
  all its channels). Every successful call needs a release().
  @param path The library to load, empty for the default name
  @param device Device number of the module, USBCAN_ANY_MODULE for any
  @param handle Receives the module's handle
  @param err Why it failed
  @return The functions, or nullptr
*/
const Api *
acquire(const std::string &path, uint8_t device, tUcanHandle &handle, std::string &err);

/// Close the module after its last channel, and unload the library after the last module
void
release(uint8_t device);

/// Text for a return value
std::string
errorText(UCANRET code);

} // namespace systec

#endif
