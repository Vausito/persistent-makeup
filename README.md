# Persistent Makeup

GTA VI single-player mod (VISE plugin), for game v1.0.2.1.

![Persistent Makeup](screenshots/cover.png)

**Download:** see [Releases](../../releases) (`Persistent-Makeup-1.0.0.zip`, with checksums).

![Lucia swimming, makeup intact](screenshots/makeup-swimming.jpg)

Swimming, sweat and fights wear Lucia's makeup down, and washing or sleeping takes
it off. With this mod it stays, always fresh:

  * No more wear: swimming, water, sweat, hits and time no longer damage it.
  * It stays on after the sink (Freshen up), the shower and sleeping.
  * You are still in control: change it or take it off at the mirror or the salon,
    as usual.
  * Makeup that is already worn is set back to clean, the next time the game would
    have damaged it (or put it on again at the mirror).

There is nothing to set up. It works with your existing save, and nothing is added to
it: remove the mod whenever you want, the game goes back to normal.

Everything happens in memory while the game runs. No game file is modified, and
this download contains no game files, code or assets.

## What it does not change

  * Missions: when a mission's own script damages or removes the makeup for a scene,
    the mod lets it. Swimming, sweating or washing during a mission is still covered.
  * Blood, dirt, sweat and water on the skin still show.
  * It does not unlock or give any makeup.

## Requirements

  * GTA VI v1.0.2.1, played on PC with a runner that loads VISE or Kerosene.
  * VISE with its ViceHook.dll (it is in the VISE package). Tested with VISE 0.9.0 and
    0.9.7. The Luau runtime is not needed.
  * No VISE? It also works with just Kerosene (a player tried it), see Install.
  * Your own copy of the game.

Tested in game on LMB and VODKA with VISE. Not tested on others yet: feedback welcome.

## Install

Easy way:

1. Close the game and extract the whole zip anywhere.
2. Double-click Install.cmd. It looks for your LMB and VODKA installs (and other
   VISE runners), shows which ones have VISE, and installs where you choose.
   If yours is not listed, pick [B] and select the folder that contains
   vise_core.dll (VODKA: the vodka.exe folder; LMB: the bin folder).
   The installer is a plain PowerShell script (installer\install.ps1): it only
   copies the file below, nothing else.

By hand:

1. Close the game.
2. Find your VISE folder: the one that contains vise_core.dll and plugins\
   (LMB: the bin folder; VODKA: the vodka.exe folder).
3. Copy the "plugins" folder from this zip into it, so you get `plugins\persistent_makeup.asi`.

With Kerosene and no VISE: skip Install.cmd and put persistent_makeup.asi in the same
folder as Kerosene.asi.

## Uninstall

Close the game, run Install.cmd, pick your install and choose [R]emove. Or delete
plugins\persistent_makeup.asi and persistent_makeup.log by hand.

## If something does not work

plugins\persistent_makeup.log says what was found, and what was blocked or let
through. The plugin checks every place before changing it; if the game is not the
version it expects, or another mod changed the same place, it does nothing and says
so in the log.

## How it works

  1. One engine function wears the makeup down, whatever the reason. The plugin
     refuses it for Lucia.
  2. Before taking the makeup off, the sink, the shower and sleeping all ask the
     engine if she is wearing some. The plugin answers no, so nothing is removed.
  3. For both, it looks at which script is asking. Only the two scripts behind
     everyday life are blocked, so missions keep working as intended.

No script is modified, and nothing is searched in memory.

## Known limits

  * Only works with game version 1.0.2.1.
  * Only for Lucia: the game has no makeup for Jason.

## Building from source

Visual Studio 2022 (x64 tools): run `src\build.bat`, which produces
persistent_makeup.asi. The source holds no game code, only addresses and hashes
to recognise the game version.

## Disclaimer

Fan-made, free, single-player only. Do not use online. Not affiliated with or
endorsed by Rockstar Games or Take-Two Interactive. Grand Theft Auto and GTA VI
are trademarks of Take-Two Interactive. Use at your own risk.

License: MIT (see [LICENSE](LICENSE)).
