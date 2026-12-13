"""The other side of an INTERNET match's meeting, played by the `wormhole` tool's own library (magic-wormhole): what
the game's wormhole.cpp must agree with.

    python tools/wormhole_peer.py host [--mailbox ws://127.0.0.1:4000/v1] [--game <version>] [--line "SETTINGS ..."]
    python tools/wormhole_peer.py join <code> [--mailbox ...] [--game <version>] [--line READY]

host: takes a nameplate, prints `CODE <code>`, waits for the joiner, sends its line and prints the joiner's.
join: joins the code, prints the host's line and sends its own.
Both print `GAME <the other side's version>`, `LINE <the other side's line>` and `KEY <the match key, hex>`.

Needs `pip install magic-wormhole`. A local server: `pip install magic-wormhole-mailbox-server`, then
`twist wormhole-mailbox --port tcp:4000:interface=127.0.0.1`.
"""
import argparse
import binascii
import sys

from twisted.internet import defer, task

import wormhole

APPID = "github.com/Dysprohol/OpenLocoland/multiplayer"


@defer.inlineCallbacks
def run(reactor, args):
    w = wormhole.create(APPID, args.mailbox, reactor, versions={"ol": 1, "game": args.game})
    if args.role == "host":
        w.allocate_code(2)
        code = yield w.get_code()
        print("CODE", code, flush=True)
    else:
        w.set_code(args.code)
    theirs = yield w.get_versions()
    print("GAME", theirs.get("game"), flush=True)
    if args.role == "host":
        w.send_message(args.line.encode())
        line = yield w.get_message()
    else:
        line = yield w.get_message()
        w.send_message(args.line.encode())
    print("LINE", line.decode(), flush=True)
    print("KEY", binascii.hexlify(w.derive_key("openlocoland/match-key", 32)).decode(), flush=True)
    yield w.close()


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("role", choices=["host", "join"])
    p.add_argument("code", nargs="?")
    p.add_argument("--mailbox", default="ws://127.0.0.1:4000/v1")
    p.add_argument("--game", default="lf-test:exe-test")
    p.add_argument("--line")
    args = p.parse_args()
    if args.role == "join" and not args.code:
        p.error("join needs the code")
    if args.line is None:
        args.line = "SETTINGS 1 10 1000 abc maps\\x relay.example:4001" if args.role == "host" else "READY"
    task.react(run, (args,))


if __name__ == "__main__":
    sys.exit(main())
