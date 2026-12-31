<p align="center">
  <img src="_build/launcher/res/icon.png" alt="Rock Band 4 PC icon: a drum head printed with a speaker" width="160">
</p>

<h1 align="center">Rock Band 4 PC: Unrivaled Edition</h1>

<p align="center"><b>A native PC port of Rock Band 4, built from your own PlayStation 4 copy.</b></p>

<p align="center">
  <a href="https://discord.gg/GzQ2yq6QhM"><img src="https://img.shields.io/badge/Discord-Join%20the%20server-5865F2?logo=discord&logoColor=white" alt="Discord: join the server" title="Join the Discord server"></a>
</p>

> [!NOTE]
> **This is the Linux fork** of [Jacxpearce/Rock-Band-4-PC](https://github.com/Jacxpearce/Rock-Band-4-PC), the original
> project, which is for Windows. The rest of this page is the original's. On Linux:
>
> - **Download** `RB4PC-x.x.x-linux-x86_64.tar.gz` from
>   [this fork's releases](https://github.com/carlallen/Rock-Band-4-PC/releases), extract it anywhere you can write to,
>   and start `Rock Band 4 Launcher` (no `.exe`). The other steps are the same.
> - **You need** a 64-bit distribution with glibc 2.35 or later (Ubuntu 22.04, Debian 12, Fedora 36, SteamOS 3 and
>   later) and a graphics driver with Vulkan.
> - **Updates** come from this fork's releases, in the launcher.
> - **Online play** is new on Linux and not yet tried between two PCs. It also needs a Steam game made for Linux, for a
>   file of Valve's; the launcher says so if there is none.
>
> For Windows, use the [original project's releases](https://github.com/Jacxpearce/Rock-Band-4-PC/releases).

**Latest version: 1.5.2**

[Install](#install) · [Graphics](#graphics) · [Instruments](#instruments-and-controls) · [Start menu](#options-in-the-start-menu) · [Online](#online) · [Songs and characters](#songs-and-characters) · [Problems](#found-a-problem) · [Credits](#credits) · [Building](#for-developers)

> [!IMPORTANT]
> **The game is not included.** This project and its releases contain no game code, data, art or keys. You need your
> own copy of Rock Band 4 for PS4: the launcher installs it on your PC. Mods and custom content are yours to source
> too: the launcher builds everything from your own files. This project is not affiliated with Harmonix or Sony.

## Install

1. **Download** the latest `RB4PC-x.x.x.zip` from [Releases](https://github.com/Jacxpearce/Rock-Band-4-PC/releases)
   and extract it anywhere you can write to (not `Program Files`).
2. **Put your packages in one folder.** They have to be fake packages (fPKG) of your own copy; retail packages can't be
   installed. A dump of version 2.21 also works.
   - the **base game** (required)
   - **update 2.21** (required)
   - Rivals (optional, Required for online play)
3. **Open `Rock Band 4 Launcher.exe`** and choose any one of those packages, or a dump's `eboot.bin`. The launcher
   tells you if the base game or the update is missing. Installing takes 10 to 30 minutes.
4. **Press Play.**

**Updating:** Settings → **Updates** installs new releases in place and keeps your game, add-ons, saves and settings.
Turn on **Get beta versions** there to get the test builds too: the releases marked **Pre-release** on this page.

| You need | |
|---|---|
| **System** | Windows 10 22H2 or Higher |
| **Graphics card** | Lowest tested is an AMD Radeon 740M |
| **Processor** | x86-64 with at least 4 cores |
| **Memory** | 16 GB |
| **Free space** | About 24 GB, plus your songs |
| **For ray tracing** | NVIDIA RTX, AMD RX 6000, Intel Arc, or newer |

Tested on an RTX 4070 Ti, RTX 3080, RX 7900 XT and RX 5700 XT.

## Graphics

The game is drawn by this project's own renderer, not by PS4 graphics emulation.

- **Render resolution** from 360p to 8K.
- **Ultrawide and 16:10:** the game draws wider on 21:9 and 32:9, and taller on 16:10. No stretching and no bars.
- **Frame rate** from 60 to 240 FPS, or uncapped. Songs are timed by their audio, so a higher rate only looks smoother.
- **Ray tracing** (off by default): shadows from the stage lights, ambient occlusion, bounced light and reflections, each
  with its own switch. Turning ray tracing on needs a restart.
- **NVIDIA Reflex** for less delay on GeForce cards.
- **Quality settings:** detail level, shadows, ambient occlusion, fog and light beams, bloom, depth of field,
  antialiasing, texture filtering and sharpness, and HDR (experimental).
- **AMD FSR** for the stage, the band and the crowd, the note tracks and the menus' moving backgrounds: finer edges, at
  the full size (Native) or enlarged to it. The note tracks are always drawn at the full size. It is FSR 3.1, or FSR 4 on
  the Radeon cards that have it. FSR 4 needs AMD's `amd_fidelityfx_loader_vk.dll` and `amd_fidelityfx_upscaler_vk.dll` in
  the folder `upscaling\` next to the game, and an `RB4.exe` built with AMD's SDK ([For developers](#for-developers)).
- **AMD FSR 1**, sharpening and brightness.

## Instruments and controls

Up to **four players**, each with their own controller and instrument. Set them up on the launcher's **Controls** tab.

| Play with | |
|---|---|
| **Controllers** | Buttons can be remapped. Playing guitar, songs can have their own buttons, apart from the menus. |
| **Guitars** | Solo frets, whammy and tilt, with calibration for whammy and tilt. PS3 and Wii Rock Band guitars and PS3 Guitar Hero guitars work plugged in: choose Guitar as the instrument. The PS4 Stratocaster and Jaguar work over Bluetooth. Guitar Hero Live guitars play their six frets as five, and Rock Band 3 keyboards play as a guitar (C to G are the frets). |
| **Drums** | Drum kits and MIDI kits, Pro Drums included. PS3, Wii and PS4 kits work plugged in: choose Drums as the instrument. |
| **Vocals** | Choose the microphone and check its level. |
| **Keyboard** | Guitar, drums and vocals each keep their own keys. Up to four players can share one keyboard. |
| **Mouse** | In the game's menus: point at something to mark it, left click chooses, right click goes back, the wheel scrolls, and a list's bar can be dragged. |

**Guitar**

- **Auto strum:** pressing a fret plays the note by itself.
- **Casual guitar timing** (Settings → General): notes are judged as in Clone Hero, for guitar and bass, also online.
- **Keys:** songs with a Rock Band 3 keys chart have KEYS in the part picker, played on a guitar (offline). Convert the
  song's rb3con with this version to get it.
- **Guitar effects switch** (Settings → General): one effect, or none, for guitars that change the effect when tilted, such
  as the Guitar Hero X-plorer. Tilting for Overdrive still works.

**Drums**

- **MIDI kits:** turn yours on under Controls → MIDI drums. Most need no setup, and any pad can be assigned by hitting it.
- Pads can also be menu buttons, and cymbals can have buttons or keys of their own.
- **Xbox 360, PS3 and Wii Rock Band kits:** each pad, cymbal and pedal can play another lane. Under Controls, choose the
  lane, then hit the pad.
- In the menus, hit the green pad again and again (a roll) where the game wants green held, as to ready up online.
- Each pad can have its own lightest hit, and hits that one pad sets off on another can be ignored.
- **Expert+:** converted Clone Hero songs with notes for a second kick pedal get an Expert+ row under Expert.
  Their original drum chart is kept with the converted song, so it still works in a copied add-on.
- **Guitar Hero songs' drums:** a Clone Hero song from Guitar Hero World Tour or a later game is recognised even when its
  song.ini does not say that it has five lanes. **Fix Guitar Hero drums** (DLC → Clone Hero or Convert) adds the missing
  `five_lane_drums = True` line to the songs of a folder; it shows how many first, and can be undone. A song without any
  drum fills gets them when it is converted, so Overdrive can be started on the drums.
- **Five-lane drums** (Guitar Hero charts for Clone Hero) are converted to Pro Drums: yellow and orange are cymbals, blue
  and green are toms.
- **Modern Fills:** a fourth choice of drum fills, in the game's own Instrument Options. As Static Fills, but the song's own
  note at the end of a fill stays, in any lane, and activates Overdrive, instead of a green crash. The strip that leads to
  it is in that lane's color. Each profile has its own choice. Online it plays as Static Fills.

**Sound**

- **Low latency audio** (Settings → General): the game takes your audio device for itself, so the sound comes sooner.
  Calibrate the audio again after changing it. **Output device** picks where it plays.
- **Surround sound:** 5.1 and 7.1 play when the device is set up as surround in Windows' sound settings, with low latency
  audio off.
- **Stage Fireworks** (RB4PC Settings → Sound, or with the volumes in the Start menu): how loud the bangs on the stage are,
  60% at first.

## Options in the Start menu

Press Start in the game and choose **RB4PC Settings**. These change while you play, without a restart.
They are in the main menu too: Settings > **RB4PC Settings**.

- **Song speed** from 50% to 200%, and **track speed** in steps of 0.05.
- **Autoplay** for everyone, or only for guitar, bass, drums or vocals.
- **Gameplay:** Precision Mode, Drunk Mode, Start on Expert, the same track speed for everyone, Overdrive gain, and
  Overdrive in Practice. **More Options** has Two Guitars (the bass plays the guitar's notes; online, one player's
  switch is for the whole band) and Rockudrama without the songs of the disc and Rivals.
- **Sound:** mute on a miss, overstrum sound, whammy bend, the crowd in the menus, and the volume of a song's guitar, bass,
  drums and vocals, each by itself (for songs that have them on tracks of their own).
- **HUD:** hide it, or move and hide its parts one by one.
- **Track:** hit effects, track shine, full combo marker, solo callouts, the blue streak pattern, note colors, and the
  highway: your track skin, black, or a PNG of your own from `highways\`.
- **Stage:** the venue (Random plays none twice until all have been seen), its frame rate and filters, a black background,
  Performance Mode, the main menu's theme, and the logo: one of Rock Band 4 PC's five, or the game's own Rock Band 4 or
  Rivals one.
- **Graphics:** the settings from the main menu's Settings > Graphics that need no restart.
- **Lyrics Color:** the color of the karaoke lyrics as they are sung.
- **Skip Song Outro** (Gameplay > More Options): back to the Music Library at once after a song, without the closing shot.
  Off by default. Online the shot always plays.
- **Vocal Overdrive Anytime** (Gameplay > More Options): a singer's Overdrive button (Back, View or the touchpad)
  activates it anywhere in the song, not only in the sections for it. The voice still needs those. Off by default, and
  always off online.

Songs played below 100% speed, with autoplay, in Drunk Mode, on bass with Two Guitars, or on KEYS don't save a score.

## Online

Play with friends, thanks to [shreddingvegeta](https://github.com/shreddingvegeta).

1. Everyone opens Steam. You need to be Steam friends.
2. Everyone turns on **Online** in the launcher.
3. Press Play. Whoever is first has the server, and the others join by themselves.

- A friend who is online shows up in a corner of the screen. When both of you already have a server, or more than one
  friend is online, the launcher asks whom to join.
- Invisible in Steam? Friends can't find you then, but your PC still joins them. At least one of you has to be visible.
- One player per PC. Up to three players have been tested together.
- **Setlist length** (Create Session): one, two or three songs for each player.
- Everyone sees each player's track in the note colors that player chose. All of you need version 1.4.9 or later for it.
- Online and offline play share one save and your trophies.
- It never contacts Sony or Harmonix.
- Playing over a VPN works too, with the files in `online\`.

> [!WARNING]
> Don't open the server to the internet: sign-ins aren't encrypted. Use Steam or a VPN only.

## Songs and characters

- **Add-ons:** install `.pkg` files on the **DLC** tab, and turn each one on or off or remove it. The game's limit of
  2,500 packages is gone.
- **Your Clone Hero library:** choose your folder once, and its songs (folders or `.sng`) are added to the game. New and
  changed songs are added when the launcher starts, and deleted ones are removed. A big library takes a while the first time.
- **Your Rock Band 3 folder:** choose a folder of `rb3con` files under Clone Hero Songs, and it is kept the same way: new
  and changed packages are converted when the launcher starts, and the songs of deleted ones are removed.
- **Control the game from a phone** (Settings > General > Remote control, off by default): scan the QR code to pause,
  search songs, fill the queue and vote for the next song. Songs played offline only, and only from your own network.
- **Play while songs convert:** choose to wait (the game then starts by itself) or to play now. Playing pauses the
  conversion, which goes on when you close the game.
- **Convert customs:** Clone Hero songs, and Rock Band 3 and Rock Band 2 packages (`rb3con`, `rb2con`), become Rock Band 4
  songs, with character moods, camera cuts and lip-sync.
  Older Xbox 360 DLC that would not convert is rebuilt with Onyx first.
- **Your songs folder:** on the DLC tab, a tick box installs everything into the folder you chose (packages, Clone Hero
  songs, converted songs) instead of the game's `addcont`. **Remove folder** takes it out of the launcher; its files stay.
- **Song sources:** the song list shows where each song comes from, such as Rock Band DLC by game, Rock Band Network,
  Guitar Hero by game, Fortnite Festival, Clone Hero, or a source you choose.
- **New songs:** sorted by song source, the song list starts with the songs you added last (up to 50), under "Newly
  Acquired". More than 50 added together go straight under their own source.
- **Charter:** the chosen song shows who charted it, between the artist and your score.
- **Song search:** start typing in the song list and the search opens. Backspace deletes, and Enter finishes. Keys that
  play as a controller (Controls > Keyboard) only type once it is open.
- **Stage Kit** (Settings → Stage Kit): lights in your room follow the song, as a Rock Band Stage Kit does: a WLED device, which
  can turn on and off with the game, or a program that takes its commands from the network, such as [StageKitPied](https://github.com/Blasteroids/StageKitPied).
  [How to build and set it up](STAGE_KIT.md).
- **Philips Hue** (Settings → Stage Kit): your Hue lights follow the song too, through their bridge. [How to set it up](PHILIPS_HUE.md).
- **Lyrics on screen** (Settings → General): karaoke while you play, for songs with vocals.
- **Song title stays on screen** (Settings → General): the title and artist, for the whole song.
- **Custom characters:** add Guitar Hero World Tour: Definitive Edition character mods on the **Mods** tab, about ten at
  once. Pick the character's costume in the Rock Shop, then wear head 6 (female) or head 7 (male) and the Messy Short hair.
- **Rock Shop: everything unlocked** (Settings → General): every outfit piece, instrument and track skin free.
- **Venues: all unlocked** (Settings → General): the venues that Rockudrama opens, open from the start. On by default.

## Made for PC

- **Trophies** unlock in the game and show in the launcher.
- **Discord status** shows the song and artist you are playing.
- **Your name in the game** is the launcher's profile name.
- **On-screen buttons** show the fret colors, or the buttons of your controller.
- **Main menu:** Quit Game is at the bottom, and Get More Songs is gone, since there is no PlayStation Store on PC. So are
  Get More Songs in the song list and the DLC suggestions in the results after a song.
- **Everything of yours** is in `user\` next to the game: saves, characters, online accounts and backups. An older
  version's `userdata\` is moved there. Logs are in `logs\`.

## Tips

- Drop files on the launcher's window: `.pkg` add-ons and song folders on the DLC tab, character mods on the Mods tab.
- If converted songs don't show their source, use **Rebuild Song Cache** in the game.
- Rename any source with a line in `rb4_sources.txt` next to the game, for example `rb1_dlc = Rock Band DLC`.
- If a conversion fails, the DLC tab shows why. Its full output is in `user\Convert\`.

## Found a problem?

Ask on [Discord](https://discord.gg/GzQ2yq6QhM) or [open an issue](https://github.com/Jacxpearce/Rock-Band-4-PC/issues).
Say what you were doing, and attach the logs from that session, from `logs\` next to the game: `RB4.log` (the game)
and `launcher_*.log` (the launcher).

**Known issues**

- **Ray tracing:** shadows can look blocky or grainy.
- **PS3 and Wii instruments, PS4 drum kits, PS4 guitars over Bluetooth, Guitar Hero Live guitars and Rock Band 3
  keyboards** are new. If yours isn't seen, send the launcher's log.
- **Online:** four players and vocals haven't been tested. Leaderboards, crews and the store aren't there.
- The first songs after an update can stutter while shaders compile again.
- Custom characters' hair doesn't swing, and mods that use Guitar Hero's own skeleton (no `.ske.xen`) can't be added.

## Credits

**Contributors**

- [Jazzverso](https://github.com/jazzverso): Log Analysis and testing
- [shreddingvegeta](https://github.com/shreddingvegeta): online play (RB4PC Online), ultrawide support and the quad
  permute fix.
- [Xyberlix](https://github.com/Xyberlix):
  - casual guitar timing, Expert+ drums, and drum notes that keep the combo with a real kit
    ([#12](https://github.com/Jacxpearce/Rock-Band-4-PC/pull/12))
  - each MIDI pad's lightest hit and crosstalk ([#14](https://github.com/Jacxpearce/Rock-Band-4-PC/pull/14))
  - no launcher freeze when a controller connects ([#15](https://github.com/Jacxpearce/Rock-Band-4-PC/pull/15))
  - low latency audio and the output device ([#17](https://github.com/Jacxpearce/Rock-Band-4-PC/pull/17))
  - the guitar effects switch ([#18](https://github.com/Jacxpearce/Rock-Band-4-PC/pull/18))
  - no limit of 2,500 add-ons ([#19](https://github.com/Jacxpearce/Rock-Band-4-PC/pull/19))
  - the camera's shake at its own speed at any frame rate ([#20](https://github.com/Jacxpearce/Rock-Band-4-PC/pull/20))
  - steadier V-Sync on slower PCs ([#21](https://github.com/Jacxpearce/Rock-Band-4-PC/pull/21))
  - Quit Game in the main menu ([#23](https://github.com/Jacxpearce/Rock-Band-4-PC/pull/23))
  - Expert+ charts that stay with converted songs ([#24](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/24))
  - no game freeze when a controller connects ([#25](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/25))
  - no miss from a kick pedal's bounce ([#26](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/26))
  - no black flashes in borderless on NVIDIA cards ([#27](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/27))
  - a main menu that goes around ([#28](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/28))
  - less delay in the normal audio ([#29](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/29))
  - even pictures with V-Sync off ([#30](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/30))
  - AMD FSR 3.1 for the stage ([#32](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/32))
  - steadier ray traced shadows on bumpy surfaces ([#33](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/33))
  - graphics settings in the Start menu ([#34](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/34))
  - the installer says why the game did not start ([#35](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/35))
  - the mouse in the game's menus ([#36](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/36))
  - Xbox One guitars and drum kits in the launcher ([#37](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/37))
  - the percent of an add-on's install is always seen ([#38](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/38))
  - a smooth launcher while files are chosen ([#39](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/39))
  - the volume of each instrument in a song ([#40](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/40))
  - typing opens the song search, and small letters in band names ([#41](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/41))
  - the game's sound in streams with SteelSeries Sonar and other virtual sound devices ([#42](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/42))
  - hard drum hits are loud and soft ones quiet, on every kit ([#43](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/43))
  - green goes on from the start screen each time ([#44](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/44))
  - no cost for ray tracing with all its parts off, and no lower frame rate with G-Sync ([#45](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/45))
  - Overdrive with the voice from a short shout ([#46](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/46))
  - every RB4PC Settings option in the main menu, and arrows and scroll bars for the mouse ([#47](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/47))
  - wireless controllers stay on while nobody uses them ([#48](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/48))
  - Philips Hue lights ([#50](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/50))
  - no stop at the last step of an add-on's conversion ([#51](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/51))
  - each MIDI pad's hits next to its lightest hit ([#71](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/71))
  - a stop before the drive is full while songs convert ([#74](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/74))
  - text of the same size below 1080p too ([#75](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/75))
  - a launcher that draws while its window is moved ([#76](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/76))
  - the right menu entry under the mouse ([#77](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/77))
  - the launcher back at once after a game ([#78](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/78))
  - one cymbal at the end of a drum fill ([#80](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/80))
  - stricter drum hits ([#90](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/90))
  - Stage Fireworks volume ([#91](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/91))
  - Guitar Hero songs' drums ([#92](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/92))
- [carlallen](https://github.com/carlallen):
  - hid Get More Songs ([#8](https://github.com/Jacxpearce/Rock-Band-4-PC/pull/8)),
  - fixed the black screen with sound ([#9](https://github.com/Jacxpearce/Rock-Band-4-PC/pull/9)),
  - the Stage Kit lights and their guide ([#49](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/49)),
  - a profile for each player, changed in the game too ([#72](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/72)),
  - Quick Join when nobody plays yet ([#73](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/73)),
  - Vocal Overdrive Anytime ([#81](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/81)),
  - Modern Fills ([#86](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/86)),
  - the launcher's own file picker for controllers ([#87](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/87)),
  - no crash in the part picker of songs with KEYS ([#88](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/88)).
- [gabrielofavero](https://github.com/gabrielofavero): the way to convert older Xbox 360 DLC, from their
  [rock-band-tools](https://github.com/gabrielofavero/rock-band-tools).
- [Phaedrus88](https://github.com/Phaedrus88):
  - no crash between some song previews ([#52](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/52))
  - text as large above 1080p as at it, and sharp ([#53](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/53))
  - no mixed first picture of a venue ([#54](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/54))
  - add-ons scanned in under a second ([#55](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/55))
  - Skip Song Outro ([#56](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/56))
  - a faster start ([#57](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/57))
  - no ways to the PlayStation Store in the song list and results ([#58](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/58))
  - Fortnite Festival's other song codes ([#59](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/59))
  - PS3 and Wii Rock Band kits in the menus ([#60](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/60))
  - choosing what each pad of a real kit plays ([#61](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/61))
  - the newest songs first ([#62](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/62))
  - your own library as menu music ([#63](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/63))
  - hiding the activity box ([#64](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/64))
  - AMD FSR 3.1 for the note tracks and menus ([#65](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/65))
  - a full skip of the intro ([#66](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/66))
  - the game's own logos ([#67](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/67))
  - all venues unlocked ([#68](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/68))
  - random venues that do not repeat ([#69](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/69))
  - AMD FSR 4 ([#70](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/70))
  - a quiet title screen until your first library song ([#89](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/89))
- newflux: control the game from a phone ([#83](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/83)).
- The author of the Rock Band 3 folder and Play while songs convert ([#79](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/79)), and of Rebuild Song Cache finding every
  song ([#84](https://github.com/Jacxpearce/Rock-Band-4-PCUE/pull/84)).
- The players who sent logs, and play tested

**Repositories this project uses**

- [shadPS4](https://github.com/shadps4-emu/shadPS4) (GPL-2.0-or-later): PS4 libraries
- [shadPS4-rb4](https://github.com/mothership-q/shadPS4-rb4) fork (GPL-2.0-or-later): graphics fixes
- [Bloodborne PC port](https://github.com/Supermedo/bloodborne_pc) (GPL-2.0-or-later): graphics fixes
- [GXNova Launcher](https://github.com/ElGuslml/GXNovaLauncher) by Gustavo Garcia (MIT)
- [My LibForge fork](https://github.com/Jacxpearce/LibForge) (LGPL 2.1): song conversion
- [Onyx](https://github.com/mtolly/onyx) by mtolly (GPL v3): Clone Hero songs into Rock Band 3 packages
- [Xelu's Free Controller Prompts](https://thoseawesomeguys.com/prompts/) (CC0): button glyphs
- Dear ImGui, SDL, toml++ and stb; the Oswald and Source Sans 3 fonts (SIL Open Font License)

Thanks also to the Guitar Hero World Tour: Definitive Edition modding community, and to Harmonix for Rock Band 4.

## For developers

You need Windows with **Visual Studio 2022 or later Build Tools** (C++, plus the **C++ Clang Compiler for Windows**
component), CMake, Ninja and Git. For AMD FSR 4, also unpack AMD's FSR SDK 2.4.0 and set the environment variable
`RB4_FSR_SDK` to its folder `Kits\FidelityFX`; without it the game is built with FSR 3.1 alone, and the build says so.
Then run `_build\build_all.bat`. The first build takes 20 to 60 minutes. It:

1. clones [mothership-q/shadPS4-rb4](https://github.com/mothership-q/shadPS4-rb4) (branch `rb4dx`, commit `39e61201`)
   into `_build\src` and applies `_build\patches\` in order;
2. builds `RB4.exe` and the launcher;
3. downloads Onyx's command line (release `20261016`, once, into `_build\cache\`);
4. writes the release to `Releases\RB4PC-<version>` and `Releases\RB4PC-<version>.zip`.

Every build is the next version: it updates `_build\launcher\res\version.h` and the "Latest version" line at the top of
this file. To publish, attach the zip to a GitHub release tagged with that version (for example `v0.3.7`), and launchers
offer it as an update. The DLC tab's ForgeTool is copied in when it has been built in `LibForge-RE\LibForge`, next to this folder (its
`build_forgetool.bat`). Build logs: `_build\build_all.log`, `_build\build.log` and `_build\launcher\launcher_build.log`.

**Linux.** `_build/build_linux_portable.sh` (needs Docker) builds the Linux version, and
`_build/package_linux.sh <version>` packages it in `Releases/`. GitHub does both and publishes the release when a
version tag is pushed, and at no other time (`.github/workflows/linux-release.yml`):

```
git tag v1.0.6
git push origin v1.0.6
```

A tag such as `v1.0.6-beta.1` makes a pre-release. Tag a commit that has the workflow file. The Linux launcher updates
itself from this fork's releases that have the `-linux-x86_64.tar.gz` archive; pre-releases only for players who turn
beta versions on.

| Folder | What's in it |
|---|---|
| `_build\patches\` | This project's changes to shadPS4: fixes, the installer, the native runtime and the renderer |
| `_build\launcher\` | The launcher (RecompLauncher with Rock Band 4's profile), and the icon in `res\` |
| `_build\online\` | The online server and its scripts |
| `NativeRuntime\` | The standalone native runtime, and notes on the game's imports |
| `NativeRenderer\` | The renderer's shader includes, notes and tools |

## A note about AI

This project was written with the help of Claude by Anthropic.

## License

`RB4.exe` is built from shadPS4 and, like this project's patches to it, is under the GPL-2.0-or-later. The launcher is
under the MIT License. Third-party components keep their own licenses (`licenses\` in a release); Onyx, in `onyx\`, is
under the GPL v3, its source linked in `onyx\SOURCE.txt`.

Rock Band is a trademark of Harmonix Music Systems. Guitar Hero is a trademark of Activision. This project is not
affiliated with or endorsed by Harmonix, Activision, Sony Interactive Entertainment or the shadPS4 project.
