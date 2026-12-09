# YouGame provider for Melee Wii — progress

## Facts (verified by reading code)
- MU YouGame 1v1 = Slippi netplay (ENet) over own UDP when any seat is `links:false`
  (`yougame_transport.h seat_without_links`, `yougame_link.cpp` ~6230-6800). Wii already speaks Slippi netplay.
- MU compat key for vanilla Source: `mu-any-p2` (computed by MU's own `compatibility_key`, yg_mu_check).
- Ticket: `POST /api/multiplayer/ticket` {slug,native_build,player_id,name,anonymous:false,queue,links_flag:1,
  players:2,mode:singles,lobby{version:1,minPlayers:2,maxLocalPlayers:1,compatibility},direct?,copy_version}.
- Queue `wss://<url>/match?ticket=&accept=1`: `proposal{id}` → `{type:accept,proposal}` → `go|matched{room,ticket?}`.
- Room `/room/<code>?ticket=`: welcome/join/leave rosters; `mu-cand` v2 with lan/ext/token(hex64)/links:false.
- Probe 14 B `YGP2`,type,token **LE u64** (MU memcpy on x86),port. 100 ms, 8 s, 600 ms tail. Seat 0 = decider + match id.
- Auth: OAuth device code + rotating refresh (`/oauth/game-client|device_authorization|token`).

## Done
- `wii/src/slippi/so_yg_msg.{h,c}` pure wire code; `so_ygws.{h,c}` session thread (HTTP/1.1+TLS, OAuth,
  build lookup, ticket, queue, room, keepalive, linkReport); `so_yg.{h,c}` network-thread provider (STUN, punch,
  SoMatchResult) — Slippi netplay/rollback/auto delay reused unchanged.
- `so_client.c` provider switch (Slippi path untouched when provider=0); config keys; `so_wii` provider + DOL path;
  launcher item "YouGame Online" (no Slippi account needed), `provider` persisted.
- Tests (`wii/tests/host/yg_run.sh`): msg tests x86+PPC BE; MU parsers accept Wii bytes and vice versa;
  two BE Wii clients matched via MU fake site + OAuth fixture, punched UDP path verified.
- libogc-header syntax check: all touched files compile clean (pre-existing env errors unchanged).

## Blockers / not done
- No devkitPPC + no user main.dol here → melee.dol not linked; no hardware run (FPS, rollback, desync, ping/jitter/loss).
- yougame.co unreachable here → no real matchmaking. Real site must list the Wii boot.dol SHA-256 as a build
  of `melee-unlocked` (owner action). TLS roots for yougame.co/rooms host unverified (so_tls_ta.c).
- Room relay (`mu-relay-ok` + `mu.relay` frames) not implemented: strict-NAT pairs fail cleanly.
- Direct over YouGame (`direct` code) implemented, untested. Ranked/Teams/federated deferred.
- Launcher with 8 rows uses compact layout; not seen on a TV.
