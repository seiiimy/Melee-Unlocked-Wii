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

## Round 2 (research + relay)
- yougame.co/sdk.md confirms: device-code OAuth (+`device_label`, `access_denied`), `direct` = both name each
  other → private room; uploads exist only for Windows/Mac/Linux zips; "GameCube and Wii" there means desktop
  builds reading the player's disc, not consoles. → a Wii DOL can't be listed today: needs YouGame/MU owner.
  The Wii now sends `system=wii-ppc` to by-file (honest; no stand-in claimed).
- TLS: current yougame.co certs from Google Trust Services WE1/WR1 → GTS Root R4/R1, already in so_tls_ta.c
  (older GoDaddy certs seen in June; GoDaddy root not included). Host→issuer mapping unconfirmed.
- Unranked sends `after_match:"stay"` like MU. MU's rules digest is empty outside Ranked → `mu-any-p2` holds.
- Room relay done: `mu-relay-ok` agreement (5 s) + `mu.relay` frames every 16 ms; so_socket relay hook
  (10.255.0.<port>:7777) + inject. Cross-checked with MU's entries_for()/frames(); e2e with probes blocked.
- SO_WS_MESSAGE_MAX 8→16 KiB (MU relay frames up to 12 KiB); +16 KiB heap for Slippi's mm socket too.

## Round 3 (stability)
- Room socket reconnect (15 s, as MU): same ticket, or a fresh one by room code after 4 min (never a new
  search). e2e: relayed match, room cut at 12 s → "back in the room", relay resumes (~0.5 s spike).
- Launcher sub-line tells whether YouGame is signed in (slippi/yougame.json).
- Notification list for YouGame / MU creator saved to memory (user asked to be reminded later).

## Round 4 (for the PC session)
- Direct e2e (both name each other's code) passes; suite = msg x86/BE, MU cross-checks, unranked, direct,
  relay, reconnect (`wii/tests/host/yg_run.sh`).
- Metrics: existing Diagnostics (logs/diag/*.bin) + desync check (so_exi "desync:") reused;
  `wii/tools/yg_report.py` prints FPS, ping med/p95, jitter, packet gaps, waits, rollbacks, transport, desyncs.
- Launcher: 8 rows overlapped the status lines (y 384) → pitch 33 for 8 rows.
- `YOUGAME_PC.md`: build/test/measure steps in Spanish for the user.

## Round 5 (Z: Slippi / YouGame, as Melee Unlocked's online pages)
- Built and run on the user's PC (WSL + devkitPPC from the official devkitpro/devkitppc image, libogc 3.1.0
  with catnip): boots in Dolphin, launcher shows YouGame Online, Online Play opens. Host suite passes there.
- `so_provider.{h,c}`: the switch rules (refused in a match, to Slippi without user.json) and the line;
  host test `yg_provider_test.c` (x86 and big-endian), in `yg_run.sh`.
- `so_client_switch_provider`: the matchmaking for the next search changes at run time (a search in
  progress is cancelled; begin_search gives up on cancel_requested). Account kept (`so_client_have_account`).
- `wii/src/online_switch.c`: Z on Slippi's Online Play screen (main menu kind 8), from mod_menu.c's frame hook;
  a line in the game's debug text (DevText, id 29) at the bottom; the choice saved to settings.ini.
- Online status name = "YouGame Online" while YouGame is in use. Launcher sub-lines mention Z.
- `wii/tools/pc-build`: Docker Hub devkitPPC (`pull_dkp.py`), catnip libogc, the patch re-applied when it changes.
- Not done: "Both Unranked" (two searches at once: same UDP port, Wii memory) — after hardware tests.

## Round 6 (one Online Play entry)
- Launcher: "Slippi Online" + "YouGame Online" → one "Online Play" ("YouGame + Slippi together: Unranked, Direct
  (Z switches)"), shown without a Slippi account; opens on the last service, YouGame when user.json is missing
  (launcher.c no longer stops there). Game info's line said Teams (locked): fixed.
- Online Play's line names the modes: "YouGame: Unranked, Direct   Z: Slippi".
- Modes checked against Melee Unlocked (mu_online_menu.h): MU YouGame = Ranked, Unranked, Doubles, Friends,
  Squad, Tournament (through the YouGame app link: ranked sets/mpRank, lobbies, Doubles rules); MU Slippi =
  Direct, Unranked, Teams, Party. Wii = Unranked + Direct on both (README "Modes").

## Round 7 (stage 1: Online Play pages as Melee Unlocked)
- online_switch.c: rows 0-4 unlocked before the main menu scene (boot codes' li r0,0x19 -> 0, pad.c scene hook);
  labels and heading written into the game's MnMaAll copy (mn_804D6BB8->data; offsets found by rebuilding
  Slippi's file: Ranked F2640, Unranked F3C40, Direct 6EC0, Teams 16C0, Party 20, heading 67F80) with Melee
  Unlocked's art (GPLv3, wii/src/online_pages_art.h, wii/tools/online_pages_art.py) + GXInvalidateTexAll.
- YouGame page: Ranked, YouGame Unranked, Friends (Direct by YouGame code), Doubles, Squad Strike; Slippi page:
  Ranked, Slippi Unranked, Slippi Direct, Slippi Teams, Slippi Party. Locked rows: notice, A kept from the screen.
- Unranked slider (left/right): so_client_set_unranked; find_match uses it for Unranked, the page otherwise.
- Seen in Dolphin: 5 rows, heading "YouGame", Doubles' notice. No page-turn animation (mn_80229894 frees the
  calling proc). Next: stage 2 Slippi Teams/Party, stage 3 Both Unranked, stage 4 YouGame modes.

## Round 8 (audit against docs/IMPLEMENTATION_PLAN.md)
- COMPATIBILITY.md: status per phase with its evidence kind (host / Dolphin / live / Wii), pinned versions,
  blockers, and the Ranked scope from yougame-native/online (mpTicket ranked fields, playerSeat, receipts) and
  Melee Unlocked's yougame_ranked.h (best-of-3 set per room, server-settled).

## Round 9 (Phase 4: Both Unranked)
- so_dual.{h,c}: the two searches' turns on the port's one UDP socket (so_socket has no handles, each search reads
  every packet): Slippi's STUN alone, YouGame's STUN alone, then both queues (websockets only); Slippi's match stops
  YouGame (ticket cancelled, room left); YouGame's pairing stops Slippi before the punch; one failing leaves the
  other; both failing = the search's error (YouGame's text first: it may be its sign-in code).
- so_client: Unranked's slider has Both (needs user.json); dual_step drives so_dual; the winner sets the provider
  used by the rest of the match. so_yg_phase() added.
- online_switch.c: slider YouGame | Both | Slippi (Melee Unlocked's order, round), "Both Unranked" label from MU.
- Tests: yg_dual_test.c (6 cases: turns, Slippi wins, YouGame wins, each failing, both failing, same-step), x86 and
  qemu big-endian; whole host suite passes.
- Built on the PC (devkitPPC steps skipped, no warnings; host suite there too) and seen in Dolphin 2609b: the slider
  goes YouGame Unranked -> Both Unranked -> Slippi Unranked -> YouGame with Melee Unlocked's labels. The log also
  showed slider steps nobody pressed, as the mouse moved: likely Dolphin's mouse -> emulated Wiimote (pointer, tilt)
  turned into stick directions by the port; to check on a real Wii (else: d-pad and L/R only). Both was not searched
  (it would send the Dolphin test account to Slippi).

## Round 10 (branch menu-pages-wip: Online Play exactly as Melee Unlocked's) — not verified yet
- Labels "Unranked" / "Both Unranked" / "Slippi Unranked" (MU's 192-texel art fitted to the 176 row); YouGame page
  Ranked, Unranked, Doubles, Friends, Squad Strike; Slippi page 4 rows (Slippi Direct, Slippi Unranked, Slippi Teams,
  Slippi Party); "Z: Slippi" / "Z: YouGame" and notices in the description box (redirect fn_8022AFEC:mn_80229A7C;
  MainMenuData from mn_8022B3A0's GObj_InitUserData, whose own description is inline); the extra line removed.
- Z rebuilds the screen: mn_80229894 called with the screen's think gobj made HSD_GObj_CurrentInvokedProcGObj.
- Seen in Dolphin (user's screenshots, 2026-12-09): after Z the old panel stayed under the new one (both drawn).
  Cause: fn_8022AFEC slides a panel out only when its menu_kind differs from mn_804A04F0.cur_menu, and a page turn
  keeps kind 8. Fix: the old panel's MainMenuData.menu_kind set to 0 before the rebuild. To check in Dolphin.
- Input: the Online Play screen did not refresh gm_1A36.c's slot 4 (all pads), so an old press (Z, left/right) was
  read again and again; now HSD_PadCopyStatus' trigger of connected pads (err 0). Inputs nobody pressed were also
  seen while the PC was in use: to re-test with the PC idle. Once the screen went into character select after Z.
- On YouGame's page "Slippi Unranked" is right after a left press (the slider is round, YouGame | Both | Slippi).

## Round 11 (menu-pages-wip, from Melee Unlocked's source: sourceport/game/shim/mu_online_pages.inc) — not verified yet
- Z's cursor pairs now MU's pages_partner: Unranked <-> Unranked, YouGame Ranked <-> Slippi Direct,
  Friends and Doubles -> Slippi Teams (Teams -> Doubles), Squad Strike <-> Slippi Party (round 10 had Friends <->
  Slippi Direct).
- Description box as MU's pages_describe (release build: no UI previews): Friends "Play a friend by code.",
  Doubles "Play 2v2, alone or with a friend.", Squad Strike "Play with 4 fighters each.", each + "  Z: Slippi";
  the other rows keep the game's words + the Z; Both Unranked shows "Searching YouGame and Slippi." without the Z;
  a notice stays until the cursor moves (was 2.5 s). The slider re-describes at once.
- Unranked's arrows: MU's pages_arrows_* ported: the Rules menu's value arrows (MenMainCursorRl_Top, parts 15 and
  14, part 13 animated 0-199) parented to the hovered Unranked row's plate group (sixth child), MU's positions
  (x 7.6384 / 7.8151, scale 0.6). Hidden on other rows, while the panel leaves, and on the old panel at a page turn
  or a change of screen.
- Owner 12-09: no differences from MU's PC version. So also, from mu_menu_label.c (pages_label_swap,
  row_geo_apply) and MU's release flags (MELEE_DOUBLES on, UI previews off):
  - Unranked's labels at MU's own 192 texels (ART_UN192_*, no longer narrowed to 176) on a label quad widened to
    match (the row's plate/label/glow position array copied, the label's vertices scaled, frac lowered if needed);
    the 176 fitted art stays in the archive only for the frame before.
  - Squad Strike's label quad 192 wide and raised 2.5 texels; every row's ring at x 5.95, particle at 7.1.
  - YouGame Ranked's slider Ranked | Ranked Doubles (either way flips; each game starts on Ranked): its 192-texel
    label, "Ranked 2v2, alone or with a friend.  Z: Slippi", the arrows; A says it is not on the Wii yet.
  - Slider keys as MU: d-pad or stick left / right, repeating when held (HSD_PadCopyStatus .repeat), and L / R;
    none on a frame with A / Start / B or a move up or down. (Round 9's phantom stick steps: to watch.)
- Checked: ppc syntax (-Wall -Wextra) and a ppc -O2 object (its undefined game symbols are all global in
  symbols.txt; HSD struct offsets taken from the decomp headers by the compiler). Not built on the PC, not seen in
  Dolphin.

## Blockers / not done
- No devkitPPC + no user main.dol here → melee.dol not linked; no hardware run (FPS, rollback, desync, ping/jitter/loss).
- yougame.co unreachable here → no real matchmaking. Real site must list the Wii boot.dol SHA-256 as a build
  of `melee-unlocked` (owner action). TLS roots for yougame.co/rooms host unverified (so_tls_ta.c).
- Direct over YouGame (`direct` code) implemented, untested. Ranked/Teams/federated deferred.
- Launcher with 8 rows uses compact layout; not seen on a TV.
