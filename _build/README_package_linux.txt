Rock Band 4 PC for Linux
========================

Rock Band 4 (PlayStation 4, USA, CUSA02084, update 2.21) on Linux, from your own copy of the game.

  Rock Band 4 Launcher   start here: options, and on the first run the game's install
  RB4                    Rock Band 4: the game's own code run natively, with the PS4 system and GPU layer
  fonts/                 the fonts of the game's quit prompt
  logos/                 the logos the game shows on its title screen and in its main menu
  native_shaders/        the shader headers the game's materials are compiled against
  forgetool/, onyx/      what converts custom songs, for the launcher's DLC tab
  online/                online play: the game server, the connection through Steam and Node.js
  licenses/, LICENSE.txt

Needs a 64-bit PC, glibc 2.35 or later (Ubuntu 22.04, Debian 12, Fedora 36, SteamOS 3 and later) and a graphics
driver with Vulkan.

First run
---------
1. Extract this folder anywhere you can write to, with about 24 GB free.
2. Make fake packages (fPKG) of your own copy: the game, update 2.21, and any add-ons. Put them in one folder.
3. Start "Rock Band 4 Launcher" and choose any one of the packages. A dump of the game (a folder with eboot.bin and
   sce_sys/) works too: choose its eboot.bin. Installing takes 10 to 30 minutes.
4. Press Play.

Retail packages cannot be installed: make fake packages of your copy first. This folder contains no game files, and
no code of the game.

Updates
-------
The launcher looks for a new version when it opens (Settings > Updates turns that off) and installs it when you choose
to, keeping your game, add-ons, saves and settings. They come from https://github.com/carlallen/Rock-Band-4-PC/releases
and need curl and tar, which nearly every distribution has. Version 1.0.9-beta.1 cannot update itself: extract a newer
release over its folder.

Custom songs
------------
The launcher's DLC tab converts Clone Hero songs (folders, .sng) and Rock Band 3 packages (rb3con). A conversion that
fails says why there. A Clone Hero song's camera cuts and lights are made by the launcher, not by Magma as on Windows.

Online play
-----------
New on Linux, and not yet tried between two PCs. It needs the Rivals add-on, Steam running, and a file of Valve's,
libsteam_api.so, which the launcher takes from a Steam game made for Linux (not one that runs through Proton). Without
one, the launcher's Online tab says how to get it. Everyone turns on Online in the launcher and presses Play.

Licenses and source
-------------------
RB4 is built on shadPS4 (GPL-2.0-or-later, LICENSE.txt and licenses/), from mothership-q/shadPS4-rb4 (branch rb4dx,
commit 39e61201) with the patches in _build/patches/ of https://github.com/carlallen/Rock-Band-4-PC, where all of its
source is, at the tag of this version. Rock Band 4 Launcher is RecompLauncher 4.0.0 (commit 5af9d10; MIT, Gustavo
Garcia; licenses/RecompLauncher-*), changed; its source is there too, in _build/launcher/. Its button pictures are
Xelu's free controller prompts (CC0), its fonts under the SIL Open Font License (licenses/OFL-*).
ForgeTool (GNU LGPL) and Onyx (GNU GPL v3) are programs of their own: forgetool/SOURCE.txt and onyx/SOURCE.txt say where
their source is.
Some fixes come from the Bloodborne PC port (Supermedo/bloodborne_pc, GPL-2.0-or-later), as each patch says.
Rock Band is a trademark of Harmonix Music Systems; this project is not affiliated with Harmonix or Sony.
