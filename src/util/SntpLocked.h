#pragma once

#include <esp_sntp.h>

// esp_sntp_stop() and esp_sntp_init() arm and cancel lwIP timers, and with
// CONFIG_LWIP_TCPIP_CORE_LOCKING that has to happen under the core lock or
// lwIP asserts ("Required to lock TCPIP core functionality!") and the reader
// reboots. Arduino's configTime() takes the lock itself; these don't.
#if __has_include(<sdkconfig.h>)  // device only: the simulator has neither
#include <lwip/tcpip.h>
#include <sdkconfig.h>
#endif

// Takes the core lock unless this task already holds it (the lock is not
// recursive), the same check esp32-hal-time.c makes for configTime().
class SntpCoreLock {
 public:
#if defined(CONFIG_LWIP_TCPIP_CORE_LOCKING) && CONFIG_LWIP_TCPIP_CORE_LOCKING
  SntpCoreLock() : took_(!sys_thread_tcpip(LWIP_CORE_LOCK_QUERY_HOLDER)) {
    if (took_) LOCK_TCPIP_CORE();
  }
  ~SntpCoreLock() {
    if (took_) UNLOCK_TCPIP_CORE();
  }

 private:
  const bool took_;
#endif
};

inline void sntpStopLocked() {
  SntpCoreLock lock;
  if (esp_sntp_enabled()) esp_sntp_stop();
}

inline void sntpStartLocked(const char* server) {
  SntpCoreLock lock;
  if (esp_sntp_enabled()) esp_sntp_stop();
  esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
  esp_sntp_setservername(0, server);
  esp_sntp_init();
}
