// A meeting of two games on a magic-wormhole Mailbox server (wormhole.cpp):
// what lan.cpp's INTERNET hosting and joining are made of.
#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace wormhole {

// The servers of a match through the internet: the defaults, or OpenLocoland.json's "wormholeMailbox" (a wss:// or
// ws:// address) and "wormholeRelay" (host:port) in the game's folder.
struct Servers {
    std::string mailbox, relay;
};
Servers servers();
// "host:port" of a Transit Relay, as SETTINGS carries it and --mp-relay-host / --mp-relay-join take it.
bool valid_relay(const std::string& relay);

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
    // The key from the code (SPAKE2) and the first encrypted message each way. wait_ms: how long the other side's
    // first message may take (0: until cancel()). their_game: the other side's version of the game.
    bool agree(const std::string& code, const std::string& game, unsigned wait_ms, std::string& their_game);
    bool send(const std::string& line);                       // the application's message, one each way (phase 0)
    bool receive(std::string& line, unsigned wait_ms);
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
