// fake-usbcan.cpp
//
// A stand-in for the USB-CANmodul library (usbcan64.dll) for the tests.
// Modules 0 and 1 are connected, each with channels 0 and 1. The two
// channels of a module are wired together, so a frame sent on one is
// received on the other. Device number 255 (any) is module 0. Functions
// named Fake* let the test look at and change the state.
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#include "../src/systec-lib.h"

#include <cstring>
#include <deque>
#include <mutex>

#ifdef _WIN32
#define FAKE_EXPORT extern "C" // Exported by fake-usbcan.def
#else
#define FAKE_EXPORT extern "C" __attribute__((visibility("default")))
#endif

using namespace systec;

namespace {

struct Channel {
  bool init       = false;
  uint8_t mode    = 0;
  uint32_t baudex = 0;
  uint16_t btr    = 0;
  uint16_t status = 0;
  int resets      = 0;
  std::deque<tCanMsgStruct> rx;
};

struct Module {
  int opens = 0; // UcanInitHardwareEx - UcanDeinitHardware
  Channel ch[2];
};

std::mutex g_mutex;
Module g_mod[2];

Module *
module(tUcanHandle h)
{
  return ((h >= 1) && (h <= 2)) ? &g_mod[h - 1] : nullptr;
}

} // namespace

FAKE_EXPORT UCANRET UCAN_CALL
UcanInitHardwareEx(tUcanHandle *handle, uint8_t device, tCallbackFktEx, void *)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (USBCAN_ANY_MODULE == device) {
    device = 0;
  }
  if (device > 1) {
    return 0x05; // USBCAN_ERR_ILLHW
  }
  if (g_mod[device].opens) {
    return 0x03; // USBCAN_ERR_HWINUSE
  }
  g_mod[device].opens++;
  *handle = (tUcanHandle) (device + 1);
  return USBCAN_SUCCESSFUL;
}

FAKE_EXPORT UCANRET UCAN_CALL
UcanDeinitHardware(tUcanHandle handle)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Module *m = module(handle);
  if (!m || !m->opens) {
    return 0x06;
  }
  m->opens--;
  m->ch[0] = Channel();
  m->ch[1] = Channel();
  return USBCAN_SUCCESSFUL;
}

FAKE_EXPORT UCANRET UCAN_CALL
UcanInitCanEx2(tUcanHandle handle, uint8_t channel, tUcanInitCanParam *param)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Module *m = module(handle);
  if (!m || (channel > 1)) {
    return 0x10;
  }
  if (m->ch[channel].init) {
    return 0x49; // USBCAN_ERRCMD_ALREADYINIT
  }
  if (param->m_dwSize != sizeof(tUcanInitCanParam)) {
    return 0x07;
  }
  Channel &c = m->ch[channel];
  c.init     = true;
  c.mode     = param->m_bMode;
  c.baudex   = param->m_dwBaudrate;
  c.btr      = (uint16_t) ((param->m_bBTR0 << 8) | param->m_bBTR1);
  c.rx.clear();
  return USBCAN_SUCCESSFUL;
}

FAKE_EXPORT UCANRET UCAN_CALL
UcanDeinitCanEx(tUcanHandle handle, uint8_t channel)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Module *m = module(handle);
  if (!m || (channel > 1)) {
    return 0x10;
  }
  m->ch[channel].init = false;
  return USBCAN_SUCCESSFUL;
}

FAKE_EXPORT UCANRET UCAN_CALL
UcanWriteCanMsgEx(tUcanHandle handle, uint8_t channel, tCanMsgStruct *msg, uint32_t *count)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Module *m = module(handle);
  if (!m || (channel > 1)) {
    return 0x10;
  }
  Channel &c = m->ch[channel];
  if (!c.init) {
    return 0x0d;
  }
  if (c.mode & kUcanModeListenOnly) {
    return 0x12;
  }
  const uint32_t n = count ? *count : 1;
  Channel &other   = m->ch[channel ^ 1];
  for (uint32_t i = 0; i < n; i++) {
    if (other.init) {
      other.rx.push_back(msg[i]);
    }
    if (c.mode & kUcanModeTxEcho) {
      tCanMsgStruct e = msg[i];
      e.m_bFF |= USBCAN_MSG_FF_ECHO;
      c.rx.push_back(e);
    }
  }
  return USBCAN_SUCCESSFUL;
}

FAKE_EXPORT UCANRET UCAN_CALL
UcanReadCanMsgEx(tUcanHandle handle, uint8_t *channel, tCanMsgStruct *msg, uint32_t *count)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Module *m = module(handle);
  if (!m || (*channel > 1)) {
    return 0x10;
  }
  Channel &c = m->ch[*channel];
  if (!c.init) {
    return 0x0d;
  }
  if (c.rx.empty()) {
    if (count) {
      *count = 0;
    }
    return USBCAN_WARN_NODATA;
  }
  *msg = c.rx.front();
  c.rx.pop_front();
  if (count) {
    *count = 1;
  }
  return USBCAN_SUCCESSFUL;
}

FAKE_EXPORT UCANRET UCAN_CALL
UcanGetStatus(tUcanHandle handle, tStatusStruct *status)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Module *m = module(handle);
  if (!m) {
    return 0x06;
  }
  status->m_wCanStatus = m->ch[0].status;
  status->m_wUsbStatus = 0;
  return USBCAN_SUCCESSFUL;
}

FAKE_EXPORT UCANRET UCAN_CALL
UcanGetStatusEx(tUcanHandle handle, uint8_t channel, tStatusStruct *status)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Module *m = module(handle);
  if (!m || (channel > 1)) {
    return 0x10;
  }
  status->m_wCanStatus = m->ch[channel].status;
  status->m_wUsbStatus = 0;
  return USBCAN_SUCCESSFUL;
}

FAKE_EXPORT UCANRET UCAN_CALL
UcanResetCan(tUcanHandle handle)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Module *m = module(handle);
  if (!m) {
    return 0x06;
  }
  m->ch[0].resets++;
  m->ch[0].status = 0;
  return USBCAN_SUCCESSFUL;
}

FAKE_EXPORT UCANRET UCAN_CALL
UcanResetCanEx(tUcanHandle handle, uint8_t channel, uint32_t)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Module *m = module(handle);
  if (!m || (channel > 1)) {
    return 0x10;
  }
  m->ch[channel].resets++;
  m->ch[channel].status = 0;
  return USBCAN_SUCCESSFUL;
}

// --- For the test ---------------------------------------------------------

/// what: 0 opens of the module, 1 channel started, 2 mode, 3 baudex, 4 BTR0/1, 5 resets
FAKE_EXPORT long
FakeGet(int device, int channel, int what)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  const Module &m  = g_mod[device & 1];
  const Channel &c = m.ch[channel & 1];
  switch (what) {
    case 0:
      return m.opens;
    case 1:
      return c.init;
    case 2:
      return c.mode;
    case 3:
      return (long) c.baudex;
    case 4:
      return c.btr;
    case 5:
      return c.resets;
    default:
      return -1;
  }
}

FAKE_EXPORT void
FakeSetStatus(int device, int channel, int status)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  g_mod[device & 1].ch[channel & 1].status = (uint16_t) status;
}
