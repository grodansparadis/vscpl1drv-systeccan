// systec-lib.cpp
//
// The USB-CANmodul API loaded at run time. See systec-lib.h.
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#include "systec-lib.h"

#include "dynlib.h"

#include <cstdio>
#include <map>
#include <mutex>
#include <vector>

namespace systec {

namespace {

struct Module {
  tUcanHandle handle;
  int users;
};

std::mutex g_mutex;
CDynLib g_lib;
Api g_api;
std::map<uint8_t, Module> g_modules; // By the device number asked for

std::vector<std::string>
defaultNames(void)
{
#if defined(_WIN32) && (defined(_WIN64) || defined(__x86_64__))
  return { "usbcan64.dll" };
#elif defined(_WIN32)
  return { "usbcan32.dll" };
#else
  return { "libusbcan.so" }; // No such library from SYS TEC; a path must be given
#endif
}

bool
resolveAll(std::string &err)
{
  bool ok = true;
#define UC_RESOLVE(f)                                                                                                  \
  if (!g_lib.resolve(#f, g_api.f)) {                                                                                   \
    err += std::string(#f) + " ";                                                                                      \
    ok = false;                                                                                                        \
  }
  UC_RESOLVE(UcanInitHardwareEx)
  UC_RESOLVE(UcanDeinitHardware)
  UC_RESOLVE(UcanInitCanEx2)
  UC_RESOLVE(UcanDeinitCanEx)
  UC_RESOLVE(UcanReadCanMsgEx)
  UC_RESOLVE(UcanWriteCanMsgEx)
  UC_RESOLVE(UcanGetStatus)
  UC_RESOLVE(UcanResetCan)
#undef UC_RESOLVE
  g_lib.resolve("UcanGetStatusEx", g_api.UcanGetStatusEx);
  g_lib.resolve("UcanResetCanEx", g_api.UcanResetCanEx);
  if (!ok) {
    err = "The USB-CANmodul library " + g_lib.name() + " does not have: " + err;
  }
  return ok;
}

} // namespace

const Api *
acquire(const std::string &path, uint8_t device, tUcanHandle &handle, std::string &err)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (g_modules.empty()) {
    std::vector<std::string> names = path.empty() ? defaultNames() : std::vector<std::string>{ path };
    if (!g_lib.load(names, err)) {
      err = "Unable to load the USB-CANmodul library: " + err;
      return nullptr;
    }
    if (!resolveAll(err)) {
      g_lib.unload();
      return nullptr;
    }
  }

  auto it = g_modules.find(device);
  if (it == g_modules.end()) {
    tUcanHandle h = 0;
    const UCANRET rv = g_api.UcanInitHardwareEx(&h, device, nullptr, nullptr);
    if (!ok(rv)) {
      err = "Unable to open the USB-CANmodul: " + errorText(rv);
      if (g_modules.empty()) {
        g_lib.unload();
      }
      return nullptr;
    }
    it = g_modules.emplace(device, Module{ h, 0 }).first;
  }
  it->second.users++;
  handle = it->second.handle;
  return &g_api;
}

void
release(uint8_t device)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  auto it = g_modules.find(device);
  if (it == g_modules.end()) {
    return;
  }
  if (0 == --it->second.users) {
    g_api.UcanDeinitHardware(it->second.handle);
    g_modules.erase(it);
    if (g_modules.empty()) {
      g_lib.unload();
    }
  }
}

std::string
errorText(UCANRET code)
{
  const char *text = nullptr;
  switch (code) {
    case 0x00: text = "No error"; break;
    case 0x01: text = "Could not create a resource"; break;
    case 0x02: text = "Too many open modules"; break;
    case 0x03: text = "The module is already in use"; break;
    case 0x04: text = "The module and the library have incompatible versions"; break;
    case 0x05: text = "No module with that device number is connected"; break;
    case 0x06: text = "Invalid handle"; break;
    case 0x07: text = "Invalid parameter"; break;
    case 0x08: text = "Busy"; break;
    case 0x09: text = "No answer from the module"; break;
    case 0x0a: text = "A request to the driver failed"; break;
    case 0x0b: text = "The transmit queue is full"; break;
    case 0x0c: text = "Too many applications"; break;
    case 0x0d: text = "The CAN interface is not initialized"; break;
    case 0x0e: text = "The module was disconnected"; break;
    case 0x0f: text = "The device class does not exist"; break;
    case 0x10: text = "Invalid CAN channel"; break;
    case 0x12: text = "Not possible with this module"; break;
    case 0x13: text = "No answer from the command server"; break;
    case 0x40: text = "The answer does not match the command"; break;
    case 0x41: text = "No access to the CAN controller"; break;
    case 0x42: text = "The module did not understand the command"; break;
    case 0x43: text = "Error reading the EEPROM"; break;
    case 0x47: text = "Invalid bit rate"; break;
    case 0x48: text = "The CAN channel is not initialized"; break;
    case 0x49: text = "The CAN channel is already initialized"; break;
    case 0x80: text = "No CAN message"; break;
    case 0x81: text = "Driver receive queue overrun"; break;
    case 0x82: text = "Library receive queue overrun"; break;
    case 0x85: text = "Firmware transmit queue overrun"; break;
    case 0x86: text = "Firmware receive queue overrun"; break;
    default: break;
  }
  char hex[8];
  std::snprintf(hex, sizeof(hex), "0x%02x", code);
  return (nullptr != text) ? std::string(text) + " (" + hex + ")" : std::string("Error ") + hex;
}

} // namespace systec
