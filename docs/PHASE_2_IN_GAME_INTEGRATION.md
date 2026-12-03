# Phase 2: In-Game Parliament Integration

This note records the current Democracy 4 integration requested for Parliament Overhaul. The older external companion design remains documented in `PARLIAMENT_SPEC.md`, but this in-game flow is the current target.

## Player flow

1. The player enables a policy in Democracy 4.
2. The native DLL detects its first activation, saves a local proposal event, sets the live policy value and implementation rate to zero, and retains its target.
3. The DLL displays a Parliament tile before the green advance-turn tile. The original toolbar icons are compressed slightly and mouse positions are remapped so their existing actions remain available.
4. While any policy awaits a division, clicking the advance-turn tile is blocked. The Parliament tile opens a native C++/OpenGL panel drawn in Democracy 4's own render frame. It does not open a browser or WebView.
5. A passed bill keeps the policy value at zero and restores the policy's normal implementation rate from the game policy definition. The policy then takes effect through normal Democracy 4 turns.
6. A rejected bill sets its value and target to zero and marks it inactive. Its policy definition remains installed, so the player can propose it again later.

Only first-time activation creates a bill. Changes to an already active policy and policy cancellations do not require a vote.

## Parliament state

The hidden Python companion reads current party support from the save, reads `votingsystem` from the active mission definition, and derives chamber size from that mission. It publishes a compact session-scoped state file for the in-process C++ renderer. Panel actions use a matching command file, then the existing voting engine applies the decision to the game save and native memory bridge. Seat allocation is deterministic and does not grant the governing party a guaranteed majority.

## Install and rollback

The Python installer deploys the companion engine, native x86 DLL, and game launcher. The launcher starts the companion without opening a browser, injects the DLL into the original game process, and closes the companion when the game exits. The native panel needs no WebView2 runtime. The older `dashboard/index.html` remains in the source as a visual reference and is not used by the in-game panel.

Before replacing or copying files, the installer records their original state in per-file manifests. `Odinstaluj_D4GSE.bat` restores those files and removes only files created by the installer; it leaves unrelated files in existing mod folders intact. The native hook is tied to the inspected 32-bit Democracy 4 executable build. The installer checks the executable's size and x86 PE signature before changing game files.

## Current build status

The x86 native overlay DLL has been rebuilt with the in-process OpenGL panel. The game installer and runtime vote flow still require end-to-end verification after deployment.
