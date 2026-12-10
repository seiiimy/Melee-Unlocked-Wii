# Handoff: Melee Wii + YouGame (for Hero88go)

Status as of 2026-12-09. This repo is wize-logic/melee-wii with YouGame added as a second matchmaking service, so a
Wii can play Melee Unlocked (PC) players. The Online Play screen is being copied from Melee Unlocked's.

## Branches

| Branch | What it has | Seen working |
|---|---|---|
| `main` | Single "Online Play" launcher entry; Z switches Slippi / YouGame; Unranked slider YouGame / Both / Slippi; Both = one search in both queues (`so_dual`) | Built on Windows (WSL), launcher, pages and slider seen in Dolphin 2609b |
| `menu-pages-wip` | Online Play screen as Melee Unlocked's (see below) | **Not built or seen yet.** Round 10 was built once: Z left the old panel drawn under the new one (fix in this branch) |

`menu-pages-wip` is meant to be merged into `main` after it is checked in Dolphin.

## What `menu-pages-wip` ports from Melee Unlocked (sourceport/game/shim)

All in `wii/src/online_switch.c`; art extracted by `wii/tools/online_pages_art.py` into `wii/src/online_pages_art.h`
(your GPLv3 label and heading art, credited in the header).

- Pages: YouGame = Ranked, Unranked, Doubles, Friends, Squad Strike; Slippi = Slippi Direct, Slippi Unranked, Slippi
  Teams, Slippi Party. Rows are hidden by rewriting the mask of the Wii boot codes' `mn_80229938` lock. Heading "YouGame"/"Slippi".
- Z: page turn by `mn_80229894` from the screen's own proc gobj; cursor pairs from `pages_partner`.
- Description box: `pages_describe` / `pages_row_words` / `pages_line` (release build, UI previews off): row words +
  "  Z: Slippi" / "  Z: YouGame", "Searching YouGame and Slippi." on Both, notices until the cursor moves.
  `mn_80229A7C` is redirected (cmake/Wii.cmake `--redirect`).
- Sliders: Unranked (YouGame | Both | Slippi) and YouGame's Ranked (Ranked | Ranked Doubles, `MELEE_DOUBLES` as in your
  releases). Keys: d-pad / stick left-right (repeat) and L / R. Arrows = `pages_arrows_*` (MenMainCursorRl_Top parts
  14/15/13 on the hovered row's plate group, your positions and scale).
- Labels: `pages_label_swap` + `row_geo_apply`: 192-texel Unranked / Ranked Doubles art on a widened quad, Squad
  Strike's quad 192 and raised 2.5 texels, ring 5.95, particle 7.1.

Not ported: the launcher/split-layout and lobby pages, tournament, YouGame beta panel, the S5/A1/A2/9 UI previews.

## Wii limits right now

- Playable: Unranked (YouGame, Slippi, Both) and Direct. Ranked, Doubles, Squad Strike, Slippi Teams/Party show
  "... is not on the Wii yet."
- YouGame side: the Wii build (boot.dol SHA-256, `system=wii-ppc`) still needs to be listed by YouGame, plus staging
  access. Ranked needs approval and a port of `yougame_ranked.h`.
- No real-Wii test yet (FPS, rollback, desync, network).

## Build (Windows 10 + WSL Ubuntu)

`wii/tools/pc-build/`: `SETUP.bat` once, `DIAG.bat`, `BUILD.bat` (devkitPPC from the Docker Hub image
devkitpro/devkitppc via `pull_dkp.py`, libogc 3.1.0 with catnip) → `out/melee-wii-v1.1.1.zip` and `melee.dol`.
Host tests: `wii/tests/host/yg_run.sh` (x86 and qemu-ppc).

## Where to read more

- `PROGRESS.md` — round by round, with what was and was not verified (rounds 10–11 = this branch).
- `COMPATIBILITY.md` — status per phase, evidence kind, blockers, Ranked scope.
- `docs/IMPLEMENTATION_PLAN.md` — the plan and its rules (no credentials in logs/commits, no fake test claims).

## Useful from you

- Anything in the Online Play screen that still differs from Melee Unlocked (captures help).
- Whether the arrows / widened quads behave on the original game data as on your port.
- How YouGame registers a non-PC build of `melee-unlocked`.
