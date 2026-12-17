// A meeting of two games on a magic-wormhole Mailbox server (wormhole.cpp):
// what lan.cpp's INTERNET hosting and joining are made of.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace wormhole {

// A game server of a match through the internet: a Mailbox server (where the two games meet under a code) and the
// Transit Relay the match then goes through, chosen together under one name - both players must choose the same.
//   mailbox   ws://host[:port][/path] or wss://...
//   relay     tcp://host:port (the relay's own protocol on a TCP connection), or ws:// / wss:// (the same inside a
//             WebSocket: relay_socket)
struct Server {
    std::string name, mailbox, relay;
};
// The servers the player chooses from, one at least: OpenLocoland.json's "wormholeServers" in the game's folder
// (a list of {"name", "mailbox", "relay"}), or the game's own list when it names none that is valid.
std::vector<Server> server_list();
// A relay's address as SETTINGS carries it and --mp-relay-host / --mp-relay-join take it: tcp://host:port,
// ws://host[:port][/path] or wss://... relay_url: the same from what a file may say ("host:port" and the `wormhole`
// tool's "tcp:host:port" are tcp://host:port); "" when it is not one.
bool valid_relay(const std::string& relay);
std::string relay_url(const std::string& written);
// How long a TCP connection to the address's host and port takes to open, in ms (the shorter of two): a round trip
// to the server. -1: no connection within wait_ms.
int ping_ms(const std::string& url, unsigned wait_ms);
// A connected socket (a SOCKET) to the relay at `relay`: the TCP connection itself, or for ws:// and wss:// one end
// of a local pair whose other end two threads pass to and from the WebSocket (WinHTTP), each chunk a binary
// message - so mp.cpp reads and writes the relay as bytes either way. ~0 (INVALID_SOCKET): none within wait_ms, why
// says what failed.
// reached (when given, and there is no socket): whether the relay's machine was reached at all - false when its name
// was not found or nothing answered the connection (no network on this side, or none on the way), true when it
// answered and refused or answered wrongly. mp.cpp's recovery waits longer before each new try only after the latter.
uintptr_t relay_socket(const std::string& relay, unsigned wait_ms, std::string& why, bool* reached = nullptr);

// Why a step of a meeting failed.
enum Why {
    NONE = 0,
    CANCELLED,     // cancel()
    NO_SERVER,     // no connection to the Mailbox server, or it did not answer as one
    SERVER_SAID,   // the server refused: said() is its word (a welcome's error, an error message)
    PERMISSION,    // the server asks for a permission this game cannot give
    LOST,          // the connection to the server ended
    NOBODY,        // the other side did not come (or went silent) within the time given
    WRONG_CODE,    // the other side's message does not open: not the same code
    NOT_GAME,      // the other side is not an OpenLocoland game (its messages are not ours)
    CROWDED,       // two sides already met under this nameplate
};

class Meeting {
public:
    Meeting();
    ~Meeting();
    Meeting(const Meeting&) = delete;
    Meeting& operator=(const Meeting&) = delete;

    // Each step: false when it failed - why() says how, said() the server's or the system's word for the log.
    // The connection, the server's welcome, its permission (a Hashcash stamp when it asks for one) and `bind`.
    bool connect(const std::string& mailbox_url);
    bool allocate(std::string& nameplate);            // the host: a nameplate of the server's
    bool claim(const std::string& nameplate);         // both: the nameplate's mailbox, opened
    // The key from the code (CPace) and the first encrypted message each way. wait_ms: how long the other side's
    // first message may take (0: until cancel()). their_game: the other side's version of the game.
    bool agree(const std::string& code, const std::string& game, unsigned wait_ms, std::string& their_game);
    // The application's messages, one each way of each phase: 0 a line of at most 512 bytes (lan.cpp's SETTINGS, its
    // answer), 1 and 2 at most MAX_LIST (the files' summary and lists, lan.cpp).
    static constexpr size_t MAX_LIST = 6200;
    bool send(const std::string& line, int phase = 0);
    bool receive(std::string& line, unsigned wait_ms, int phase = 0);
    void subkey(const std::string& purpose, uint8_t out[32]);   // of the agreed key
    void leave(bool happy);    // the nameplate released, the mailbox closed, the connection ended
    void cancel();             // from any thread: ends a step that waits

    Why why() const;
    const std::string& said() const;

private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};

}   // namespace wormhole
