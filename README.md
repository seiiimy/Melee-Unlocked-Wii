# Melee Unlocked for Wii

**Powered by YouGame** · [Latest Wii build](https://melee-wii-yougame.pages.dev/) · [Setup guide](https://github.com/Hero88go/melee-unlocked/blob/main/docs/wii.md) · [Report a Wii issue](https://github.com/Hero88go/melee-unlocked/issues/new?template=wii.yml)

This is the Wii development repository maintained by Seimy and Hero88go. It builds on [wize-logic's Melee for the Wii](https://github.com/wize-logic/melee-wii). The [Melee Unlocked project](https://github.com/Hero88go/melee-unlocked) hosts the desktop source and shared public issue tracker.

## Development

The current Wii release line is [yg-ranked](https://github.com/seiiimy/melee-wii-yougame/tree/yg-ranked). See [PR #1](https://github.com/seiiimy/melee-wii-yougame/pull/1) for integration into main. The [Wii port notes](wii/README.md) and [netplay notes](wii/docs/netplay.md) describe the underlying port and compatibility constraints.

Keep Wii builds, version numbers and update manifests separate from desktop releases. Before changing a shared network message, test against a desktop peer. Compare one and two frames of delay and record Fast Polling and Early Inputs separately. Report emulator and console results separately.

Keep account files, raw player reports, keys and disc images out of commits.
