// The network, canned.
//
// The browser build has no sockets, and the two apps that want the internet --
// Hacker News and the Connections daily -- are the two that look most broken
// without it: one shows NO LUCK, the other offers a download that cannot
// happen. Faking them is honest here in a way it would not be on the device,
// because the page's claim is "this is the firmware", not "this is online".
//
// So this replaces HttpDownloader for the browser build only. Every request is
// answered from files under /canned on the preloaded card, captured from the
// real endpoints on the day the card was built. Nothing in src/ or lib/
// changes; build.py skips the real HttpDownloader.cpp and compiles this
// instead.
//
// A URL with no canned answer fails exactly as an unreachable host would, and
// logs the URL so filling the gap is mechanical rather than detective work.

#include <HalStorage.h>
#include <Logging.h>

#include <emscripten.h>
#include <strings.h>

#include <cstdlib>
#include <cstring>
#include <string>

#include "../../../src/network/HttpDownloader.h"

namespace {

constexpr size_t kChunk = 1024;

bool startsWith(const std::string& value, const char* prefix) { return value.rfind(prefix, 0) == 0; }

// Prefix match rather than a hash of the URL: the files stay legible on the
// card, and one canned item can answer every story id.
std::string cannedPathFor(const std::string& url) {
  if (startsWith(url, "https://hn.algolia.com/api/v1/search")) return "/canned/hn-front.json";
  if (startsWith(url, "https://hn.algolia.com/api/v1/items/")) return "/canned/hn-item.json";
  // r.jina.ai fronts an arbitrary article; one piece of prose answers for all
  // of them, which is what a demo needs and all it needs.
  if (startsWith(url, "https://r.jina.ai/")) return "/canned/hn-article.txt";
  // The published Connections archive. A 40-puzzle slice of the real thing,
  // cut by tools_local/wasm/connections_subset.py -- without this the app
  // opened on ARCHIVE 0, sent you through the Wi-Fi picker, and returned you
  // to the same empty screen with nothing said. It was the only app on the
  // shelf that could not be played here at all.
  if (startsWith(url, "https://raw.githubusercontent.com/Eyefyre/NYT-Connections-Answers/")) {
    return "/canned/connections.json";
  }
  // xkcd's latest-comic endpoint, answering with the newest comic that is
  // actually on this card, so UPDATE says "up to date" instead of "xkcd.com
  // did not answer". The card's pack IS current as far as this build is
  // concerned, so that is the honest answer rather than a softer one.
  //
  // Must be tested before any other xkcd.com prefix: the per-comic URL is
  // https://xkcd.com/<n>/info.0.json and this one is a strict prefix of
  // nothing else, but a broad "https://xkcd.com/" rule added later would
  // shadow it. Per-comic is deliberately left unanswered -- it is only
  // reached when there is something newer to fetch, and there never is.
  if (startsWith(url, "https://xkcd.com/info.0.json")) return "/canned/xkcd-latest.json";
  return "";
}

// One reader for all four entry points, so a URL that works through one of them
// works through every one.
bool readCanned(const std::string& url, const HttpDownloader::DataCallback& onData) {
  const std::string path = cannedPathFor(url);
  if (path.empty()) {
    LOG_ERR("HTTPCAN", "no canned answer for %s", url.c_str());
    return false;
  }
  HalFile file;
  if (!Storage.openFileForRead("HTTPCAN", path.c_str(), file)) {
    LOG_ERR("HTTPCAN", "%s is missing from the card", path.c_str());
    return false;
  }
  uint8_t buffer[kChunk];
  while (true) {
    const int read = file.read(buffer, sizeof(buffer));
    if (read <= 0) break;
    if (!onData(buffer, static_cast<size_t>(read))) return false;
  }
  LOG_INF("HTTPCAN", "served %s from %s", url.c_str(), path.c_str());
  return true;
}


// TrailPoint: requests to the X4 bridge (/api/x4/...) go to the real network.
// The page is served by that bridge, so they are same-origin, and a
// synchronous XHR is allowed here because the firmware runs on a worker.
// Returns a malloc'd buffer (caller frees) or 0, and sets *status.
EM_JS(uint8_t*, trailpoint_xhr, (const char* url, const char* key, int* status, int* len), {
  try {
    var x = new XMLHttpRequest();
    x.open("GET", UTF8ToString(url), false);
    x.responseType = "arraybuffer";
    var k = UTF8ToString(key);
    if (k) x.setRequestHeader("X-Bridge-Key", k);
    x.send(null);
    HEAP32[status >> 2] = x.status;
    if (x.status < 200 || x.status >= 300 || !x.response) return 0;
    var bytes = new Uint8Array(x.response);
    var p = _malloc(bytes.length || 1);
    HEAPU8.set(bytes, p);
    HEAP32[len >> 2] = bytes.length;
    return p;
  } catch (e) {
    HEAP32[status >> 2] = 0;
    return 0;
  }
});

int lastHttpStatus = 0;

bool isTrailUrl(const std::string& url) { return url.find("/api/x4/") != std::string::npos; }

bool readLive(const std::string& url, const std::vector<HttpDownloader::Header>& headers,
              const HttpDownloader::DataCallback& onData) {
  std::string key;
  for (const auto& h : headers) {
    if (strcasecmp(h.first.c_str(), "X-Bridge-Key") == 0) key = h.second;
  }
  int status = 0;
  int len = 0;
  uint8_t* body = trailpoint_xhr(url.c_str(), key.c_str(), &status, &len);
  lastHttpStatus = status;
  if (body == nullptr) {
    LOG_ERR("HTTPLIVE", "%s -> HTTP %d", url.c_str(), status);
    return false;
  }
  bool ok = true;
  for (int off = 0; off < len && ok; off += static_cast<int>(kChunk)) {
    const int n = len - off < static_cast<int>(kChunk) ? len - off : static_cast<int>(kChunk);
    ok = onData(body + off, static_cast<size_t>(n));
  }
  free(body);
  LOG_INF("HTTPLIVE", "%s -> %d bytes", url.c_str(), len);
  return ok;
}

}  // namespace

// The browser build answers from files on the card, so there is no server and
// no status line. 0 is the same value the device reports when a request never
// got a reply, which is what a missing canned file is.
int HttpDownloader::lastStatus() { return lastHttpStatus; }

// A canned answer comes from the card, so nothing is ever redirected.
bool HttpDownloader::lastAnswerRedirected() { return false; }

// CrossPoint 2.0's OPDS path (bearer tokens, Accept negotiation, a status out):
// none of that changes which canned file answers, so only the status is set.
bool HttpDownloader::fetchUrl(const std::string& url, const DataCallback& onData, const FetchOptions& options) {
  const bool ok = readCanned(url, onData);
  if (options.statusOut) *options.statusOut = ok ? 200 : 0;
  return ok;
}

// POSTs reach a server that is not there: an OAuth token request and an LCP
// license fetch both fail as an unreachable host would, which is what the
// browser build is.
bool HttpDownloader::postForm(const std::string&, const std::string&, std::string& outResponse, int* statusOut) {
  outResponse.clear();
  if (statusOut) *statusOut = 0;
  return false;
}

HttpDownloader::DownloadError HttpDownloader::postToFile(const std::string&, const std::string&, const std::string&,
                                                         const std::string&, ProgressCallback, const bool*) {
  return HTTP_ERROR;
}

bool HttpDownloader::fetchUrl(const std::string& url, std::string& outContent, const std::string&, const std::string&) {
  outContent.clear();
  return readCanned(url, [&outContent](const uint8_t* data, const size_t len) {
    outContent.append(reinterpret_cast<const char*>(data), len);
    return true;
  });
}

bool HttpDownloader::fetchUrl(const std::string& url, Stream& stream, const std::string&, const std::string&,
                              const std::vector<Header>&) {
  return readCanned(url, [&stream](const uint8_t* data, const size_t len) {
    stream.write(data, len);
    return true;
  });
}

bool HttpDownloader::fetchUrl(const std::string& url, const DataCallback& onData, const std::string&,
                              const std::string&, const std::vector<Header>&) {
  return readCanned(url, onData);
}

// The trailing bool is upstream's downgradeRedirectsToHttp (#3377): a TLS
// concern, meaningless for a canned response, but the definition must match
// the declaration or the browser build stops at this file, as it did on the
// 2026-09-11 sync.
HttpDownloader::DownloadError HttpDownloader::downloadToFile(const std::string& url, const std::string& destPath,
                                                             ProgressCallback progress, const bool* cancelFlag,
                                                             const std::string&, const std::string&,
                                                             const std::vector<Header>& headers, bool) {
  HalFile out;
  if (!Storage.openFileForWrite("HTTPCAN", destPath.c_str(), out)) return FILE_ERROR;
  size_t written = 0;
  bool aborted = false;
  const HttpDownloader::DataCallback sink = [&](const uint8_t* data, const size_t len) {
    if (cancelFlag != nullptr && *cancelFlag) {
      aborted = true;
      return false;
    }
    out.write(data, len);
    written += len;
    if (progress) progress(written, 0);
    return true;
  };
  const bool ok = isTrailUrl(url) ? readLive(url, headers, sink) : readCanned(url, sink);
  if (aborted) return ABORTED;
  return ok ? OK : HTTP_ERROR;
}
