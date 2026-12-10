# Melee Wii + YouGame — Implementation Plan

## Objective

Complete Melee Wii YouGame as a native Wii port combining the existing working Slippi rollback implementation with YouGame Unranked and Ranked matchmaking.

The final product must allow real Wii consoles to play against compatible Wii and PC users over Wi-Fi or Ethernet, without requiring a PC during gameplay.

## Repositories

Primary development repository:
- https://github.com/seiiimy/melee-wii-yougame

Upstream baseline:
- https://github.com/wize-logic/melee-wii
- https://github.com/wize-logic/melee-wii/blob/master/wii/README.md

YouGame and PC compatibility references:
- https://github.com/Hero88go/melee-unlocked
- https://github.com/yougame-co/melee-unlocked-public
- https://github.com/yougame-co/yougame-native
- https://github.com/yougame-co

## Core strategy

Do not create another Melee port or rewrite rollback.

Use wize-logic/melee-wii as the working native Wii baseline. Preserve its existing game engine, memory management, Slippi compatibility, rollback, controller support, replay system and networking optimizations.

Extract and adapt only the necessary YouGame functionality from Melee Unlocked and yougame-native.

Start with Slippi, YouGame Unranked and YouGame Ranked. Leave additional game modes for later.

## Phase 0 — Repository recovery and baseline

- Locate and inspect seiiimy/melee-wii-yougame.
- If GitHub returns 404, check the local workspace and authorized repository access.
- Do not assume the repository does not exist.
- Preserve existing work and uncommitted changes.
- Pin verified upstream commits and protocol versions.
- Inspect licensing requirements and preserve all upstream credits.
- Build the original Wii baseline before modifying it.
- Establish regression tests for existing Slippi functionality.

If the primary repository remains inaccessible, continue in a local working branch based on wize-logic/melee-wii without publishing or overwriting anything remotely.

## Phase 1 — Preserve working Slippi

Keep the existing implementation of:

- Slippi Direct and Unranked.
- Native rollback.
- Wii-to-Slippi-Dolphin compatibility.
- Wi-Fi and Ethernet.
- Adaptive input delay.
- Controller polling.
- Replay recording.
- Console mirroring.
- Original NTSC 1.02 gameplay.

Verify all existing functionality before integrating YouGame.

Do not enable Slippi Ranked or alter its matchmaking restrictions.

## Phase 2 — YouGame native networking

Inspect the existing YouGame implementation in Melee Unlocked and yougame-native.

Identify and reuse:

- Account authentication.
- Standalone online library.
- Matchmaking tickets.
- Session negotiation.
- Peer discovery.
- NAT traversal.
- Relay support, if available.
- Match reporting.
- Ranked authentication and rating retrieval.

Determine which components depend on the desktop app and which can run independently.

Implement a lightweight Wii platform adapter using the existing Wii networking stack and libogc.

Adapt dependencies for PowerPC, big-endian serialization, Wii sockets, TLS, timers, threading and constrained memory.

Support secure account provisioning through an officially supported mechanism. Initial PC or browser-based account linking is acceptable, but gameplay must run independently on Wii.

Never expose credentials in logs, builds or commits.

## Phase 3 — YouGame Unranked

Implement YouGame Unranked first.

Requirements:

- Connect to an authorized staging environment.
- Authenticate a test account.
- Join and cancel the matchmaking queue.
- Receive legitimate match tickets.
- Establish peer connections.
- Negotiate compatible gameplay and rollback settings.
- Synchronize inputs, RNG, stage and character selections.
- Complete matches and return to matchmaking.

Reuse the existing Wii rollback engine wherever possible.

Verify interoperability with the actual YouGame PC implementation. Do not assume Slippi and YouGame use identical peer protocols.

If required, implement a minimal, authorized compatibility adapter on the PC side rather than rewriting the Wii engine.

## Phase 4 — Unified Unranked

Add matchmaking preferences:

- Slippi only.
- YouGame only.
- Search both.

Follow Melee Unlocked's existing dual-search behavior.

When one service finds a match, cancel the other search safely. Prevent duplicate sessions, stale tickets and inconsistent matchmaking state.

Allow training or offline gameplay while searching only if the baseline supports it safely.

## Phase 5 — YouGame Ranked

After YouGame Unranked is verified, implement:

- Ranked queue.
- Rating display.
- Match acceptance and preparation.
- Official competitive rules.
- Set progression.
- Result submission.
- Disconnect handling.
- Reconnect behavior where supported.
- Server-authoritative rating updates.

Reuse the existing YouGame Ranked implementation and official rules.

Never generate artificial ranked results, bypass eligibility checks or claim platform compatibility that has not been verified.

Keep Ranked experimental and staging-only until approved by the YouGame maintainers.

## Phase 6 — Wii optimization

The Wii is the primary target, not an afterthought.

Preserve the existing Wii-specific optimizations, including Wi-Fi stability improvements and rollback performance.

Profile and optimize:

- CPU frame budget.
- MEM1 and MEM2 usage.
- Snapshot allocation and restoration.
- Network packet processing.
- TLS and authentication overhead.
- Input latency.
- Packet loss and jitter.
- Rollback resimulation.
- SD card access.
- Long-session stability.

Maintain a target of 60 FPS with original competitive gameplay.

Do not alter physics, hitboxes, movement, RNG or gameplay timing to improve performance.

Do not introduce desktop-only dependencies unnecessarily.

## Phase 7 — User interface

Reuse the existing Wii launcher and Melee menus.

Provide:

- Offline Melee.
- Slippi Direct.
- Slippi Unranked.
- YouGame Unranked.
- YouGame Ranked.
- Matchmaking provider selection.
- Account status.
- Connection type.
- Ping and matchmaking status.
- Relevant error messages.

Avoid unnecessary overlays, duplicated menus or separate launchers.

Integrate everything into the existing Homebrew Channel application.

## Phase 8 — Testing

Create a reproducible test matrix:

- Wii vs Wii.
- Wii vs Slippi Dolphin.
- Wii vs Melee Unlocked.
- Wii vs officially compatible YouGame PC clients.
- Wi-Fi vs Wi-Fi.
- Ethernet vs Ethernet.
- Wi-Fi vs Ethernet.

Test multiple latency, jitter and packet-loss conditions.

Verify deterministic gameplay with frame checksums, replay comparison and complete matches.

Test authentication, queue cancellation, simultaneous searches, disconnections, desync detection and result reporting.

Use mocks only for isolated tests. Clearly distinguish mock tests, local integration tests, live staging tests and real Wii hardware tests.

Never describe a simulated match as a verified online match.

## Phase 9 — Packaging

Produce an SD-ready ZIP containing:

- boot.dol
- meta.xml
- icon.png
- Required configuration files.
- Installation instructions.
- Account-linking instructions.
- Diagnostics and troubleshooting.

Require the player's own legally obtained Melee NTSC 1.02 ISO.

Do not distribute Nintendo game files or private credentials.

Preserve existing saves and Slippi accounts during updates.

## Development priorities

P0: Working Wii baseline and Slippi regression tests.

P1: YouGame authentication and staging matchmaking.

P2: Complete YouGame Unranked matches.

P3: Wii-to-PC YouGame crossplay.

P4: Unified Slippi and YouGame search.

P5: YouGame Ranked.

P6: Optimization, polish and release packaging.

Defer Friends, Doubles, Squad Strike, spectating and other additional modes until the baseline is stable.

## Agent execution rules

- Start implementing immediately after the initial audit.
- Prefer existing working code over new implementations.
- Use parallel agents for independent components.
- Keep changes small, modular and reviewable.
- Minimize token consumption and repeated repository scans.
- Maintain a concise progress file with completed work, evidence and blockers.
- Build and test after each meaningful change.
- Fix errors autonomously.
- Do not stop after creating scaffolding.
- Continue through all actionable milestones.
- Do not bypass server restrictions or impersonate supported platforms.
- Use staging before production.
- Do not publish, push, comment or open pull requests under an unauthorized GitHub identity.
- Never use Chandler's personal GitHub account for public project activity.
- Do not fabricate hardware tests, network connections or successful matches.

## Definition of done

The baseline is complete when a real Wii can run the native Melee port, preserve working Slippi rollback, authenticate with YouGame, find compatible opponents, complete YouGame Unranked and Ranked matches, and maintain stable gameplay over Wi-Fi or Ethernet.

Deliver source code, build scripts, test evidence, SD-ready packages and a compatibility report.

Prioritize a verified working implementation over documentation. Build, test, fix and iterate. Clearly report anything that remains blocked or unverified.