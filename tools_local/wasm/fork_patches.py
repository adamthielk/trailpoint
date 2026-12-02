#!/usr/bin/env python3
"""Build-only patches so other firmwares compile for the browser.

Used by .github/workflows/emulator-forks.yml after `pio pkg install`. Each
patch is an exact text replacement that must match once; when a firmware
changes and a patch stops matching, the build fails here and says which.

    python3 fork_patches.py crossnext path/to/CrossNext
"""
import pathlib
import sys


def sub(root, rel, old, new, count=1):
    p = root / rel
    s = p.read_text()
    if s.count(old) != count:
        sys.exit(f"patch no longer matches: {rel}: {old[:60]!r}")
    p.write_text(s.replace(old, new))


def sim(root):
    return root / ".pio/libdeps/simulator_x4_pro/simulator/src"


def crossnext(root, *_):
    s = sim(root).relative_to(root)
    # HAL methods CrossNext added that the simulator it pins does not have.
    sub(root, s / "HalMemory.h", "  static PsramBuffer allocatePsram(size_t bytes);",
        "  static PsramBuffer allocatePsram(size_t bytes);\n"
        "  static void* reallocatePsram(void* buffer, size_t bytes) { return ::realloc(buffer, bytes); }")
    sub(root, s / "HalMemory.h", "#include <cstddef>", "#include <cstddef>\n#include <cstdlib>")
    sub(root, s / "HalFrontlight.h", "  void setOn(bool on);", "  void setOn(bool on);\n  void setSleepPreview(bool) {}")
    # BookOrbit checks WiFi.mode()'s result; the simulator's returns void.
    sub(root, s / "WiFi.h", "  void mode(int mode) {\n    currentMode = static_cast<wifi_mode_t>(mode);\n    if (mode == WIFI_OFF)\n      currentStatus = WL_DISCONNECTED;\n  }",
        "  bool mode(int mode) {\n    currentMode = static_cast<wifi_mode_t>(mode);\n    if (mode == WIFI_OFF)\n      currentStatus = WL_DISCONNECTED;\n    return true;\n  }")
    # Emscripten's <limits.h> defines PAGE_SIZE.
    for rel in ("src/apps_local/bookorbit/BookOrbitCatalogActivity.h", "src/apps_local/bookorbit/BookOrbitCatalogActivity.cpp"):
        p = root / rel
        p.write_text(p.read_text().replace("PAGE_SIZE", "ORBIT_PAGE_SIZE"))
    # The simulator's HTTPClient::getString() is Arduino String, not std::string.
    sub(root, "lib/KOReaderSync/KOReaderSyncClient.cpp", "endpoint ? response : http.getString()",
        "endpoint ? response : std::string(http.getString().c_str())")


def vcodex(root, boydj):
    """Upstream's simulator (it matches vcodex's HAL) plus the vcodex shims
    from boydj/crosspoint-simulator#cpr-vcodex, passed as the second path."""
    s = sim(root)
    b = pathlib.Path(boydj).resolve() / "src"
    for rel in ("Esp.h", "common/FsDateTime.h", "MD5Builder_linux.h", "MD5Builder_mac.h", "esp_http_client.h",
                "HalClock.h", "HalClock.cpp"):
        (s / rel).parent.mkdir(parents=True, exist_ok=True)
        (s / rel).write_bytes((b / rel).read_bytes())
    # freeink-sdk's ContentProtection.h is the real one; the simulator's copy redefines it.
    (s / "ContentProtection.h").unlink()
    # TrailPoint's canned HTTP and local radio are CrossPlay pieces vcodex lacks.
    w = "tools_local/wasm/build.py"
    sub(root, w, '    "HttpDownloader.cpp",\n', "")
    sub(root, w, '    SRC / "link_browser.cpp",\n    SRC / "http_canned.cpp",\n', "")
    for name in ("bind", "inbox", "inbox_size", "deliver"):
        sub(root, w, f'        "_crossplay_link_{name}",\n', "")
    r = s.relative_to(root)
    sub(root, r / "HalClock.h", "  bool writeUtcTm(const struct tm& utc);",
        "  bool writeUtcTm(const struct tm& utc);\n"
        "  void setTimezone(const char* tz) { if (tz) { setenv(\"TZ\", tz, 1); tzset(); } }")
    sub(root, r / "HTTPClient.h", "  void begin(NetworkClient& client, const char* url) {\n    (void)client;\n    url_ = url ? url : \"\";\n    responseBody_.s.clear();\n    responseStream_.reset();\n    statusCode_ = 0;\n    responseComplete_ = false;\n    responseHeaders_.clear();\n  }",
        "  bool begin(NetworkClient& client, const char* url) {\n    (void)client;\n    url_ = url ? url : \"\";\n    responseBody_.s.clear();\n    responseStream_.reset();\n    statusCode_ = 0;\n    responseComplete_ = false;\n    responseHeaders_.clear();\n    return true;\n  }")
    # vcodex compiles freeink-sdk's real content-protection code; drop the stand-ins.
    f = s / "firmware_link_stubs.cpp"
    t = f.read_text()
    i, j = t.index("namespace freeink::content {"), t.index("// ---------------------------------------------------------------------------\n// MySerialImpl")
    f.write_text(t[:i] + t[j:])
    sub(root, r / "BoardConfig.h", "inline bool hasHomeKey()", "inline bool hasHaptics() { return false; }\ninline bool hasHomeKey()")
    sub(root, r / "WiFi.h", "  template <typename Callback>\n  void onEvent(",
        "  wl_status_t begin(const char *ssid, const char *pass, int32_t, const uint8_t *, bool = true) {\n"
        "    return begin(ssid, pass);\n  }\n  template <typename Callback>\n  void onEvent(")
    sub(root, r / "WiFi.h", "  bool softAP(const char *ssid,",
        "  bool softAPConfig(IPAddress, IPAddress, IPAddress, IPAddress = IPAddress(), IPAddress = IPAddress()) { return true; }\n"
        "  bool softAP(const char *ssid,")
    sub(root, r / "WiFi.h", "  int32_t channel() { return currentStatus == WL_CONNECTED ? 1 : 0; }",
        "  int32_t channel() { return currentStatus == WL_CONNECTED ? 1 : 0; }\n"
        "  int32_t channel(int) { return 1; }\n"
        "  uint8_t *BSSID(int i, uint8_t *bssid) {\n"
        "    if (bssid) { const uint8_t mac[6] = {2, 0, 0, 0, 0, static_cast<uint8_t>(0x10 + i)}; memcpy(bssid, mac, 6); }\n"
        "    return bssid;\n  }")


if __name__ == "__main__":
    {"crossnext": crossnext, "vcodex": vcodex}[sys.argv[1]](pathlib.Path(sys.argv[2]).resolve(), *sys.argv[3:])
