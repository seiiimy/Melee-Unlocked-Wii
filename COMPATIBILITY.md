# Melee Wii + YouGame: compatibility report

Audit of 2026-12-09 against `docs/IMPLEMENTATION_PLAN.md`. Evidence kinds, never mixed up:
**host** (mock tests on a PC: `wii/tests/host`, the server is `yg_fixture.py`, never YouGame),
**Dolphin** (the Wii build in Dolphin 2609b on the developer's PC), **live** (YouGame's or Slippi's real
servers), **Wii** (a real console). No live match and no real-Wii test has been done yet.

## Pinned versions
| What | Version |
|---|---|
| Baseline | wize-logic/melee-wii 1.1.1, commit `7ec27bebc` |
| Toolchain | devkitPPC (GCC 16.2, image `devkitpro/devkitppc:latest`, 2026-12-09) + libogc **3.1.0** (catnip) |
| Melee Unlocked (reference) | Hero88go/melee-unlocked `290e96a` (2026-12-08); compatibility key `mu-any-p2` |
| YouGame reference | yougame-co/yougame-native `v0.1.2` (`a3d9215`), MIT; yougame-co/melee-unlocked-public build 122.46 |

## Status by phase
| Phase | Status | Evidence |
|---|---|---|
| 0 Baseline builds | Builds on Windows 10 + WSL (`wii/tools/pc-build`), boots, launcher and menus work | Dolphin |
| 1 Slippi kept | Slippi path untouched when Slippi is chosen (provider 0); Ranked stays locked | code review; no live Slippi match yet |
| 2 YouGame networking | Sign-in by link code, ticket, queue, room, STUN, UDP punch, relay, reconnect (`so_ygws.c`, `so_yg.c`) | host (x86 + big-endian qemu); **live**: yougame.co answered with a sign-in code from Dolphin |
| 3 YouGame Unranked | Implemented; plays through Slippi's netplay | host only. **Blocked**: YouGame does not recognise the Wii build yet |
| 4 Unified Unranked | Z between pages; Unranked's slider YouGame / **Both** / Slippi. Both: `so_dual.c` takes turns on the one UDP socket (Slippi's STUN, YouGame's STUN, both queues), the first match wins and the other search is stopped (YouGame's pairing stops Slippi before its punch) | host (`yg_provider_test`, `yg_dual_test`, x86 + big-endian); slider (all three values) and pages in Dolphin; **a Both search not run yet** (needs a real Slippi account) |
| 5 YouGame Ranked | Not implemented; scoped below | — |
| 6 Wii optimisation | Upstream optimisations kept; nothing profiled for YouGame yet | — |
| 7 UI | One "Online Play" entry; YouGame / Slippi pages with Melee Unlocked's labels; account and connection lines in the launcher | Dolphin |
| 8 Testing | Host suite: messages, e2e, direct, relay, reconnect, provider switch | host |
| 9 Packaging | SD zip from `make_release.py` (`out/melee-wii-v1.1.1.zip`) | Dolphin |

## Blockers (outside this repo)
1. ~~YouGame must register the Wii build~~ (12-10, Hero88go): not needed. The site stands Melee Unlocked's live
   build in for a copy it names no build for when asked with a version and a system it has (`by: "listing"`,
   as yougame-native's host.cpp does); the Wii asks so (`yougame_system`, default `linux-x64`). Live on
   yougame.co: the stand-in, guest tickets, the queue, the room, the punch and the room relay between two Wii
   clients (the client code built natively).
2. Room keys: Melee Unlocked's releases are Squad Strike builds, whose keys end in `-sq`; the Wii's were the
   plain keys, so it met only other Wiis. Fixed (`mu-any-p2-sq`, `mu-any-p2-rb58b00f4-sq`), checked against
   Melee Unlocked's own key code. A real Melee Unlocked game and the Wii client met in one pool on the test
   site and agreed on the room relay.
3. A whole Wii game in Dolphin against Melee Unlocked is not proven: on an invisible desktop (no test window on
   screen) Dolphin 2609b stops presenting and the game stalls after its memory card writes; needs a visible
   Dolphin or a Wii.

## Findings that shape the next work
- `yougame-native/online` (`yougame_online`, MIT) is YouGame's own client for games started **without the app**
  (Windows, macOS, Linux): sign-in, `playerSeat` (session delegation signed with a per-account key, monocypher),
  `mpTicket` with `{"players":2,"mode":"ranked"|"unranked","ranked":true|false,"lobby":...}`, rooms and
  `matchReceipt`. It is the reference for the Wii's no-app path; the Wii cannot load it (C++, libcurl, libjuice,
  desktop credential stores), so the Wii keeps its own C client and follows its requests.
- Melee Unlocked's **Ranked v1** (`port/runtime/hle/yougame_ranked.h`, GPL-2.0-or-later, 883 lines): one best-of-3 set
  per room on Unranked's screens; each game's result is settled by the room and the set decided from what both
  players receive alike; leave and reconnect rules from `rooms/game-lobby.ts` (15 s grace); rank and rating
  (`placed`, `rating`, `division`, `tier`) come from the server. Nothing in it is computed or reported by the
  client alone.

## Ranked on the Wii: what it takes
1. Sign-in kept on the SD card (the link code flow exists); `ranked_signed_out` / `ranked_off` answers shown.
2. `mpTicket` with `mode:"ranked", ranked:true` (one field; refused today on purpose).
3. A C port of the set logic of `yougame_ranked.h` (room messages, game settle, set end, void and leave rules),
   with host tests against a fixture built from Melee Unlocked's own test cases.
4. Each game's end and winner from the Wii's netplay (the Slippi codeset's match-end report), sent to the room
   exactly as Melee Unlocked does.
5. Rank display on the Online Play screen; staging-only switch (`yougame_site`) until YouGame approves.
Not to be started before Unranked has played real matches (Phase 3), as the plan orders.
