# MBTL Improvement Mod

A mod for MELTY BLOOD: TYPE LUMINA with an in-game window, built on the same design as UNI2 Improvement Mod.

- **Mod loader** - the game reads files from `MBTL-IM\Mods` and from switchable mods in `MBTL-IM\Packs`
  instead of its own archives, without changing `MBTL.exe` or any `data*.bin`.
- **Hitbox viewer**, **Pause** and **Next frame** in offline matches.
- **Stages** - install stages from UNDER NIGHT IN-BIRTH II, UNI[st], UNI[cl-r], UNI Exe:Late and DENGEKI BUNKO
  FIGHTING CLIMAX IGNITION, or a stage folder of your own, unhide the stages the game hides, and an optional
  extension table of 127 stage numbers. Each stage, the game's included, has its own brightness, glow, size, camera,
  fog, shadows and bloom.
- **Music** - every track, your own OGG music, and rules that swap one track for another.
- **Replay Assist** - take over either side of an offline replay from its pause menu, retry from the same moment,
  and then play the other side against your own inputs (Plus), as in UNDER NIGHT IN-BIRTH II.
- **Replay controls** - the buttons of UNDER NIGHT IN-BIRTH II in an offline replay: 5 seconds back or forward, one
  frame at a time, slow motion and fast forward.
- **Replay time bar** - pausing, moving or fast-forwarding a replay shows where you are in the match, round by round.
- **Replay files** - every match the game can save is saved without asking and copied to `MBTL-IM\Replays`, one file
  each, with no 400 limit. The Replays window (Online tab) lists them with both players, filters by name or character,
  and plays any file through the game's own Replay list.
- **Palette library** - your palettes as cards, and an online library where players publish, browse and download them.
- **Netplay** - faster match connection, longer timeouts for a high ping, UNI2 Improvement Mod's netcode options, a
  window with ping and rollback numbers, who in the room has the mod, and a list of your opponents.
- **Add-ons** - native add-ons in `MBTL-IM\Addons`, such as GekkoNet rollback when both players have it.
- **Direct3D 12** - an optional way to present the game's frames. Off by default.
- **Online** - your palette reaches an opponent who also runs the mod, added stages are held back unless both
  sides have the same ones, and a connection log you can send with a netplay report.
- **Performance** - frame pacing fixes and frame time metrics.
- **Config** and **Debug** windows.

## Install

1. Extract the release zip next to `MBTL.exe`. `dinput8.dll` is the mod, `MBTLIMUpdater.exe` installs later
   versions.
2. Start the game and press F1. A newer release announces itself in game, with an **Update now** button.

On Linux/Proton, add `WINEDLLOVERRIDES="dinput8=n,b" %command%` to the launch options, or rename
`dinput8.dll` to `d3d9.dll`.

## Build

```
MSBuild MBTL_IM.slnx /p:Configuration=Release /p:Platform=Win32
```

Win32 only. `/p:DeployToGame=false` keeps the dll out of the game folder, `/p:EnableLogging=true` forces the log.
