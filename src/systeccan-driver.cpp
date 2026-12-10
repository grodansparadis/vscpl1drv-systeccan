// systeccan-driver.cpp
//
// The driver object of the VSCP Level I (CANAL) driver for the
// USB-CANmodul interfaces from SYS TEC electronic.
// See systeccan-driver.h.
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//

#include "systeccan-driver.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <vector>

///////////////////////////////////////////////////////////////////////////////
// Helpers
//

// Split "a;b;c" into its parts (empty parts kept)
static std::vector<std::string>
splitConfig(const std::string &str)
{
  std::vector<std::string> parts;
  std::string part;
  std::istringstream in(str);
  while (std::getline(in, part, ';')) {
    // Trim white space
    size_t b = part.find_first_not_of(" \t\r\n");
    size_t e = part.find_last_not_of(" \t\r\n");
    parts.push_back((std::string::npos == b) ? std::string() : part.substr(b, e - b + 1));
  }
  return parts;
}

// Parse a decimal or 0x hex number. Empty gives the default.
static bool
parseNumber(const std::string &str, uint32_t def, uint32_t max, uint32_t &value)
{
  if (str.empty()) {
    value = def;
    return true;
  }
  char *end              = nullptr;
  unsigned long long val = std::strtoull(str.c_str(), &end, 0); // 0x.. = hex
  if ((nullptr == end) || ('\0' != *end) || (val > max)) {
    return false;
  }
  value = (uint32_t) val;
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// CSysteccanDriver
//

CSysteccanDriver::CSysteccanDriver()
  : m_flags(0)
  , m_device(systec::USBCAN_ANY_MODULE)
  , m_channel(0)
  , m_bitrate(SYSTECCAN_DEFAULT_BITRATE)
  , m_maxQueue(SYSTECCAN_DEFAULT_QUEUE_SIZE)
  , m_bOpen(false)
  , m_bRun(false)
  , m_filter(0)
  , m_mask(0)
  , m_api(nullptr)
  , m_handle(0)
  , m_canStatus(0)
{
  std::memset(&m_stat, 0, sizeof(m_stat));
  std::memset(&m_status, 0, sizeof(m_status));
}

CSysteccanDriver::~CSysteccanDriver()
{
  close();
}

/*!
  A bit rate as kbit/s, 0 if the USB-CANmodul driver does not have it here.
  The bit rate is a CANAL_BAUD_* code (1-9), kbit/s (10-1000) or bit/s.
*/
static uint32_t
systecSpeed(uint32_t bitrate)
{
  static const uint32_t canalCodes[] = { 0, 1000, 800, 500, 250, 125, 100, 50, 20, 10 };
  if ((bitrate >= CANAL_BAUD_1000) && (bitrate <= CANAL_BAUD_10)) {
    return canalCodes[bitrate];
  }
  if (bitrate >= 10000) {
    if (bitrate % 1000) {
      return 0;
    }
    bitrate /= 1000;
  }
  static const uint32_t speeds[] = { 10, 20, 50, 100, 125, 250, 500, 800, 1000 };
  for (uint32_t speed : speeds) {
    if (speed == bitrate) {
      return speed;
    }
  }
  return 0;
}

/// The bus timing of a speed: SJA1000 BTR0/BTR1 (G1/G2) and USBCAN_BAUDEX (G3 and later)
static void
systecTiming(uint32_t kbit, systec::tUcanInitCanParam &param)
{
  struct Timing {
    uint32_t kbit;
    uint16_t btr;
    uint32_t baudex;
  };
  static const Timing timings[] = {
    { 10, 0x311c, 0x80771466 },  { 20, 0x181c, 0x00771466 },  { 50, 0x091c, 0x002f1466 },
    { 100, 0x041c, 0x00171466 }, { 125, 0x031c, 0x00170354 }, { 250, 0x011c, 0x000b0354 },
    { 500, 0x001c, 0x00050354 }, { 800, 0x0016, 0x00030254 }, { 1000, 0x0014, 0x00020354 },
  };
  for (const Timing &t : timings) {
    if (t.kbit == kbit) {
      param.m_bBTR0      = (uint8_t) (t.btr >> 8);
      param.m_bBTR1      = (uint8_t) (t.btr & 0xff);
      param.m_dwBaudrate = t.baudex;
      return;
    }
  }
}

bool
CSysteccanDriver::parseConfig(const char *config)
{
  std::vector<std::string> parts = splitConfig((nullptr == config) ? "" : config);
  parts.resize(4); // Missing parts are empty, i.e. defaults

  // Interface: "canD.C" as in Qt, "D.C", "D" (channel 0) or "any"
  std::string dev = parts[0];
  for (char &c : dev) {
    c = (char) std::tolower((unsigned char) c);
  }
  if ((dev.size() > 3) && (0 == dev.compare(0, 3, "can"))) {
    dev = dev.substr(3);
  }
  std::string chan;
  const size_t dot = dev.find('.');
  if (std::string::npos != dot) {
    chan = dev.substr(dot + 1);
    dev  = dev.substr(0, dot);
  }
  uint32_t device  = systec::USBCAN_ANY_MODULE;
  uint32_t channel = 0;
  if (!(dev.empty() || ("any" == dev)) && !parseNumber(dev, 0, 254, device)) {
    setError(CANAL_ERROR_PARAMETER, "Invalid device number, 0 - 254 or any (part 1 of the configuration)");
    return false;
  }
  if (!parseNumber(chan, 0, 1, channel)) {
    setError(CANAL_ERROR_PARAMETER, "Invalid channel, 0 or 1 (part 1 of the configuration)");
    return false;
  }
  m_device  = (uint8_t) device;
  m_channel = (uint8_t) channel;

  uint32_t bitrate;
  if (!parseNumber(parts[1], SYSTECCAN_DEFAULT_BITRATE, 0xffffffff, bitrate) || (0 == systecSpeed(bitrate))) {
    setError(CANAL_ERROR_PARAMETER,
             "Invalid bit rate, 10, 20, 50, 100, 125, 250, 500, 800 or 1000 kbit/s (part 2 of the configuration)");
    return false;
  }
  m_bitrate = systecSpeed(bitrate);

  m_library = parts[2];

  uint32_t queue;
  if (!parseNumber(parts[3], SYSTECCAN_DEFAULT_QUEUE_SIZE, 1000000, queue) || (0 == queue)) {
    setError(CANAL_ERROR_PARAMETER, "Invalid receive queue size (part 4 of the configuration)");
    return false;
  }
  m_maxQueue = queue;
  return true;
}

int
CSysteccanDriver::open(const char *config, unsigned long flags)
{
  if (m_bOpen) {
    return CANAL_ERROR_INIT_READY;
  }

  m_flags = flags;
  if (!parseConfig(config)) {
    return CANAL_ERROR_PARAMETER;
  }

  m_start = std::chrono::steady_clock::now();
  if (!hwOpen()) {
    return CANAL_ERROR_HARDWARE; // hwOpen() set the error
  }

  m_bRun   = true;
  m_worker = std::thread(&CSysteccanDriver::workerThread, this);
  m_bOpen  = true;

  std::lock_guard<std::mutex> lock(m_mutex);
  m_status.channel_status = CANAL_STATUS_ACTIVE;
  return CANAL_ERROR_SUCCESS;
}

void
CSysteccanDriver::close(void)
{
  if (!m_bRun && !m_worker.joinable()) {
    return;
  }

  m_bRun = false;
  m_hwCv.notify_all();
  if (m_worker.joinable()) {
    m_worker.join();
  }
  hwClose();
  m_bOpen = false;

  // Wake blocking receivers so they can return
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_status.channel_status = CANAL_STATUS_STOPPED;
  }
  m_cv.notify_all();
}

int
CSysteccanDriver::send(const canalMsgFD &msg, uint32_t /*timeout*/)
{
  if (!m_bOpen) {
    return CANAL_ERROR_NOT_OPEN;
  }

  const bool fdFrame = (msg.flags & CANAL_IDFLAG_FD);
  if (fdFrame && !isFd()) {
    return CANAL_ERROR_FD_SUPPORT;
  }
  if (fdFrame) {
    // CAN FD has these lengths only
    static const uint8_t fdSizes[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64 };
    bool ok = false;
    for (uint8_t n : fdSizes) {
      ok = ok || (n == msg.sizeData);
    }
    if (!ok) {
      return CANAL_ERROR_MTU;
    }
  }
  else if (msg.sizeData > 8) {
    return CANAL_ERROR_MTU;
  }
  const uint32_t maxId = (msg.flags & CANAL_IDFLAG_EXTENDED) ? CAN_MAX_EXTENDED_ID : CAN_MAX_STANDARD_ID;
  if (msg.id > maxId) {
    return CANAL_ERROR_CAN_ID;
  }

  int rv = hwWrite(msg);
  if (CANAL_ERROR_SUCCESS == rv) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_stat.cntTransmitFrames++;
    m_stat.cntTransmitData += msg.sizeData;
  }
  return rv;
}

void
CSysteccanDriver::addReceived(const canalMsgFD &msgIn)
{
  canalMsgFD msg = msgIn;

  // The filter is applied to the id. A mask bit set to one means that
  // bit must be equal to the filter bit. Mask 0 lets everything through.
  if ((msg.id ^ m_filter) & m_mask) {
    return;
  }

  // Time stamp in microseconds (wraps after ~71 minutes, as in CANAL)
  msg.timestamp = (uint32_t) std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - m_start)
                    .count();

  {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_queue.size() >= m_maxQueue) {
      m_stat.cntOverruns++;
      m_status.channel_status |= CANAL_STATUS_RECIVE_BUFFER_FULL;
      return;
    }
    m_status.channel_status &= ~CANAL_STATUS_RECIVE_BUFFER_FULL;
    m_queue.push_back(msg);
    m_stat.cntReceiveFrames++;
    m_stat.cntReceiveData += msg.sizeData;
  }
  m_cv.notify_one();
}

int
CSysteccanDriver::receive(canalMsgFD &msg, bool fd, bool block, uint32_t timeout)
{
  std::unique_lock<std::mutex> lock(m_mutex);

  // Classic callers do not get FD frames: drop them from the head
  auto dropFd = [&]() {
    if (!fd) {
      while (!m_queue.empty() && (m_queue.front().flags & CANAL_IDFLAG_FD)) {
        m_queue.pop_front();
      }
    }
  };

  dropFd();
  if (m_queue.empty()) {
    if (!block) {
      return m_bOpen ? CANAL_ERROR_FIFO_EMPTY : CANAL_ERROR_NOT_OPEN;
    }
    auto ready = [&]() {
      dropFd();
      return !m_queue.empty() || !m_bOpen;
    };
    if (CANAL_BLOCK_FOREVER == timeout) {
      m_cv.wait(lock, ready);
    }
    else if (!m_cv.wait_for(lock, std::chrono::milliseconds(timeout), ready)) {
      return CANAL_ERROR_TIMEOUT;
    }
    if (m_queue.empty()) {
      return CANAL_ERROR_NOT_OPEN; // Closed while waiting
    }
  }

  msg = m_queue.front();
  m_queue.pop_front();
  return CANAL_ERROR_SUCCESS;
}

int
CSysteccanDriver::dataAvailable(bool fd)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  if (fd) {
    return (int) m_queue.size();
  }
  int count = 0;
  for (const auto &m : m_queue) {
    if (!(m.flags & CANAL_IDFLAG_FD)) {
      count++;
    }
  }
  return count;
}

void
CSysteccanDriver::setFilter(uint32_t filter)
{
  m_filter = filter;
}

void
CSysteccanDriver::setMask(uint32_t mask)
{
  m_mask = mask;
}

int
CSysteccanDriver::setBaudrate(uint32_t baudrate)
{
  if (!m_bOpen) {
    return CANAL_ERROR_NOT_OPEN;
  }
  return hwSetBaudrate(baudrate);
}

void
CSysteccanDriver::getStatus(canalStatus &status)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  status = m_status;
}

void
CSysteccanDriver::getStatistics(canalStatistics &statistics)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  statistics = m_stat;
}

void
CSysteccanDriver::setError(unsigned long code, const std::string &text)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  m_status.lasterrorcode    = code;
  m_status.lasterrorsubcode = 0;
  std::strncpy(m_status.lasterrorstr, text.c_str(), sizeof(m_status.lasterrorstr) - 1);
  m_status.lasterrorstr[sizeof(m_status.lasterrorstr) - 1] = '\0';
}

void
CSysteccanDriver::workerThread(void)
{
  canalMsgFD msg;
  while (m_bRun) {
    std::memset(&msg, 0, sizeof(msg));
    if (hwRead(msg, 100)) {
      addReceived(msg);
    }
  }
}

///////////////////////////////////////////////////////////////////////////////
//                                HARDWARE
//
// A channel of a USB-CANmodul through the USB-CANmodul library, which is
// loaded at run time (systec-lib.cpp). The module is opened once for all
// its channels. hwRead() polls the library's receive queue.
///////////////////////////////////////////////////////////////////////////////

void
CSysteccanDriver::hwInitParam(uint32_t kbit, systec::tUcanInitCanParam &param)
{
  std::memset(&param, 0, sizeof(param));
  param.m_dwSize = sizeof(param);
  param.m_bMode  = systec::kUcanModeNormal;
  if (m_flags & SYSTECCAN_FLAG_LISTEN_ONLY) {
    param.m_bMode |= systec::kUcanModeListenOnly;
  }
  if (m_flags & SYSTECCAN_FLAG_RECEIVE_OWN) {
    param.m_bMode |= systec::kUcanModeTxEcho;
  }
  param.m_bOCR  = systec::USBCAN_OCR_DEFAULT;
  param.m_dwAMR = systec::USBCAN_AMR_ALL; // Everything; the CANAL filter is applied in the driver
  param.m_dwACR = systec::USBCAN_ACR_ALL;
  systecTiming(kbit, param);
  param.m_wNrOfRxBufferEntries = systec::USBCAN_DEFAULT_BUFFER_ENTRIES;
  param.m_wNrOfTxBufferEntries = systec::USBCAN_DEFAULT_BUFFER_ENTRIES;
}

bool
CSysteccanDriver::hwOpen(void)
{
  std::string err;
  systec::tUcanHandle handle = 0;
  const systec::Api *api     = systec::acquire(m_library, m_device, handle, err);
  if (nullptr == api) {
    setError(CANAL_ERROR_HARDWARE, err);
    return false;
  }

  systec::tUcanInitCanParam param;
  hwInitParam(m_bitrate, param);

  const systec::UCANRET rv = api->UcanInitCanEx2(handle, m_channel, &param);
  if (!systec::ok(rv)) {
    setError(CANAL_ERROR_HARDWARE, "Unable to start CAN channel " + std::to_string(m_channel) + ": " +
                                     systec::errorText(rv));
    systec::release(m_device);
    return false;
  }

  std::lock_guard<std::mutex> lock(m_hwMutex);
  m_api        = api;
  m_handle     = handle;
  m_canStatus  = 0;
  m_nextStatus = std::chrono::steady_clock::now();
  return true;
}

void
CSysteccanDriver::hwClose(void)
{
  const systec::Api *api;
  {
    std::lock_guard<std::mutex> lock(m_hwMutex);
    api   = m_api;
    m_api = nullptr;
  }
  if (nullptr == api) {
    return;
  }
  api->UcanDeinitCanEx(m_handle, m_channel);
  systec::release(m_device);
}

int
CSysteccanDriver::hwWrite(const canalMsgFD &msg)
{
  if (m_flags & SYSTECCAN_FLAG_LISTEN_ONLY) {
    return CANAL_ERROR_NOT_SUPPORTED;
  }

  systec::tCanMsgStruct tx;
  std::memset(&tx, 0, sizeof(tx));
  tx.m_dwID = msg.id;
  tx.m_bFF  = (msg.flags & CANAL_IDFLAG_EXTENDED) ? systec::USBCAN_MSG_FF_EXT : systec::USBCAN_MSG_FF_STD;
  tx.m_bDLC = msg.sizeData;
  if (msg.flags & CANAL_IDFLAG_RTR) {
    tx.m_bFF |= systec::USBCAN_MSG_FF_RTR;
  }
  else {
    std::memcpy(tx.m_bData, msg.data, msg.sizeData);
  }

  std::lock_guard<std::mutex> lock(m_hwMutex);
  if (nullptr == m_api) {
    return CANAL_ERROR_NOT_OPEN;
  }
  uint32_t count = 1;
  const systec::UCANRET rv = m_api->UcanWriteCanMsgEx(m_handle, m_channel, &tx, &count);
  if (systec::USBCAN_ERR_DLL_TXFULL == rv) {
    return CANAL_ERROR_TRM_FULL;
  }
  if (!systec::ok(rv) || (0 == count)) {
    return CANAL_ERROR_HARDWARE;
  }
  return CANAL_ERROR_SUCCESS;
}

// Called with m_hwMutex held
void
CSysteccanDriver::hwUpdateStatus(void)
{
  systec::tStatusStruct st;
  std::memset(&st, 0, sizeof(st));
  systec::UCANRET rv;
  if (nullptr != m_api->UcanGetStatusEx) {
    rv = m_api->UcanGetStatusEx(m_handle, m_channel, &st);
  }
  else if (0 == m_channel) {
    rv = m_api->UcanGetStatus(m_handle, &st);
  }
  else {
    return; // An old library: no status for channel 1
  }
  if (!systec::ok(rv)) {
    return;
  }

  const uint16_t s  = st.m_wCanStatus;
  unsigned long bus = CANAL_STATUS_ACTIVE;
  if (s & systec::USBCAN_CANERR_BUSOFF) {
    bus = CANAL_STATUS_BUS_OFF;
  }
  else if (s & systec::USBCAN_CANERR_BUSHEAVY) {
    bus = CANAL_STATUS_PASSIVE;
  }
  else if (s & systec::USBCAN_CANERR_BUSLIGHT) {
    bus = CANAL_STATUS_BUS_WARN;
  }

  const uint16_t added = (uint16_t) (s & ~m_canStatus);
  m_canStatus          = s;
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    const unsigned long keep = CANAL_STATUS_RECIVE_BUFFER_FULL | CANAL_STATUS_TRANSMIT_BUFFER_FULL;
    m_status.channel_status  = (m_status.channel_status & keep) | bus;
    if (added & systec::USBCAN_CANERR_BUSLIGHT) {
      m_stat.cntBusWarnings++;
    }
    if (added & systec::USBCAN_CANERR_BUSOFF) {
      m_stat.cntBusOff++;
    }
    if (added & (systec::USBCAN_CANERR_OVERRUN | systec::USBCAN_CANERR_QOVERRUN)) {
      m_stat.cntOverruns++;
    }
  }

  // Leave bus off
  if ((s & systec::USBCAN_CANERR_BUSOFF) && !(m_flags & SYSTECCAN_FLAG_NO_BUSOFF_RESET)) {
    if (nullptr != m_api->UcanResetCanEx) {
      m_api->UcanResetCanEx(m_handle, m_channel, 0); // USBCAN_RESET_ALL
    }
    else if (0 == m_channel) {
      m_api->UcanResetCan(m_handle);
    }
  }
}

bool
CSysteccanDriver::hwRead(canalMsgFD &msg, uint32_t timeout)
{
  const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout);

  while (m_bRun) {
    {
      std::lock_guard<std::mutex> lock(m_hwMutex);
      if (nullptr == m_api) {
        return false;
      }

      const auto now = std::chrono::steady_clock::now();
      if (now >= m_nextStatus) {
        m_nextStatus = now + std::chrono::milliseconds(250);
        hwUpdateStatus();
      }

      systec::tCanMsgStruct rx;
      std::memset(&rx, 0, sizeof(rx));
      uint8_t channel = m_channel;
      uint32_t count  = 1;
      const systec::UCANRET rv = m_api->UcanReadCanMsgEx(m_handle, &channel, &rx, &count);
      if (systec::ok(rv) && (systec::USBCAN_WARN_NODATA != rv) && (count > 0)) {
        if ((systec::USBCAN_WARN_SYS_RXOVERRUN == rv) || (systec::USBCAN_WARN_DLL_RXOVERRUN == rv) ||
            (systec::USBCAN_WARN_FW_RXOVERRUN == rv)) {
          std::lock_guard<std::mutex> slock(m_mutex);
          m_stat.cntOverruns++;
        }
        msg.flags = 0;
        if (rx.m_bFF & systec::USBCAN_MSG_FF_EXT) {
          msg.flags |= CANAL_IDFLAG_EXTENDED;
        }
        if (rx.m_bFF & systec::USBCAN_MSG_FF_RTR) {
          msg.flags |= CANAL_IDFLAG_RTR;
        }
        msg.id = rx.m_dwID & ((msg.flags & CANAL_IDFLAG_EXTENDED) ? CAN_MAX_EXTENDED_ID : CAN_MAX_STANDARD_ID);
        msg.sizeData = (rx.m_bDLC > 8) ? 8 : rx.m_bDLC;
        if (!(msg.flags & CANAL_IDFLAG_RTR)) {
          std::memcpy(msg.data, rx.m_bData, msg.sizeData);
        }
        return true;
      }
    }

    // Nothing there: wait a little (close() wakes us)
    const auto now = std::chrono::steady_clock::now();
    if (now >= end) {
      return false;
    }
    std::unique_lock<std::mutex> lock(m_hwMutex);
    const auto wake = std::min(end, now + std::chrono::milliseconds(2));
    m_hwCv.wait_until(lock, wake, [&]() { return !m_bRun; });
  }
  return false;
}

int
CSysteccanDriver::hwSetBaudrate(uint32_t baudrate)
{
  // The USB-CANmodul takes the bit rate when the channel is started:
  // restart it with the new one
  const uint32_t speed = systecSpeed(baudrate);
  if (0 == speed) {
    return CANAL_ERROR_BAUDRATE;
  }

  std::lock_guard<std::mutex> lock(m_hwMutex);
  if (nullptr == m_api) {
    return CANAL_ERROR_NOT_OPEN;
  }
  systec::tUcanInitCanParam param;
  hwInitParam(speed, param);

  m_api->UcanDeinitCanEx(m_handle, m_channel);
  if (!systec::ok(m_api->UcanInitCanEx2(m_handle, m_channel, &param))) {
    // Back to the old bit rate
    systecTiming(m_bitrate, param);
    m_api->UcanInitCanEx2(m_handle, m_channel, &param);
    return CANAL_ERROR_BAUDRATE;
  }
  m_bitrate = speed;
  return CANAL_ERROR_SUCCESS;
}
