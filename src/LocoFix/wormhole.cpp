// A meeting of two games on a magic-wormhole Mailbox server: the WebSocket
// (Windows' own WinHTTP: the TLS and the WebSocket both), the server's messages, and on them the wormhole client
// protocol of wormhole_key.h and cpace.h - until both games hold the same key and have passed each other one line.
// lan.cpp's INTERNET hosting and joining call it; the match itself then goes through a Transit Relay (mp.cpp).
//
// The connection has a thread of its own, which connects and then only reads: every message of the server goes into
// a queue. The steps (connect, allocate, claim, agree ...) run on the caller's thread, send, and wait on the queue
// with their own deadlines; WinHTTP's handles are synchronous and wait for ever. cancel() ends the step that waits;
// leave() then tells the server (the nameplate released, the mailbox closed) and closes the handles, which ends the
// reading thread's wait.
#include "wormhole.h"

#include "hashcash.h"
#include "lan_auth.h"
#include "mod_json.h"
#include "patch.h"
#include "cpace.h"
#include "wormhole_key.h"

#include <winhttp.h>
#include <ws2tcpip.h>

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <mutex>
#include <thread>

#pragma comment(lib, "winhttp.lib")

namespace wormhole {

namespace {

// Least Authority's terms let other applications use its servers (TERMS.md section 1.6 of
// github.com/LeastAuthority/destiny, read 2026-12-10).
// The game's own list of servers (wormhole.h server_list), the first the one chosen at the start. Checked on
// 2026-12-11: each mailbox answers as a Mailbox server, each relay as a Transit Relay.
//   - magic-wormhole's own public servers, the `wormhole` tool's defaults, run by its author Brian Warner
//     (public_relay.py: "a relay I run on a personal server"; the tool's ws://relay.magic-wormhole.io:4000/v1 is the
//     same server without TLS);
//   - Least Authority's, by the two names it gives them: mailbox.mw.leastauthority.com and relay... are what its
//     Destiny app is built with (lib/main_la.dart), mailbox.winden.app and relay.winden.app what its Winden web app
//     is - one machine and one certificate, so a game under either name meets a game under the other. The Destiny
//     page's wss://wormhole.app:4001/v1 and wss://wormhole.app:4003 answered nothing on that day.
const Server DEFAULT_SERVERS[] = {
    {"Magic Wormhole (by Brian Warner)", "wss://relay.magic-wormhole.io/v1", "tcp://transit.magic-wormhole.io:4001"},
    {"Destiny (by Least Authority)", "wss://mailbox.mw.leastauthority.com/v1", "tcp://relay.mw.leastauthority.com:4001"},
    {"Winden (by Least Authority)", "wss://mailbox.winden.app/v1", "wss://relay.winden.app"},
};
constexpr size_t MAX_SERVERS = 16;   // of a file's list
constexpr size_t MAX_NAME = 32;      // a server's name: a line of the page, in its brackets

constexpr unsigned CONNECT_MS = 20000;   // the connection and the server's welcome
constexpr unsigned ANSWER_MS = 15000;    // the server's answer to a command; the other side's next message once it is there
constexpr unsigned PING_MS = 20000;      // while a step waits for the other side: the connection kept in use
constexpr size_t MAX_MESSAGE = 16384;    // a message of the server: more is not one of this protocol
constexpr size_t MAX_LINE = 512;         // the application's line (lan.cpp's SETTINGS)
constexpr size_t MAX_PAKE = 256;         // the first two messages' bodies, as hex: {"cpace_v1": "<64 hex>"} is 160
constexpr size_t MAX_EVENTS = 64;        // the server's messages not yet read by a step: a meeting has a dozen in all

std::wstring widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }   // ASCII

std::string json_string(const std::string& s) {
    std::string out = "\"";
    for (const unsigned char c : s) {
        if (c == '"' || c == '\\') { out += '\\'; out += static_cast<char>(c); }
        else if (c < 0x20 || c > 0x7e) { char u[8]; std::snprintf(u, sizeof u, "\\u%04x", c); out += u; }
        else out += static_cast<char>(c);
    }
    return out + "\"";
}

struct Event {
    enum Kind { OPEN, FAILED, MESSAGE, CLOSED } kind;
    std::string text;
};

// The connection: the reading thread's and the steps', under its mutex.
//
// The handles are the reading thread's to use and another thread's to close (closing one is the only way to end a
// WinHTTP call that waits). So that a closed handle's number is never used as a handle again: the reading thread
// counts itself into every WinHTTP call (Use) and starts none once `closing` is set; close() closes the handles and
// then waits until that thread is out of its call; and no handle of any connection is made while one closes
// (g_handles) - a number freed here cannot become another connection's handle before the call that still holds it
// has ended.
std::mutex g_handles;

struct Conn {
    std::mutex mu;
    std::condition_variable cv;
    std::deque<Event> events;
    HINTERNET session = nullptr, connection = nullptr, request = nullptr, socket = nullptr;
    bool closing = false;
    int in_use = 0;   // the reading thread is in a WinHTTP call (0 or 1)

    // The reading thread's WinHTTP call: false when the connection is being closed (the call is then not made).
    struct Use {
        Conn& c;
        bool ok;
        explicit Use(Conn& conn) : c(conn) {
            std::lock_guard<std::mutex> l(c.mu);
            ok = !c.closing;
            if (ok) ++c.in_use;
        }
        ~Use() {
            if (!ok) return;
            std::lock_guard<std::mutex> l(c.mu);
            --c.in_use;
            c.cv.notify_all();
        }
        explicit operator bool() const { return ok; }
    };

    // false: the queue is full (nothing is added)
    bool push(Event::Kind kind, const std::string& text = "") {
        std::lock_guard<std::mutex> l(mu);
        if (kind == Event::MESSAGE && events.size() >= MAX_EVENTS) return false;
        events.push_back({kind, text});
        cv.notify_all();
        return true;
    }
    void events_full() {   // the reading thread stops: what is queued is read, then the connection counts as ended
        std::lock_guard<std::mutex> l(mu);
        events.push_back({Event::CLOSED, "the server sends more messages than a meeting has"});
        cv.notify_all();
    }
    // Closes the handles: a call that waits on one of them ends with an error. Returns when the reading thread is
    // out of that call (5 s at most: a call that would not end must not hold the menu).
    void close() {
        std::lock_guard<std::mutex> making(g_handles);
        std::unique_lock<std::mutex> l(mu);
        closing = true;
        if (socket) WinHttpCloseHandle(socket);
        if (request) WinHttpCloseHandle(request);
        if (connection) WinHttpCloseHandle(connection);
        if (session) WinHttpCloseHandle(session);
        socket = request = connection = session = nullptr;
        cv.notify_all();
        cv.wait_for(l, std::chrono::seconds(5), [this] { return in_use == 0; });
    }
};

std::string last_error(const char* what) { return std::string(what) + " (error " + std::to_string(GetLastError()) + ")"; }

// The reading thread: the connection to url (ws:// or wss://), then every message into the queue. It uses its own
// copies of the handles, each call under Conn::Use; a call refused or ended because the connection is being closed
// ends the thread without a word (nobody reads the queue any more).
void reader(std::shared_ptr<Conn> c, std::string url) {
    bool secure = false;
    if (url.compare(0, 6, "wss://") == 0) { secure = true; url = "https://" + url.substr(6); }
    else if (url.compare(0, 5, "ws://") == 0) url = "http://" + url.substr(5);
    else { c->push(Event::FAILED, "the server's address is neither ws:// nor wss://"); return; }
    const std::wstring wide = widen(url);
    wchar_t host[256] = {}, path[1024] = {};
    URL_COMPONENTS parts = {};
    parts.dwStructSize = sizeof parts;
    parts.lpszHostName = host;
    parts.dwHostNameLength = 256;
    parts.lpszUrlPath = path;
    parts.dwUrlPathLength = 1024;
    if (!WinHttpCrackUrl(wide.c_str(), 0, 0, &parts)) { c->push(Event::FAILED, "the server's address is not one"); return; }

    // A handle made and put into its slot; null: none (`what` failed: said), or the connection is being closed.
    auto make = [&c](HINTERNET Conn::*slot, const char* what, const std::function<HINTERNET()>& open) -> HINTERNET {
        std::lock_guard<std::mutex> making(g_handles);
        HINTERNET h = nullptr;
        {
            Conn::Use use(*c);
            if (!use) return nullptr;
            h = open();
        }
        if (!h) { c->push(Event::FAILED, last_error(what)); return nullptr; }
        std::lock_guard<std::mutex> l(c->mu);
        if (c->closing) { WinHttpCloseHandle(h); return nullptr; }
        (*c).*slot = h;
        return h;
    };
    const std::wstring agent = L"OpenLocoland/" + widen(LOCOFIX_VERSION);
    const HINTERNET session = make(&Conn::session, "WinHttpOpen", [&] {
        HINTERNET h = WinHttpOpen(agent.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!h) h = WinHttpOpen(agent.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        // no receive timeout: a host waits for the other player as long as it likes; the steps have their own deadlines
        if (h) WinHttpSetTimeouts(h, 15000, 15000, 15000, 0);
        return h;
    });
    if (!session) return;
    const HINTERNET connection = make(&Conn::connection, "WinHttpConnect", [&] { return WinHttpConnect(session, host, parts.nPort, 0); });
    if (!connection) return;
    const HINTERNET request = make(&Conn::request, "WinHttpOpenRequest", [&] {
        return WinHttpOpenRequest(connection, L"GET", path[0] ? path : L"/", nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                  secure ? WINHTTP_FLAG_SECURE : 0);
    });
    if (!request) return;
    DWORD status = 0, size = sizeof status;
    {
        Conn::Use use(*c);   // the request and the server's answer: the calls that wait
        if (!use) return;
        if (!WinHttpSetOption(request, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0) ||
            !WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
            !WinHttpReceiveResponse(request, nullptr)) {
            c->push(Event::FAILED, last_error("no answer from the server"));
            return;
        }
        if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size,
                                 WINHTTP_NO_HEADER_INDEX) || status != 101) {
            c->push(Event::FAILED, "the server answered " + std::to_string(status) + ", not as a WebSocket");
            return;
        }
    }
    const HINTERNET socket = make(&Conn::socket, "WinHttpWebSocketCompleteUpgrade", [&] { return WinHttpWebSocketCompleteUpgrade(request, 0); });
    if (!socket) return;
    {
        std::lock_guard<std::mutex> l(c->mu);
        if (c->request) WinHttpCloseHandle(c->request);   // null: close() has closed it
        c->request = nullptr;
    }
    c->push(Event::OPEN);
    std::string message;
    char buffer[4096];
    for (;;) {
        DWORD read = 0, error;
        WINHTTP_WEB_SOCKET_BUFFER_TYPE type = WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE;
        {
            Conn::Use use(*c);
            if (!use) return;
            error = WinHttpWebSocketReceive(socket, buffer, sizeof buffer, &read, &type);
        }
        if (error != NO_ERROR) { c->push(Event::CLOSED, "the connection ended (error " + std::to_string(error) + ")"); return; }
        if (type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) { c->push(Event::CLOSED, "the server closed the connection"); return; }
        message.append(buffer, read);
        if (message.size() > MAX_MESSAGE) { c->push(Event::CLOSED, "a message of the server is too long"); return; }
        if (type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE || type == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE) {
            // a server that sends faster than the steps read (they wait on the queue all the time but for a Hashcash
            // stamp's seconds) is not one of this protocol: its messages are not kept without end
            if (!c->push(Event::MESSAGE, message)) {
                c->events_full();
                return;
            }
            message.clear();
        }
    }
}

const mod_json::Value* member(const mod_json::Value& v, const char* key, mod_json::Value::Kind kind) {
    if (v.kind != mod_json::Value::Object) return nullptr;
    const mod_json::Value* m = v.get(key);
    return m && m->kind == kind ? m : nullptr;
}
std::string text_of(const mod_json::Value& v, const char* key) {
    const mod_json::Value* m = member(v, key, mod_json::Value::String);
    return m ? m->text : "";
}

bool plain(const std::string& s, size_t max) {   // printable ASCII, not empty
    if (s.empty() || s.size() > max) return false;
    for (const unsigned char ch : s)
        if (ch < 0x20 || ch > 0x7e) return false;
    return true;
}

std::string read_file(const std::string& path, size_t max) {
    std::string data;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return data;
    char buf[65536];
    for (size_t n; data.size() <= max && (n = std::fread(buf, 1, sizeof buf, f)) > 0;) data.append(buf, n);
    std::fclose(f);
    return data.size() <= max ? data : "";
}

// An address taken apart: scheme://host[:port][/path]. tcp needs its port; ws is 80 and wss 443 when none is written.
struct Address {
    std::string scheme, host, path;
    int port = 0;
};
bool crack(const std::string& url, Address& a) {
    const size_t sep = url.find("://");
    if (sep == std::string::npos || url.size() > 200) return false;
    a.scheme = url.substr(0, sep);
    if (a.scheme != "tcp" && a.scheme != "ws" && a.scheme != "wss") return false;
    const size_t slash = url.find('/', sep + 3);
    std::string host = url.substr(sep + 3, slash == std::string::npos ? std::string::npos : slash - sep - 3);
    a.path = slash == std::string::npos ? "" : url.substr(slash);
    a.port = a.scheme == "ws" ? 80 : a.scheme == "wss" ? 443 : 0;
    const size_t colon = host.rfind(':');
    if (colon != std::string::npos) {
        const std::string digits = host.substr(colon + 1);
        if (digits.empty() || digits.size() > 5) return false;
        a.port = 0;
        for (const char ch : digits) {
            if (ch < '0' || ch > '9') return false;
            a.port = a.port * 10 + (ch - '0');
        }
        host.resize(colon);
    }
    if (host.empty() || host.size() > 253 || a.port < 1 || a.port > 65535) return false;
    for (const char ch : host)
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '.' || ch == '-')) return false;
    for (const char ch : a.path)
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '.' || ch == '-' || ch == '/' || ch == '_'))
            return false;
    if (a.scheme == "tcp" && !a.path.empty()) return false;
    a.host = host;
    return true;
}

bool valid_mailbox(const std::string& url) {
    Address a;
    return crack(url, a) && a.scheme != "tcp";
}

// A TCP connection to host:port within wait_ms (the name's lookup and the connection each); INVALID_SOCKET none.
// took_ms: the connect alone (not the name's lookup). refused (when given): the host answered and refused the
// connection (it was reached).
// The lookup runs on its own thread, because getaddrinfo cannot be given a time and takes about 20 s without a
// network - which a connection made again in a match (mp.cpp) cannot spend on every try. The address a name gave is
// kept after a connection to it worked, and such a connection goes to the kept address at once while the name is
// looked up beside it; a lookup that gives another address is followed. "Refused" is believed only when the lookup
// worked too: a NAT without its network answers a connection with a reset of its own (seen with VMware's), which
// looks like the host's refusal, while the name is then not found.
struct Lookup {
    std::mutex lock;
    std::condition_variable changed;
    bool done = false, ok = false;
    sockaddr_in to = {};
};
std::mutex g_resolved_lock;
std::map<std::string, sockaddr_in> g_resolved;
SOCKET connect_within(const sockaddr_in& to, unsigned wait_ms, double* took_ms, bool& refused) {
    refused = false;
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    u_long nonblocking = 1;
    ioctlsocket(s, FIONBIO, &nonblocking);
    LARGE_INTEGER freq, t0, t1;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);
    bool ok = connect(s, reinterpret_cast<const sockaddr*>(&to), sizeof to) == 0;
    if (!ok && WSAGetLastError() == WSAEWOULDBLOCK) {
        fd_set w, e;
        FD_ZERO(&w);
        FD_ZERO(&e);
        FD_SET(s, &w);
        FD_SET(s, &e);
        timeval tv = {static_cast<long>(wait_ms / 1000), static_cast<long>(wait_ms % 1000) * 1000};
        ok = select(0, nullptr, &w, &e, &tv) > 0 && FD_ISSET(s, &w);
        int error = 0, size = sizeof error;
        if (!ok && getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &size) == 0) refused = error == WSAECONNREFUSED;
    } else if (!ok) {
        refused = WSAGetLastError() == WSAECONNREFUSED;
    }
    QueryPerformanceCounter(&t1);
    if (!ok) { closesocket(s); return INVALID_SOCKET; }
    nonblocking = 0;
    ioctlsocket(s, FIONBIO, &nonblocking);
    if (took_ms) *took_ms = static_cast<double>(t1.QuadPart - t0.QuadPart) * 1000.0 / static_cast<double>(freq.QuadPart);
    return s;
}
SOCKET tcp_connect(const std::string& host, int port, unsigned wait_ms, double* took_ms = nullptr, bool* refused = nullptr) {
    bool refused_here = false;
    if (!refused) refused = &refused_here;
    *refused = false;
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    const std::string name = host + ":" + std::to_string(port);
    const auto lookup = std::make_shared<Lookup>();
    std::thread([lookup, host, port] {
        addrinfo hints = {}, *res = nullptr;
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        const bool ok = getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &res) == 0 && res;
        std::lock_guard<std::mutex> lock(lookup->lock);
        if (ok) std::memcpy(&lookup->to, res->ai_addr, (std::min)(static_cast<size_t>(res->ai_addrlen), sizeof lookup->to));
        if (res) freeaddrinfo(res);
        lookup->ok = ok;
        lookup->done = true;
        lookup->changed.notify_all();
    }).detach();
    const DWORD start = GetTickCount();
    const auto looked_up = [&](sockaddr_in& to) {   // within what is left of wait_ms
        const DWORD spent = GetTickCount() - start;
        std::unique_lock<std::mutex> lock(lookup->lock);
        lookup->changed.wait_for(lock, std::chrono::milliseconds(spent < wait_ms ? wait_ms - spent : 0), [&] { return lookup->done; });
        if (lookup->done && lookup->ok) to = lookup->to;
        return lookup->done && lookup->ok;
    };
    sockaddr_in kept = {}, to = {};
    bool have = false;
    {
        std::lock_guard<std::mutex> lock(g_resolved_lock);
        const auto it = g_resolved.find(name);
        if (it != g_resolved.end()) { kept = it->second; have = true; }
    }
    SOCKET s = INVALID_SOCKET;
    if (have) {
        to = kept;
        s = connect_within(kept, wait_ms, took_ms, *refused);
        if (s == INVALID_SOCKET) {
            if (!looked_up(to)) { *refused = false; return INVALID_SOCKET; }
            if (to.sin_addr.s_addr == kept.sin_addr.s_addr) return INVALID_SOCKET;
            s = connect_within(to, wait_ms, took_ms, *refused);   // the name has another address now
        }
    } else {
        if (!looked_up(to)) return INVALID_SOCKET;
        s = connect_within(to, wait_ms, took_ms, *refused);
    }
    if (s != INVALID_SOCKET) {
        std::lock_guard<std::mutex> lock(g_resolved_lock);
        g_resolved[name] = to;
    }
    return s;
}

// The WebSocket of a relay, passed to and from a local socket by two threads (relay_socket). The handles are closed
// when both threads have ended: the one that sends ends when the game closes its socket, and then closes the
// WebSocket, which ends the one that receives.
struct Bridge {
    HINTERNET session = nullptr, connection = nullptr, socket = nullptr;
    SOCKET local = INVALID_SOCKET;
    ~Bridge() {
        if (socket) WinHttpCloseHandle(socket);
        if (connection) WinHttpCloseHandle(connection);
        if (session) WinHttpCloseHandle(session);
        if (local != INVALID_SOCKET) closesocket(local);
    }
};
void bridge_up(std::shared_ptr<Bridge> b) {   // the game's bytes, each chunk a binary message
    char buffer[16384];
    for (;;) {
        const int n = recv(b->local, buffer, sizeof buffer, 0);
        if (n <= 0) break;
        if (WinHttpWebSocketSend(b->socket, WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE, buffer, static_cast<DWORD>(n)) != NO_ERROR) break;
    }
    shutdown(b->local, SD_BOTH);
    WinHttpWebSocketClose(b->socket, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, nullptr, 0);   // the receiving thread's call ends
}
void bridge_down(std::shared_ptr<Bridge> b) {   // the relay's messages, as bytes
    char buffer[16384];
    for (;;) {
        DWORD read = 0;
        WINHTTP_WEB_SOCKET_BUFFER_TYPE type = WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE;
        if (WinHttpWebSocketReceive(b->socket, buffer, sizeof buffer, &read, &type) != NO_ERROR) break;
        if (type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) break;
        DWORD sent = 0;
        while (sent < read) {
            const int k = send(b->local, buffer + sent, static_cast<int>(read - sent), 0);
            if (k <= 0) break;
            sent += static_cast<DWORD>(k);
        }
        if (sent < read) break;
    }
    shutdown(b->local, SD_BOTH);   // the game's read ends; the sending thread's too
}

// Two connected sockets of this machine alone (127.0.0.1); false: none.
bool socket_pair(SOCKET& a, SOCKET& b) {
    a = b = INVALID_SOCKET;
    const SOCKET ls = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in at = {}, mine = {}, theirs = {};
    at.sin_family = AF_INET;
    at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int n = sizeof at;
    bool ok = ls != INVALID_SOCKET && bind(ls, reinterpret_cast<sockaddr*>(&at), sizeof at) == 0 && listen(ls, 1) == 0 &&
              getsockname(ls, reinterpret_cast<sockaddr*>(&at), &n) == 0;
    if (ok) {
        a = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        ok = connect(a, reinterpret_cast<sockaddr*>(&at), sizeof at) == 0;
    }
    if (ok) {
        n = sizeof theirs;
        b = accept(ls, reinterpret_cast<sockaddr*>(&theirs), &n);
        n = sizeof mine;
        // the one accepted is ours and no other program's that connected in that moment
        ok = b != INVALID_SOCKET && getsockname(a, reinterpret_cast<sockaddr*>(&mine), &n) == 0 && mine.sin_port == theirs.sin_port &&
             theirs.sin_addr.s_addr == htonl(INADDR_LOOPBACK);
    }
    if (ls != INVALID_SOCKET) closesocket(ls);
    if (!ok) {
        if (a != INVALID_SOCKET) closesocket(a);
        if (b != INVALID_SOCKET) closesocket(b);
        a = b = INVALID_SOCKET;
        return false;
    }
    BOOL nodelay = TRUE;
    setsockopt(a, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof nodelay);
    setsockopt(b, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof nodelay);
    return true;
}

}   // namespace

bool valid_relay(const std::string& relay) {
    Address a;
    return crack(relay, a);
}

std::string relay_url(const std::string& written) {
    std::string r = written;
    if (r.find("://") == std::string::npos) {
        if (r.compare(0, 4, "tcp:") == 0) r = r.substr(4);   // as the `wormhole` tool writes it
        r = "tcp://" + r;
    }
    return valid_relay(r) ? r : "";
}

std::vector<Server> server_list() {
    std::vector<Server> list;
    // the key agreement does not need the server's TLS (the server itself is not trusted with anything), but
    // without it everyone on the way reads the nameplate and who meets whom, and can end or hold up a meeting
    auto take = [&list](const std::string& name, const std::string& mailbox, const std::string& relay_written, const char* from) {
        const std::string relay = relay_url(relay_written);
        if (!plain(name, MAX_NAME) || !valid_mailbox(mailbox) || relay.empty()) {
            patch::log("wormhole: a server of %s is left out - it needs a \"name\" (1 to %u printable ASCII characters), a \"mailbox\" "
                       "(ws:// or wss://) and a \"relay\" (tcp://host:port, ws:// or wss://)", from, static_cast<unsigned>(MAX_NAME));
            return;
        }
        if (mailbox.compare(0, 5, "ws://") == 0)
            patch::log("wormhole: warning - the meeting server %s is reached without TLS (ws://): the match stays encrypted, but anyone "
                       "on the way sees the meeting and can disturb it; wss:// is the safe one", mailbox.c_str());
        list.push_back({name, mailbox, relay});
    };
    // LOCOFIX_WORMHOLE_MAILBOX and _RELAY (tests): the one server there is
    char mailbox[256] = {}, relay[256] = {};
    if (GetEnvironmentVariableA("LOCOFIX_WORMHOLE_MAILBOX", mailbox, sizeof mailbox) && mailbox[0] &&
        GetEnvironmentVariableA("LOCOFIX_WORMHOLE_RELAY", relay, sizeof relay) && relay[0])
        take("Test", mailbox, relay, "LOCOFIX_WORMHOLE_MAILBOX");
    if (list.empty()) {
        const std::string data = read_file(patch::game_folder() + "OpenLocoland.json", 16 << 20);
        mod_json::Value root;
        std::string why;
        if (!data.empty() && mod_json::read(data, "OpenLocoland.json", root, why))
            if (const mod_json::Value* servers = member(root, "wormholeServers", mod_json::Value::Array))
                for (const mod_json::Value& v : servers->items) {
                    if (list.size() >= MAX_SERVERS) break;
                    take(text_of(v, "name"), text_of(v, "mailbox"), text_of(v, "relay"), "OpenLocoland.json's \"wormholeServers\"");
                }
    }
    if (list.empty()) list.assign(std::begin(DEFAULT_SERVERS), std::end(DEFAULT_SERVERS));
    return list;
}

int ping_ms(const std::string& url, unsigned wait_ms) {
    Address a;
    if (!crack(url, a)) return -1;
    double best = -1;
    for (int i = 0; i < 2; ++i) {
        double took = 0;
        const SOCKET s = tcp_connect(a.host, a.port, wait_ms, &took);
        if (s == INVALID_SOCKET) break;
        closesocket(s);
        if (best < 0 || took < best) best = took;
    }
    return best < 0 ? -1 : static_cast<int>(best + 0.5) > 0 ? static_cast<int>(best + 0.5) : 1;
}

uintptr_t relay_socket(const std::string& relay, unsigned wait_ms, std::string& why, bool* reached) {
    bool reached_here = true;
    if (!reached) reached = &reached_here;
    *reached = true;
    Address a;
    if (!crack(relay, a)) { why = "the relay's address is not one"; return static_cast<uintptr_t>(INVALID_SOCKET); }
    if (a.scheme == "tcp") {
        bool refused = false;
        const SOCKET s = tcp_connect(a.host, a.port, wait_ms, nullptr, &refused);
        if (s == INVALID_SOCKET) { why = refused ? "the relay refused the connection" : "the relay did not answer"; *reached = refused; }
        return static_cast<uintptr_t>(s);
    }
    auto b = std::make_shared<Bridge>();
    const std::wstring agent = L"OpenLocoland/" + widen(LOCOFIX_VERSION), host = widen(a.host), path = widen(a.path.empty() ? "/" : a.path);
    b->session = WinHttpOpen(agent.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!b->session) b->session = WinHttpOpen(agent.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!b->session) { why = last_error("WinHttpOpen"); return static_cast<uintptr_t>(INVALID_SOCKET); }
    // the connection and the relay's answer within wait_ms; no time on a receive after it - a match has its own
    WinHttpSetTimeouts(b->session, static_cast<int>(wait_ms), static_cast<int>(wait_ms), static_cast<int>(wait_ms), 0);
    b->connection = WinHttpConnect(b->session, host.c_str(), static_cast<INTERNET_PORT>(a.port), 0);
    if (!b->connection) { why = last_error("WinHttpConnect"); return static_cast<uintptr_t>(INVALID_SOCKET); }
    const HINTERNET request = WinHttpOpenRequest(b->connection, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                 a.scheme == "wss" ? WINHTTP_FLAG_SECURE : 0);
    if (!request) { why = last_error("WinHttpOpenRequest"); return static_cast<uintptr_t>(INVALID_SOCKET); }
    DWORD answer_ms = wait_ms, status = 0, size = sizeof status;
    WinHttpSetOption(request, WINHTTP_OPTION_RECEIVE_RESPONSE_TIMEOUT, &answer_ms, sizeof answer_ms);
    if (!WinHttpSetOption(request, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0) ||
        !WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request, nullptr)) {
        const DWORD error = GetLastError();   // no name, no connection, no answer in time: the relay was not reached
        *reached = !(error == ERROR_WINHTTP_NAME_NOT_RESOLVED || error == ERROR_WINHTTP_CANNOT_CONNECT || error == ERROR_WINHTTP_TIMEOUT);
        SetLastError(error);
        why = last_error("the relay did not answer");
    } else if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size,
                                    WINHTTP_NO_HEADER_INDEX) || status != 101) {
        why = "the relay answered " + std::to_string(status) + ", not as a WebSocket";
    } else {
        b->socket = WinHttpWebSocketCompleteUpgrade(request, 0);
        if (!b->socket) why = last_error("WinHttpWebSocketCompleteUpgrade");
    }
    WinHttpCloseHandle(request);
    if (!b->socket) return static_cast<uintptr_t>(INVALID_SOCKET);
    SOCKET mine = INVALID_SOCKET;
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    if (!socket_pair(mine, b->local)) { why = "no local connection for the relay's WebSocket"; return static_cast<uintptr_t>(INVALID_SOCKET); }
    std::thread(bridge_up, b).detach();
    std::thread(bridge_down, b).detach();
    return static_cast<uintptr_t>(mine);
}

struct Meeting::Impl {
    std::shared_ptr<Conn> conn;
    std::atomic<bool> cancelled{false};
    Why why = NONE;
    std::string said;
    std::string side, their_side, nameplate, mailbox;
    bool claimed = false, opened = false, have_key = false;
    uint8_t key[32] = {};
    std::map<std::string, std::string> theirs;   // the other side's messages: phase -> body (hex)
    unsigned pings = 0;
    std::string url;                               // the server's, for rejoin()
    std::map<std::string, std::string> mine;       // our messages: phase -> body (hex), sent again after rejoin()
    std::set<std::string> echoed;                  // those of them the server has sent back: it has them
    bool leaving = false;   // leave(): its last commands go out, and their answers are waited for, cancelled or not

    ~Impl() {
        if (conn) conn->close();
        SecureZeroMemory(key, sizeof key);
    }
    bool fail(Why w, const std::string& text) {
        why = cancelled ? CANCELLED : w;
        said = text;
        return false;
    }
    bool send_json(const std::string& json) {
        HINTERNET socket;
        {
            std::lock_guard<std::mutex> l(conn->mu);
            socket = conn->socket;
        }
        if (!socket) return fail(LOST, "no connection");
        const DWORD error = WinHttpWebSocketSend(socket, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, const_cast<char*>(json.data()),
                                                 static_cast<DWORD>(json.size()));
        if (error != NO_ERROR) return fail(LOST, "the connection ended (error " + std::to_string(error) + ")");
        return true;
    }
    bool command(const std::string& type, const std::string& fields = "") {
        return send_json("{\"type\": " + json_string(type) + (fields.empty() ? "" : ", " + fields) + "}");
    }

    // The next event within ms (0: no limit); false with why set: cancelled, the connection gone, the time up (NOBODY).
    bool next(Event& e, const lan_auth::Deadline* by) {
        std::unique_lock<std::mutex> l(conn->mu);
        for (;;) {
            if (cancelled && !leaving) return fail(CANCELLED, "");
            if (!conn->events.empty()) break;
            if (by && by->over()) return fail(NOBODY, "no answer in time");
            conn->cv.wait_for(l, std::chrono::milliseconds(100));
        }
        e = std::move(conn->events.front());
        conn->events.pop_front();
        return true;
    }
    // Waits for the server's message of `type` (into out); the other side's messages met on the way are kept. With
    // phase: for the other side's message of that phase instead. ms 0: until cancel, with pings on the way.
    bool wait(const char* type, const std::string& phase, unsigned ms, mod_json::Value* out) {
        if (!type && theirs.count(phase)) return true;
        const lan_auth::Deadline by(ms ? ms : 1);
        DWORD pinged = GetTickCount();
        for (;;) {
            Event e;
            const lan_auth::Deadline tick(1000);
            if (!next(e, ms ? &by : &tick)) {
                if (why != NOBODY || ms) return false;
                why = NONE;   // no limit: only a second went by
                if (GetTickCount() - pinged >= PING_MS) {
                    pinged = GetTickCount();
                    if (!command("ping", "\"ping\": " + std::to_string(++pings)) && !rejoin()) return false;
                }
                continue;
            }
            if (e.kind == Event::CLOSED || e.kind == Event::FAILED) {
                // the long wait (a host for its joiner) outlives a connection: the mailbox is the server's, and keeps
                // what was sent
                if (ms || cancelled || !rejoin(e.text)) return fail(LOST, e.text);
                continue;
            }
            if (e.kind != Event::MESSAGE) continue;
            mod_json::Value m;
            std::string bad;
            if (!mod_json::read(e.text, "message", m, bad) || m.kind != mod_json::Value::Object) return fail(NO_SERVER, "the server sent what is not a message");
            const std::string t = text_of(m, "type");
            if (t == "error") {
                const std::string word = text_of(m, "error");
                return fail(word == "crowded" ? CROWDED : SERVER_SAID, plain(word, 200) ? word : "an error");
            }
            if (t == "message") {
                const std::string from = text_of(m, "side"), ph = text_of(m, "phase"), body = text_of(m, "body");
                // the other side is the first that is not ours (the server lets two into a mailbox); a phase's first
                // message counts, the server may send one twice
                if (from == side && plain(ph, 32)) echoed.insert(ph);
                if (from != side && plain(from, 64) && their_side.empty()) their_side = from;
                // only the phases a meeting has are kept (one who knows the nameplate alone can add as many
                // messages of any phase as the server lets it): the key's three, the application's 0-2
                if (from == their_side && (ph == "sid" || ph == "pake" || ph == "version" || ph == "0" || ph == "1" || ph == "2") &&
                    body.size() <= 2 * MAX_MESSAGE && !theirs.count(ph))
                    theirs[ph] = body;
                if (!type && theirs.count(phase)) return true;
                continue;
            }
            if (type && t == type) {
                if (out) *out = m;
                return true;
            }
        }
    }
    // A connection to the server, up to `bind`: its welcome, the permission it asks for.
    bool enter() {
        conn = std::make_shared<Conn>();
        std::thread(reader, conn, url).detach();
        const lan_auth::Deadline by(CONNECT_MS);
        Event e;
        if (!next(e, &by)) return fail(NO_SERVER, "the server did not answer");
        if (e.kind != Event::OPEN) return fail(NO_SERVER, e.text);
        mod_json::Value m;
        if (!wait("welcome", "", CONNECT_MS, &m)) {
            if (why == NOBODY || why == LOST) why = NO_SERVER;
            return false;
        }
        const mod_json::Value* w = member(m, "welcome", mod_json::Value::Object);
        if (!w) return fail(NO_SERVER, "the server's welcome is not one");
        const std::string error = text_of(*w, "error");
        if (!error.empty()) return fail(SERVER_SAID, plain(error, 300) ? error : "an error");
        if (const mod_json::Value* perm = member(*w, "permission-required", mod_json::Value::Object)) {
            if (!perm->has("none")) {
                const mod_json::Value* hc = member(*perm, "hashcash", mod_json::Value::Object);
                const mod_json::Value* bits_v = hc ? member(*hc, "bits", mod_json::Value::Number) : nullptr;
                const std::string resource = hc ? text_of(*hc, "resource") : "";
                unsigned bits = 0;
                bool number = bits_v && !bits_v->text.empty() && bits_v->text.size() <= 3;
                if (number)
                    for (const char ch : bits_v->text) {
                        if (ch < '0' || ch > '9') { number = false; break; }
                        bits = bits * 10 + static_cast<unsigned>(ch - '0');
                    }
                if (!number || !hashcash::askable(bits, resource))
                    return fail(PERMISSION, hc ? "a Hashcash stamp this game cannot make (more than " + std::to_string(hashcash::MAX_BITS) + " bits, or its resource)"
                                                 : "no permission method this game knows");
                SYSTEMTIME now;
                GetSystemTime(&now);
                char date[8];
                std::snprintf(date, sizeof date, "%02u%02u%02u", static_cast<unsigned>(now.wYear % 100), static_cast<unsigned>(now.wMonth), static_cast<unsigned>(now.wDay));
                uint8_t random[hashcash::RANDOM];
                if (!lan_auth::random(random, sizeof random)) return fail(NO_SERVER, "no random numbers from the system");
                patch::log("wormhole: the server asks for a Hashcash stamp of %u bits", bits);
                const DWORD t = GetTickCount();
                const std::string stamp = hashcash::mint(bits, resource, date, hashcash::random_part(random), &cancelled);
                if (stamp.empty()) return fail(CANCELLED, "");
                patch::log("wormhole: the stamp took %lu ms", GetTickCount() - t);
                if (!command("submit-permissions", "\"method\": \"hashcash\", \"stamp\": " + json_string(stamp))) return false;
            }
        }
        return command("bind", "\"appid\": " + json_string(wormhole_key::APPID) + ", \"side\": " + json_string(side));
    }
    // The connection ended while the meeting waits: a new one, the same side bound, the nameplate claimed and the
    // mailbox opened again (the server then sends the mailbox's messages again; a phase's first counts), and our
    // messages it has not sent back added again. Five tries, 3 s apart.
    bool rejoin(const std::string& ended = "") {
        const Why was = why;
        const std::string was_said = said.empty() ? ended : said;
        patch::log("wormhole: the connection to the server ended (%s) - connecting again", was_said.c_str());
        for (int tries = 0; tries < 5 && !cancelled; ++tries) {
            if (tries)
                for (int i = 0; i < 30 && !cancelled; ++i) Sleep(100);
            conn->close();
            mod_json::Value m;
            if (!enter()) {
                if (why == SERVER_SAID || why == PERMISSION) return false;
                continue;
            }
            if (claimed && (!command("claim", "\"nameplate\": " + json_string(nameplate)) || !wait("claimed", "", ANSWER_MS, &m))) continue;
            if (opened && !command("open", "\"mailbox\": " + json_string(mailbox))) continue;
            bool sent = true;
            for (const auto& it : mine)
                if (!echoed.count(it.first)) sent = sent && command("add", "\"phase\": " + json_string(it.first) + ", \"body\": " + json_string(it.second));
            if (!sent) continue;
            why = NONE;
            said.clear();
            return true;
        }
        if (cancelled) return fail(CANCELLED, "");
        why = was == NONE ? LOST : was;
        said = was_said;
        return false;
    }
    std::string random_hex(size_t n) {
        std::string b(n, '\0');
        if (!lan_auth::random(reinterpret_cast<uint8_t*>(&b[0]), n)) return "";
        return wormhole_key::hex(b);
    }
    bool add(const std::string& phase, const std::string& body_hex) {
        mine[phase] = body_hex;
        return command("add", "\"phase\": " + json_string(phase) + ", \"body\": " + json_string(body_hex));
    }
    bool add_sealed(const std::string& phase, const std::string& message) {
        uint8_t nonce[secretbox::NONCE];
        if (!lan_auth::random(nonce, sizeof nonce)) return fail(NO_SERVER, "no random numbers from the system");
        return add(phase, wormhole_key::seal(key, side, phase, message, nonce));
    }
    // The other side's message of a phase, opened (its key is of the phase and of the side that sealed it);
    // WRONG_CODE when it does not open.
    bool open_theirs(const std::string& phase, std::string& out) {
        const auto it = theirs.find(phase);
        if (it == theirs.end()) return fail(NOBODY, "no message");
        if (!wormhole_key::open(key, their_side, phase, it->second, out)) return fail(WRONG_CODE, "the other side's message does not open");
        return true;
    }
};

Meeting::Meeting() : p_(new Impl) {}
Meeting::~Meeting() = default;
Why Meeting::why() const { return p_->why; }
const std::string& Meeting::said() const { return p_->said; }

void Meeting::cancel() {
    p_->cancelled = true;
    if (p_->conn) {
        std::lock_guard<std::mutex> l(p_->conn->mu);
        p_->conn->cv.notify_all();
    }
}

bool Meeting::connect(const std::string& url) {
    Impl& p = *p_;
    p.side = p.random_hex(8);
    if (p.side.empty()) return p.fail(NO_SERVER, "no random numbers from the system");
    p.url = url;
    return p.enter();
}

bool Meeting::allocate(std::string& nameplate) {
    Impl& p = *p_;
    mod_json::Value m;
    if (!p.command("allocate") || !p.wait("allocated", "", ANSWER_MS, &m)) return false;
    nameplate = text_of(m, "nameplate");
    if (!wormhole_key::digits(nameplate) || nameplate.size() > wormhole_key::MAX_NAMEPLATE) return p.fail(NO_SERVER, "the server's nameplate is not one");
    return true;
}

bool Meeting::claim(const std::string& nameplate) {
    Impl& p = *p_;
    mod_json::Value m;
    if (!p.command("claim", "\"nameplate\": " + json_string(nameplate)) || !p.wait("claimed", "", ANSWER_MS, &m)) return false;
    p.nameplate = nameplate;
    p.claimed = true;
    p.mailbox = text_of(m, "mailbox");
    if (!plain(p.mailbox, 64)) return p.fail(NO_SERVER, "the server's mailbox is not one");
    if (!p.command("open", "\"mailbox\": " + json_string(p.mailbox))) return false;
    p.opened = true;
    return true;
}

bool Meeting::agree(const std::string& code, const std::string& game, unsigned wait_ms, std::string& their_game) {
    Impl& p = *p_;
    cpace::Side pake;
    uint8_t random[cpace::RANDOM], mine[cpace::MESSAGE], nonce[cpace::NONCE];
    if (!lan_auth::random(random, sizeof random) || !lan_auth::random(nonce, sizeof nonce)) return p.fail(NO_SERVER, "no random numbers from the system");
    std::string json, element, their_nonce, bad;
    mod_json::Value v;
    // The session's id first: a nonce each, in the clear - the key agreement's generator is of it, so what one who
    // kept this meeting may one day compute against it is of no use against another (cpace.h).
    if (!p.add("sid", wormhole_key::hex("{\"sid_v1\": \"" + sha256::hex(nonce, sizeof nonce) + "\"}"))) return false;
    if (!p.wait(nullptr, "sid", wait_ms, nullptr)) return false;
    // the other side is there: from now on its messages come at once
    const std::string my_nonce = lan_auth::bytes(nonce, sizeof nonce);
    // the two messages read before the other side has proved it knows the code: no longer than they have to be
    if (p.theirs["sid"].size() > MAX_PAKE || !wormhole_key::unhex(p.theirs["sid"], json) || !mod_json::read(json, "sid", v, bad) ||
        !wormhole_key::unhex(text_of(v, "sid_v1"), their_nonce) || their_nonce.size() != cpace::NONCE || their_nonce == my_nonce)
        return p.fail(NOT_GAME, "the other side's first message is not a session's id");
    pake.start(code, wormhole_key::APPID, cpace::ordered_sid(my_nonce, their_nonce), random, mine);
    SecureZeroMemory(random, sizeof random);
    const std::string mine_json = "{\"cpace_v1\": \"" + sha256::hex(mine, sizeof mine) + "\"}";
    if (!p.add("pake", wormhole_key::hex(mine_json))) return false;
    if (!p.wait(nullptr, "pake", ANSWER_MS, nullptr)) return false;
    v = mod_json::Value();
    if (p.theirs["pake"].size() > MAX_PAKE || !wormhole_key::unhex(p.theirs["pake"], json) || !mod_json::read(json, "pake", v, bad) || !wormhole_key::unhex(text_of(v, "cpace_v1"), element) ||
        !pake.finish(reinterpret_cast<const uint8_t*>(element.data()), element.size(), p.key))
        return p.fail(NOT_GAME, "the other side's second message is not a key agreement's");
    p.have_key = true;
    if (!p.add_sealed("version", "{\"app_versions\": {\"ol\": 1, \"game\": " + json_string(game) + "}}")) return false;
    if (!p.wait(nullptr, "version", ANSWER_MS, nullptr)) return false;
    std::string versions;
    if (!p.open_theirs("version", versions)) return false;
    mod_json::Value root;
    const mod_json::Value* app = mod_json::read(versions, "version", root, bad) ? member(root, "app_versions", mod_json::Value::Object) : nullptr;
    const mod_json::Value* ol = app ? member(*app, "ol", mod_json::Value::Number) : nullptr;
    if (!ol || ol->text != "1") return p.fail(NOT_GAME, "the other side is not an OpenLocoland game of this protocol");
    their_game = text_of(*app, "game");
    if (!plain(their_game, 200)) return p.fail(NOT_GAME, "the other side's version is not one");
    return true;
}

bool Meeting::send(const std::string& line, int phase) {
    Impl& p = *p_;
    if (phase < 0 || phase > 2) return p.fail(NOT_GAME, "not a phase");
    if (!p.have_key || !plain(line, phase ? MAX_LIST : MAX_LINE)) return p.fail(NOT_GAME, "not a line");
    return p.add_sealed(std::to_string(phase), line);
}

bool Meeting::receive(std::string& line, unsigned wait_ms, int phase) {
    Impl& p = *p_;
    if (!p.have_key) return p.fail(NOT_GAME, "no key");
    if (phase < 0 || phase > 2) return p.fail(NOT_GAME, "not a phase");
    const std::string ph = std::to_string(phase);
    if (!p.wait(nullptr, ph, wait_ms, nullptr)) return false;
    if (!p.open_theirs(ph, line)) return false;
    if (!plain(line, phase ? MAX_LIST : MAX_LINE)) return p.fail(NOT_GAME, "the other side's line is not one");
    return true;
}

void Meeting::subkey(const std::string& purpose, uint8_t out[32]) { wormhole_key::subkey(p_->key, purpose, out, 32); }

void Meeting::leave(bool happy) {
    Impl& p = *p_;
    if (!p.conn) return;
    const Why why = p.why;
    const std::string said = p.said;
    p.leaving = true;
    bool open;
    {
        std::lock_guard<std::mutex> l(p.conn->mu);
        open = p.conn->socket != nullptr;
    }
    if (open && why != LOST && why != NO_SERVER) {
        // the server's answers are waited for briefly, so that it has both before the connection goes
        if (p.claimed && p.command("release", "\"nameplate\": " + json_string(p.nameplate))) p.wait("released", "", 2000, nullptr);
        if (p.opened && p.command("close", "\"mailbox\": " + json_string(p.mailbox) + ", \"mood\": " + json_string(happy ? "happy" : why == WRONG_CODE ? "scary" : why == NOBODY || why == CANCELLED ? "lonely" : "errory")))
            p.wait("closed", "", 2000, nullptr);
    }
    p.claimed = p.opened = false;
    p.conn->close();
    p.why = why;
    p.said = said;
}

}   // namespace wormhole
