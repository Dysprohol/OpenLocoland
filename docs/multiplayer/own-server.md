Not needed to play: the game comes with public game servers. This is for those who want their own.

# Running your own game server for matches through the internet

A match through the internet (the main menu's **MULTIPLAYER**, **INTERNET**) needs two small programs somewhere
both players can reach: a **Mailbox server**, where the two games meet under the join code, and a **Transit
Relay**, which then passes the match between them. Both are the servers of the
[magic-wormhole](https://github.com/magic-wormhole/magic-wormhole) project, unchanged. The game comes with a list
of public ones; this page is for a group that wants its own - closer to its players (a lower ping), or not
dependent on someone else's machine.

What a server of yours can and cannot do is the same as for any other: it sees the addresses of the players who
connect and how much they send, and it can refuse or end a match. It cannot read or change the match or the chat,
and it never learns the join code - the two games encrypt everything between themselves
([how](../dev/lockstep-design.md), sections 2 and 3). So the players do not have to trust whoever runs it, and you
take on no secrets by running it.

## What you need

- A machine with a public address that both players can reach: the smallest VPS is plenty - the two programs
  are light, and a match sends only the players' orders, not the picture.
- Python 3.9 or newer on it. The steps below are for Linux; the programs run wherever Python and Twisted do.
- Two ports open to the internet - in this page 4000 (the Mailbox server) and 4001 (the relay). Any others will
  do; the players' entry (below) names them.
- For the encrypted address of the Mailbox server (`wss://`, recommended): a host name that points at the machine,
  and a certificate for it.

Choose the machine by where the players are, not by how much traffic it may carry. By its design a match uses
very little: each game runs the whole simulation itself, and only the players' orders and a short check of the
state go over the network - never the picture or the units' positions - so the cheapest plan's traffic is far more
than enough. What matters is the ping. Every order goes player - relay - player, and a high ping makes the game
answer late and feel sluggish for both players. The best place for the server is the players' own country, or at
least their continent, on a fast connection. The Mailbox server is only used for the few seconds of the meeting
and may be anywhere.

## 1. Install the two servers

```bash
python3 -m venv ~/wormhole
```

```bash
~/wormhole/bin/pip install magic-wormhole-mailbox-server magic-wormhole-transit-relay
```

(Tried with magic-wormhole-mailbox-server 0.8.0 and magic-wormhole-transit-relay 0.5.0.)

## 2. Start them

The Mailbox server, on port 4000, in a folder of its own (it keeps two small SQLite files there):

```bash
mkdir -p ~/wormhole/mailbox && cd ~/wormhole/mailbox && ~/wormhole/bin/twist wormhole-mailbox --port=tcp:4000 --usage-db=usage.sqlite
```

The Transit Relay, on port 4001:

```bash
mkdir -p ~/wormhole/relay && cd ~/wormhole/relay && ~/wormhole/bin/twist transitrelay --port=tcp:4001
```

Each runs until it is stopped and writes what it does to its terminal. `--help` after the plugin's name lists the
other options (`--blur-usage=` rounds the times and sizes it records).

Open both ports in the machine's firewall and, at a cloud provider, in its network rules.

To keep them running after you log out and across restarts, make each a service. A systemd unit for the Mailbox
server, `/etc/systemd/system/wormhole-mailbox.service` (the relay's is the same with its own folder and command;
put the user and paths of your machine in):

```ini
[Unit]
Description=magic-wormhole Mailbox server
After=network-online.target

[Service]
User=wormhole
WorkingDirectory=/home/wormhole/wormhole/mailbox
ExecStart=/home/wormhole/wormhole/bin/twist wormhole-mailbox --port=tcp:4000 --usage-db=usage.sqlite
Restart=on-failure

[Install]
WantedBy=multi-user.target
```

```bash
sudo systemctl enable --now wormhole-mailbox wormhole-relay
```

## 3. Encrypt the way to the Mailbox server (recommended)

As started above, the Mailbox server is reached as `ws://your.host:4000/v1`, without TLS. The match is just as
safe that way - the game does not rely on the server's TLS for anything - but everyone on the way between a player
and the server then sees who meets whom, and can end or hold up a meeting. The game writes a warning to
`logs\LocoFix.log` for a `ws://` server.

For `wss://`, put a web server that speaks TLS in front and let it pass the WebSocket on. With
[Caddy](https://caddyserver.com), which gets and renews the certificate itself, the whole `Caddyfile` is:

```
mailbox.example.org {
    reverse_proxy 127.0.0.1:4000
}
```

Then start the Mailbox server with `--port=tcp:4000:interface=127.0.0.1`, so that it is reached only through
Caddy, and open port 443 instead of 4000. The players' address is `wss://mailbox.example.org/v1`. nginx or any
other proxy that passes WebSocket connections does the same.

The relay needs no such thing: `tcp://` is the Transit Relay's own protocol, and what goes through it is already
encrypted by the games. What one who listens there can do is keep a match from starting, not read it. (The relay
can also take WebSocket connections - `--websocket=tcp:4002` - for an entry with `ws://` or, behind a TLS proxy,
`wss://`; the game speaks both. Only needed where plain TCP to the relay's port is blocked.)

## 4. What the players do

Each player - the host and the joiner - adds the server to the file `OpenLocoland.json` in the game's
folder (the one with `Locoland.exe`), with any text editor. Setup keeps its record of the install in that
file: leave what is there and add the key `"wormholeServers"` beside it, keeping the file valid JSON (no
comments). An update of the game writes the file anew, so add the entry again after one:

```json
{
  "wormholeServers": [
    { "name": "Our server", "mailbox": "wss://mailbox.example.org/v1", "relay": "tcp://relay.example.org:4001" }
  ]
}
```

- `name` - what the menu shows: 1 to 32 plain characters (no accents).
- `mailbox` - the Mailbox server: `wss://host[:port]/v1`, or `ws://host:4000/v1` for one without TLS. The `/v1`
  at the end belongs to it.
- `relay` - the Transit Relay: `tcp://host:port` (or `ws://` / `wss://` for one started with `--websocket`). An
  IP address works in place of a name here and in a `ws://` mailbox.

Then, in the game: **MULTIPLAYER**, **INTERNET**, choose the server by its name, and **HOST GAME** or **JOIN
GAME** as with any other server (the [guide](../GUIDE.md), "Through the internet").

Things to know:
- **Both players need the same `mailbox` and `relay`**, letter for letter - the simplest is to copy the entry as
  text. Do not send the file itself: it is Setup's record of your install. The joiner's game refuses a host whose relay is not the one of the server the joiner chose ("The host
  chose another game server"). The names may differ.
- The file's list takes the place of the game's own. To keep the public servers in the menu as well, add them to
  the list (their addresses are in `src/LocoFix/wormhole.cpp`, `DEFAULT_SERVERS`). Up to 16 entries are read.
- An entry that is not right is left out and named in `logs\LocoFix.log`; when none is right, the game shows its
  own list. So if your server is not in the menu, look there first.
- Nobody opens a port or changes a router on the players' side: both games only connect out, to the two ports of
  your server.

## 5. Check that it works

- The server's page in the game shows **PING** - the time the relay takes to answer from that computer. `---`
  means the relay's port is not reached: the address in the file, the firewall, or the relay is not running.
- Host a game: a join code must appear within a few seconds. "The meeting server does not answer" means the
  Mailbox server's address or port is wrong or closed; with `wss://`, also a certificate that is not valid for
  that name.
- Join from a second computer (or a second copy of the game on the same one) and play a minute.
- From a shell, without the game: `nc -vz your.host 4000` and `nc -vz your.host 4001` should both connect (443
  in place of 4000 behind a TLS proxy).

## Notes for whoever runs the server

- Anyone who knows the address can use the server - for this game or with the `wormhole` file-transfer tool, whose
  servers these are. There is no password on it. The relay is the part that carries data: if that matters, keep
  the address among your players or limit the port to their addresses in the firewall.
- The servers keep no content of a match - they never have it in a readable form. `--usage-db` keeps the
  project's usage records (times and sizes); leave the option out to keep none, and see the two projects' own
  documentation for what their logs hold.
- A restart of the Mailbox server only breaks meetings under way at that moment (the host presses HOST GAME
  again). A restart of the relay drops the matches going through it; the games then try to connect again for a
  while and go on if the relay is back.
- Keep the two packages up to date (`pip install -U`), as any program that listens on the internet.
