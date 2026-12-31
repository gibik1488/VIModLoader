// Only the C++ worker talks to release providers. Do not log signed URLs.
#include "online.h"
#include <chrono>
#include <cstdio>
#include <cstring>

extern "C" {
int sceNetPoolCreate(const char*, int, int);
void sceNetPoolDestroy(int);
int sceSslInit(size_t);
int sceSslTerm(int);
int sceHttpInit(int, int, size_t);
int sceHttpTerm(int);
int sceHttpCreateTemplate(int, const char*, int, int);
int sceHttpDeleteTemplate(int);
int sceHttpCreateConnectionWithURL(int, const char*, bool);
int sceHttpDeleteConnection(int);
int sceHttpCreateRequestWithURL(int, int, const char*, uint64_t);
int sceHttpDeleteRequest(int);
int sceHttpSetAutoRedirect(int, int);
int sceHttpSetResolveTimeOut(int, unsigned);
int sceHttpSetConnectTimeOut(int, unsigned);
int sceHttpSetSendTimeOut(int, unsigned);
int sceHttpSetRecvTimeOut(int, unsigned);
int sceHttpSetResponseHeaderMaxSize(int, size_t);
int sceHttpSendRequest(int, const void*, size_t);
int sceHttpGetStatusCode(int, int*);
int sceHttpGetAllResponseHeaders(int, char**, size_t*);
int sceHttpReadData(int, void*, uint32_t);
}

namespace manage::online {
namespace {
thread_local char detail[160];
constexpr size_t header_limit = 32768;

std::string origin(const std::string& url) { return url.substr(0, url.find('/', 8)); }

bool trusted(const std::string& url) {
    if (url.size() > 8192 || url.find_first_of("\\#") != std::string::npos) return false;
    for (unsigned char c : url)
        if (c <= 32 || c >= 127) return false;
    if (url.find("https://lucia.st/git/seven/homestead/") == 0) return true;
    for (auto host : {"api.github.com", "github.com", "release-assets.githubusercontent.com",
                      "objects.githubusercontent.com", "git.gtahub.st"})
        if (url.find(std::string("https://") + host + "/") == 0) return true;
    return false;
}

Why failed(const char* reason, const std::string& url, const char* stage, int code) {
    const auto host = trusted(url) ? origin(url).substr(8) : "untrusted";
    snprintf(detail, sizeof detail, "%s %s (%d, 0x%08x)", host.c_str(), stage, code, unsigned(code));
    return reason;
}

// The native header buffer may start directly with Location, or with a
// status line. It may include its terminating NUL in the byte count.
std::string redirect(const std::string& base, const char* buffer, size_t size) {
    if (!buffer || !size || size > header_limit) return {};
    if (buffer[size - 1] == '\0') --size;
    const std::string head(buffer, size);
    std::string value;
    for (size_t pos = 0; pos < head.size();) {
        const auto end = head.find('\n', pos);
        const auto line = head.substr(pos, end - pos);
        if (lower(line.substr(0, 9)) == "location:") {
            if (!value.empty()) return {};
            const auto from = line.find_first_not_of(" \t\r", 9);
            if (from == std::string::npos) return {};
            value = line.substr(from, line.find_last_not_of(" \t\r") - from + 1);
        }
        if (end == std::string::npos) break;
        pos = end + 1;
    }
    const auto fragment = value.find('#');
    if (fragment != std::string::npos) value.erase(fragment);
    if (value.empty()) return {};
    if (value.find("//") == 0) return "https:" + value;
    if (value[0] == '/') return origin(base) + value;
    const auto clean = base.substr(0, base.find('?'));
    if (value[0] == '?') return clean + value;
    if (value.substr(0, value.find_first_of("/?")).find(':') != std::string::npos) return value;
    return clean.substr(0, clean.rfind('/') + 1) + value;
}

struct Session {
    int net = -1, ssl = -1, http = -1, tmpl = -1;
    ~Session() {
        if (tmpl >= 0) sceHttpDeleteTemplate(tmpl);
        if (http >= 0) sceHttpTerm(http);
        if (ssl >= 0) sceSslTerm(ssl);
        if (net >= 0) sceNetPoolDestroy(net);
    }
    Why open(const std::string& url) {
        net = sceNetPoolCreate("VIModCatalog", 256 * 1024, 0);
        if (net < 0) return failed("http_init", url, "net pool", net);
        ssl = sceSslInit(512 * 1024);
        if (ssl < 0) return failed("http_init", url, "SSL init", ssl);
        http = sceHttpInit(net, ssl, 512 * 1024);
        if (http < 0) return failed("http_init", url, "HTTP init", http);
        tmpl = sceHttpCreateTemplate(http, "VIModLoader/0.36.1", 2, 0);
        if (tmpl < 0) return failed("http_init", url, "HTTP template", tmpl);
        // Keep certificate/hostname verification. Validate each redirect before following it.
        int rc = sceHttpSetAutoRedirect(tmpl, 0);
        if (rc < 0) return failed("http_init", url, "manual redirect mode", rc);
        if ((rc = sceHttpSetResolveTimeOut(tmpl, 6000000)) < 0 || (rc = sceHttpSetConnectTimeOut(tmpl, 10000000)) < 0 ||
            (rc = sceHttpSetSendTimeOut(tmpl, 15000000)) < 0 || (rc = sceHttpSetRecvTimeOut(tmpl, 25000000)) < 0)
            return failed("http_init", url, "timeout settings", rc);
        return nullptr;
    }
};
struct Request {
    int conn = -1, req = -1;
    ~Request() {
        if (req >= 0) sceHttpDeleteRequest(req);
        if (conn >= 0) sceHttpDeleteConnection(conn);
    }
};
}
const char* transfer_detail() { return detail; }

Why get(const std::string& source, Meter* meter, const Sink& sink) {
    detail[0] = 0;
    if (!trusted(source)) return "unsafe";
    if (meter->stop) return "stopped";
    Session s;
    if (Why why = s.open(source)) return why;
    std::string url = source;
    const auto limit = std::chrono::steady_clock::now() + std::chrono::hours(3);
    int hops = 0;
    bool retried = false;
    for (;;) {
        if (meter->stop) return "stopped";
        Request r;
        r.conn = sceHttpCreateConnectionWithURL(s.tmpl, url.c_str(), false);
        if (r.conn < 0) return failed("http_connect", url, "create connection", r.conn);
        r.req = sceHttpCreateRequestWithURL(r.conn, 0, url.c_str(), 0);
        if (r.req < 0) return failed("http_connect", url, "create request", r.req);
        // Signed release transfers can have large Location and cookie headers.
        const int cap = sceHttpSetResponseHeaderMaxSize(r.req, header_limit);
        int rc = sceHttpSendRequest(r.req, nullptr, 0);
        if (rc < 0) {
            if (!retried) {
                retried = true;
                continue;
            }
            return failed("http_send", url, cap < 0 ? "send (default header limit)" : "send", rc);
        }
        int code = 0;
        rc = sceHttpGetStatusCode(r.req, &code);
        if (rc < 0) return failed("http_status", url, "read status", rc);
        if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
            char* raw = nullptr;
            size_t n = 0;
            rc = sceHttpGetAllResponseHeaders(r.req, &raw, &n);
            if (rc < 0) return failed("http_redirect", url, "read headers", rc);
            const auto target = redirect(url, raw, n);
            if (!trusted(target) || target == url || ++hops > 5)
                return failed("http_redirect", url, "invalid or blocked redirect", code);
            url = target;
            continue;
        }
        if (!retried && (code == 408 || code == 502 || code == 503 || code == 504)) {
            retried = true;
            continue;
        }
        if (code == 403 || code == 429) return failed("http_denied", url, "HTTP", code);
        if (code == 404 || code == 410) return failed("http_missing", url, "HTTP", code);
        if (code != 200) return failed("http_status", url, "HTTP", code);
        std::vector<unsigned char> chunk(64 * 1024);
        // Once the first bytes are delivered, never replay a partial file.
        for (;;) {
            if (meter->stop) return "stopped";
            if (std::chrono::steady_clock::now() > limit) return failed("http_read", url, "timeout", 0);
            const int n = sceHttpReadData(r.req, chunk.data(), chunk.size());
            if (!n) return nullptr;
            if (n < 0 || size_t(n) > chunk.size()) return failed("http_read", url, "read", n);
            if (Why w = sink(chunk.data(), n)) return w;
        }
    }
}
}
