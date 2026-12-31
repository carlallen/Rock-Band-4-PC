// Rock Band 4's own texts for the launcher (game.h). The first run's screens and the controls pages are the
// launcher's own.

#include "game.h"
#include "settings.h"

namespace launcher::game {

const GameTexts& GameTextsFor(uint32_t) {
  static const GameTexts kEnglish{
      .welcome_title = nullptr,
      .welcome_text = nullptr,
      .toggles = {"Discord status", "Show the song you play on your Discord profile.",
                  "AMD FSR 1", "Sharper enlarging when the render resolution is below your screen's.",
                  "Rock Shop: everything unlocked", "Every outfit piece, instrument and track skin free in the Rock Shop.",
                  "Venues: all unlocked", "The venues that Rockudrama opens, open from the start.",
                  "Star sound", "The ding each time the band earns a star in a song.",
                  "Song title stays on screen", "The song's title and artist, for the whole song.",
                  "Lyrics", "The song's words at the top of the screen while you play, as karaoke.",
                  "Rock Band 4 font", "The lyrics in the game's own font.",
                  "Box behind the lyrics", "A black box behind the words, so they are easier to read.",
                  "Only the current line", "The line being sung, without the next one under it.",
                  "Swap drum pads and cymbals", "For a drum kit or adapter whose pads play as cymbals.",
                  "Skip the intro", "The game opens on its title screen, without the rating, notices and logo.",
                  "Hide the activity box", "The box at the top right of the main menu.",
                  "Broadcast on the network", "Stage Kit commands, for StageKitPied and programs like it.",
                  "WLED", "The game lights a WLED device itself, with no other program.",
                  "Automatically turn on/off", "The WLED device on when the game starts, and off when you are back here.",
                  "Philips Hue", "Your Hue lights follow the song, through their bridge.",
                  "Control from a phone", "A web page on your network: pause, difficulty, songs and the queue.",
                  "Connect without the QR code", "The page's address is enough to open it."},
      .toggle_help = {"While Discord is open on this PC, your profile shows Playing Rock Band 4, with the main menu "
                      "or the song you play (its title, artist and time). Off: Discord shows nothing from the game.",
                      "When the render resolution (Display) is lower than the window or screen, AMD FidelityFX Super "
                      "Resolution 1 enlarges the picture with sharper edges than plain scaling, so a lower render "
                      "resolution runs faster and still looks clean. At or above your screen's resolution it does "
                      "nothing: the picture is then scaled down, which smooths its edges (supersampling).",
                      "The game's own Rock Shop cheat: any piece, locked by the campaign or not, can be taken free "
                      "(the shop marks it CHEAT! (UNLOCKED)). Off: the shop as the game has it.",
                      "On, the venues that Rockudrama opens chapter by chapter all count as opened, so Random picks from "
                      "them too. The ones that came with Rivals need Rivals. Your save stays as it is, and online it is as "
                      "in the game. Off: only those you have opened count. It applies the next time the game starts.",
                      "On, a sound plays each time the band's score earns another star during a song. Off: the "
                      "stars still fill on screen, silently, as in Practice.",
                      "On, the title and artist shown when a song starts stay until it ends. Off: they fade out after "
                      "a few seconds, as on the console. It applies the next time the game starts.",
                      "On, the line being sung is at the top of the screen, its words lighting up in time, and the next "
                      "line under it. For songs with vocals. When someone in the band sings, the game shows its own "
                      "instead. It applies the next time the game starts.",
                      "On, the lyrics are in the font the game shows its own in, read from your game's files. Off: the "
                      "launcher's font. It applies the next time the game starts.",
                      "On, the words are on a dark box. Off: only the words, with a thin dark edge. It applies the next "
                      "time the game starts.",
                      "On, only the line being sung is shown. Off: the next line is under it, smaller. It applies the "
                      "next time the game starts.",
                      "On, a hit that the kit calls a cymbal is a pad, and the other way round. The kick pedals and the kit's "
                      "buttons stay as they are. For kits that the PC sees as a controller, such as with some Xbox 360 MIDI "
                      "Pro Adapters. It applies the next time the game starts.",
                      "On, the game shows its title screen as soon as it can: no rating, no notices and no Harmonix logo. "
                      "What the title screen does not need loads behind it, and it takes no presses until that is there. "
                      "Off: as on the console. It applies the next time the game starts.",
                      "On, the main menu is without the box of news and messages at its top right, and without its button at "
                      "the bottom. The activity feed's own screen is still there. Off: as on the console.",
                      "On, the game sends the lights of the song you play over your network, as commands of the Rock Band "
                      "Stage Kit (UDP port 21070), for a program such as StageKitPied:\n"
                      "github.com/Blasteroids/StageKitPied\nSongs with fog cues send those too. Has flashing lights. It applies the next time the game starts.",
                      "On, the game shows the song's lights on LEDs run by WLED, which goes back to its own effect after the "
                      "song. If another program lights the same device, turn that off there. Has "
                      "flashing lights. It applies the next time the game starts.",
                      "On, the launcher turns your WLED device on when the game starts, and off when the game closes and you "
                      "are back in the launcher. Between songs it shows its own effect. Off: it stays as you left it.",
                      "On, the game shows the song's lights on the lights of a Hue entertainment area, and gives them back "
                      "after the song. Make the area in the Hue app first, and close Hue Sync: the bridge takes one "
                      "program at a time. If the lights come late or early, change Lights Ahead in the song's Start menu: "
                      "RB4PC Settings > Visuals > Graphics > Picture. Has flashing lights. It applies the next time the game starts.",
                      "On, the launcher opens a web page for the phones, tablets and PCs of your network, while the "
                      "launcher or the game runs. Only a device that scanned the QR code, or opened the page from this "
                      "PC, can use it, unless Connect without the QR code is on. "
#ifdef _WIN32
                      "Windows asks once whether to let the "
                      "launcher through its firewall: allow private networks. "
#else
                      "If this PC has a firewall, let the page's port through it. "
#endif
                      "The game takes the page's commands the "
                      "next time it starts.",
                      "On, any device on your network opens the page with the address below, typed in its browser: no "
                      "QR code to scan. Anyone on that network can then control the game, so keep it off on a network "
                      "you share with people you do not know. Off, only the devices that scanned the QR code can. It "
                      "applies at once."},
      .choices = {"Player 1's instrument", "What the game sees player 1's controller as.",
                  "Player 2's instrument", "What the game sees player 2's controller as.",
                  "Player 3's instrument", "What the game sees player 3's controller as.",
                  "Player 4's instrument", "What the game sees player 4's controller as.",
                  "Render resolution", "The size the game draws at. 1920x1080 is the PS4's.",
                  "Button glyphs", "The buttons the launcher shows.",
                  "Player 1's auto strum", "Playing guitar, the frets play notes without strumming.",
                  "Player 2's auto strum", "Playing guitar, the frets play notes without strumming.",
                  "Player 3's auto strum", "Playing guitar, the frets play notes without strumming.",
                  "Player 4's auto strum", "Playing guitar, the frets play notes without strumming.",
                  "AMD FSR", "Smoother edges on the stage, the band, the note tracks and the menus' backgrounds.",
                  "Sharpening", "AMD CAS-style sharpening (RCAS) of the whole picture.",
                  "Brightness", "Lighter or darker than the game's own picture.",
                  "Texture filtering", "How smoothly textures blend into the distance.",
                  "Keyboard's player", "The player the keyboard plays as.",
                  "Detail level", "The game's own quality level: lighting, shadows and effects.",
                  "Shadows", "The spotlights' shadows. High is the PS4's.",
                  "Ambient occlusion", "Soft shading where surfaces meet.",
                  "Fog and light beams", "The smoke in the air that the stage lights shine through.",
                  "Bloom", "The glow around bright lights.",
                  "Depth of field", "The blur behind or before what the camera looks at.",
                  "Antialiasing", "Smooths jagged edges. CMAA is the game's own.",
                  "Texture sharpness", "Clearer textures in the distance.",
                  "Ray tracing", "Stage lights cast real shadows. For RTX and RX 6000 cards or newer.",
                  "Ray traced shadows", "Stage lights are blocked by what stands in their way.",
                  "Ray traced ambient occlusion", "Soft shading where things meet, found with rays.",
                  "Ray traced global illumination", "Light that bounces off the stage and the band.",
                  "Ray traced reflections", "Smooth surfaces show what is around them.",
                  "NVIDIA Reflex", "Less delay on GeForce cards. Boost keeps the card's speed up.",
                  "HDR", "Brighter lights on an HDR screen. Turn on HDR in Windows too.",
                  "HDR white", "How bright white is, in nits: menus, text and the highway.",
                  "HDR peak", "The brightest your screen gets, in nits.",
                  "On-screen buttons", "The buttons the game and the launcher show.",
                  "Launcher logo", "The logo on the Home page.",
                  "Guitar timing", "How strict the game is with guitar and bass notes.",
                  "Guitar effects switch", "The sound effect picked by a Rock Band guitar's five-way switch.",
                  "Menu music", "The songs that play in the game's menus.",
                  "QR code in the game", "It opens the page on a phone.",
                  "QR code's corner", "Where it is on the screen.",
                  "QR code's size", "100 % is its normal size."},
      .choice_help = {
          "Vocals: a controller as the game's own, for a player who sings (with the microphone chosen on the "
          "Controls tab) or only uses the menus. Guitar: a guitar the PC sees as a controller (an Xbox 360 guitar, "
          "or a CRKD in PC mode), its frets on the face buttons, whammy and tilt read as the game expects. Drums: a "
          "drum kit read the same way.",
          nullptr, nullptr, nullptr,
          "The game draws its picture at this size, and the window shows it scaled to fit. Higher looks sharper and "
          "needs a faster graphics card and more video memory; lower is faster. 1920x1080 is what the PS4 draws. On "
          "a screen wider than 16:9 (Image format, below) the game draws that much wider at this height, up to 3840 "
          "pixels wide; on a 16:10 screen it draws taller (1920x1200 for 1920x1080).",
          "Automatic shows the buttons of the controller you are using (keys while you use the keyboard). Xbox 360 "
          "is the launcher's own drawn buttons. The others always show that controller's buttons.",
          "On: in a song, each fret you press strums by itself, so you play with the frets alone (the strum still "
          "works). In the menus the frets work as always. For a player whose instrument is Guitar, on the keyboard "
          "or a controller.",
          nullptr, nullptr, nullptr,
          "The stage, the band and the crowd are made from several pictures, for finer edges that crawl less. Native draws "
          "them at the render resolution: the best picture, and the most work for the graphics card. Quality, Balanced and "
          "Performance draw them 1.5, 1.7 and 2 times smaller and enlarge them, which is faster than Native. The same goes "
          "for the menus' moving backgrounds. The note tracks get the finer edges too, but are always drawn at the render "
          "resolution, and the text stays as it is. FSR 4 does it on the graphics cards that have it, with AMD's two files in "
          "the folder upscaling next to the game; else FSR 3.1. It can change while the game runs (Settings, RB4PC Settings).",
          "Sharpens the final picture with AMD's Robust Contrast Adaptive Sharpening, at any render resolution, with "
          "AMD FSR 1 or without it. Low is subtle; High is strong and can show halos on the highway's edges.",
          "The picture's gamma: each step a little lighter or darker than the game's own (the middle). For a dark "
          "screen or room, or a washed-out one. The menus and the highway change alike.",
          "Game's own: as the PS4 draws. Trilinear: the textures of the stage, the crowd and the highway blend between "
          "their detail levels instead of stepping, so no visible lines where they get blurrier. Anisotropic filtering "
          "(below) keeps them sharp at an angle, such as the highway toward the horizon.",
          "The player the keyboard plays as in the game. Player 1 by default; Player 2 or more lets a second "
          "player use the keyboard while player 1 has a controller.",
          "Game's own: the level the game chooses. Low, Medium and High are the game's own levels for its lights, "
          "shadows and effects. Lower is faster.",
          "The size of the spotlights' shadow pictures. Low, Medium: softer, coarser shadows, faster. High: the PS4's. "
          "Ultra: finer than the PS4's; needs up to 1 GB more video memory. Off: no spotlight shadows.",
          "Off is faster, and flatter where people stand on the stage or things touch.",
          "Off is faster and clears the air: no smoke and no visible beams from the stage lights.",
          "Off: lights stay bright without the glow around them.",
          "Off: everything is sharp, near and far.",
          "CMAA smooths edges and keeps the rest sharp. The PS4's version ran it only up to 1920x1080; here it runs at "
          "every render resolution. FXAA is a little faster and softer. Off is the fastest, with jagged edges.",
          "Reads textures at a finer detail level than the game does. Sharpest can shimmer when the camera moves. "
          "Anisotropic filtering (below) goes well with it.",
          "Experimental. The stage lights' shadows, and the darker corners where things meet, are found with rays through "
          "the stage, the crowd and the band. It needs a graphics card with ray tracing (NVIDIA RTX, AMD RX 6000, Intel "
          "Arc, or newer) and makes the game slower; on another card it stays off. It applies the next time the game starts.",
          "Off: only the spotlights' own shadow pictures (Shadows, above) are left. Off is faster.",
          "Off: the game's own ambient occlusion is used (Ambient occlusion, above).",
          "Off is faster, with darker corners.",
          "Off: the game's own reflections, a picture of the place that does not show the band.",
          "Automatic: On + Boost while ray tracing is on, else off. On: NVIDIA's driver times the game's pictures so that they wait less before the screen shows them. On + Boost also "
          "keeps the graphics card from slowing down between pictures, which helps against stutter and uses more power. "
          "For GeForce cards; on another it does nothing. It can change while the game runs (Settings, RB4PC Settings).",
          "Shows lights brighter than white on an HDR screen. HDR must be on in Windows (Settings > System > Display); "
          "without it the game stays in SDR. AMD FSR 1 and Sharpening do not apply in HDR.",
          "How bright white is in the menus, the text and the highway. 200 suits most rooms; higher for a bright one.",
          "Set it to your screen's highest HDR brightness (its specifications say it, such as HDR600 or HDR1000). "
          "Too high, and the brightest lights lose their detail.",
          "Colors: the game shows green, red, yellow, blue and orange without letters, the launcher your controller's "
          "buttons. Automatic: both show the buttons of the controller you used last. The others always show that "
          "controller's buttons. In the game it applies the next time it starts.",
          "The logo on the launcher's Home page. The one on the game's title screen and main menu is chosen in the game: "
          "the Start menu's RB4PC Settings, Visuals, Logo.",
          "Rock Band 4: the game's own. Casual: close to Clone Hero, and easier. Fast notes keep a window of 140 ms (the "
          "game shrinks it to the gap between two notes), a HOPO's fret can be pressed any time after the note before it "
          "(infinite front end), a wrong fret does not spoil the next HOPO, and a strum waits a little longer for its "
          "frets. For guitar and bass, also online, but not with Precision Mode or Drunk Mode on. It applies the next time the game starts.",
          "The guitar's own: the switch on a Rock Band guitar picks the effect. The others keep one effect, or none, and the "
          "game no longer listens to the switch: for guitars that have none and change the effect when tilted, such as "
          "the Guitar Hero X-plorer. Tilting for Overdrive still works. It applies the next time the game starts.",
          "Original: 11 songs from the game's launch. Rivals: 21 songs by the bands that came with the Rivals expansion. "
          "Shuffle all: both. With these, the songs come in a random order. Game's own: the game's own order. The title "
          "screen keeps its music.\nYour library: random songs of your own, on the title screen too, each from where its preview "
          "starts. Songs you rated 1 star are left out. Volume Controls > Background Music in the game sets how loud they "
          "are.\nIt applies the next time the game starts.",
          "While paused: shown over a paused song. The whole song: shown while you play too. It holds the key to the "
          "page: whoever sees it can control the game, so mind it when you stream.",
          "The corner of the screen the QR code is in.",
          "In percent of its normal size, from 10 to 200. Smaller hides less of the game, but the phone has to be "
          "closer to read it, and may not manage at the smallest sizes."},
      .choice_values = {{{"Vocals", "Guitar", "Drums"},
                         {"Vocals", "Guitar", "Drums"},
                         {"Vocals", "Guitar", "Drums"},
                         {"Vocals", "Guitar", "Drums"},
                         {},  // the render resolution's: named by page_settings.cpp
                         {"Automatic", "Xbox 360", "Xbox Series", "PlayStation 5", "Steam Deck", "Nintendo Switch"},
                         {"Off", "On"},
                         {"Off", "On"},
                         {"Off", "On"},
                         {"Off", "On"},
                         {"Off", "Native", "Quality", "Balanced", "Performance"},
                         {"Off", "Low", "Medium", "High"},
                         {"Darker", "Slightly darker", "Default", "Slightly brighter", "Brighter"},
                         {"Game's own", "Trilinear"},
                         {"Player 1", "Player 2", "Player 3", "Player 4"},
                         {"Game's own", "Low", "Medium", "High"},
                         {"Off", "Low", "Medium", "High", "Ultra"},
                         {"On", "Off"},
                         {"On", "Off"},
                         {"On", "Off"},
                         {"On", "Off"},
                         {"Off", "FXAA", "CMAA"},
                         {"Game's own", "Sharper", "Sharpest"},
                         {"Off", "On"},
                         {"On", "Off"},
                         {"On", "Off"},
                         {"On", "Off"},
                         {"On", "Off"},
                         {"Automatic", "Off", "On", "On + Boost"},
                         {"Off", "On"},
                         {},
                         {},
                         {"Colors", "Automatic", "Xbox", "PlayStation", "Steam Deck", "Nintendo Switch"},
                         {"Color", "Color outlined", "Black outlined", "Black, white text", "Black", "Rock Band 4", "Rivals"},
                         {"Rock Band 4", "Casual"},
                         {"The guitar's own", "No effect", "Wah-wah", "Echo", "Vibe", "Chorus"},
                         {"Game's own", "Original", "Rivals", "Shuffle all", "Your library"},
                         {"Off", "While paused", "The whole song"},
                         {"Top left", "Top right", "Bottom left", "Bottom right"},
                         {}}},
      .extracting_title = "Installing the game",
      .extracting_text =
          "RB4.exe installs the game, its update and its add-ons from your packages. This takes 10 to 30 "
          "minutes. Do not close the launcher.",
      .web_group = "Remote control",
      .web_port = "Port",
      .web_port_hint = "The page's TCP port on this PC.",
      .web_port_help = "The page's TCP port on this PC, 8480 by default. Change it when another program uses it; the "
                       "phones scan the QR code again.",
      .web_port_sheet = "A number from 1024 to 65535. 8480 unless another program on this PC uses it.",
      .web_port_invalid = "A number from 1024 to 65535.",
      .web_address = "Address",
      .web_address_help = "The page's address on your network. Choose it to open the page on this PC.",
      .web_address_hint = "Opens the page on this PC.",
      .web_address_open_hint = "Type it on your phone, or choose it to open the page here.",
      .web_off = "Off",
      .web_starting = "Starting...",
      .web_failed = "Not running",
      .web_failed_hint = "Another program uses this port: choose another one.",
  };
  return kEnglish;
}

// Each Xbox-style control's use in Rock Band 4: a PlayStation 4 button in the menus, and a fret when the player
// plays a guitar (src/input/instruments.cpp).
const std::vector<GameControlGroup>& GameControlsFor(uint32_t) {
  static const std::vector<GameControlGroup> kControls = {
      {"Frets and menus",
       {
           {int(Bind::kA), "", 0x2ECC40, 0xFFFFFF, "Green fret · Cross (select)"},
           {int(Bind::kB), "", 0xE8343A, 0xFFFFFF, "Red fret · Circle (back)"},
           {int(Bind::kY), "", 0xF2C318, 0x000000, "Yellow fret · Triangle"},
           {int(Bind::kX), "", 0x2F7CF6, 0xFFFFFF, "Blue fret · Square"},
           {int(Bind::kLeftShoulder), "", 0xF5821F, 0xFFFFFF, "Orange fret · L1"},
           {int(Bind::kRightShoulder), "R1", 0x3A3F4B, 0xFFFFFF, "R1"},
       }},
      {"Strum, whammy and Overdrive",
       {
           {int(Bind::kDpadUp), "\xE2\x86\x91", 0x3A3F4B, 0xFFFFFF, "Strum up · Up", "D-pad up"},
           {int(Bind::kDpadDown), "\xE2\x86\x93", 0x3A3F4B, 0xFFFFFF, "Strum down · Down", "D-pad down"},
           {int(Bind::kDpadLeft), "\xE2\x86\x90", 0x3A3F4B, 0xFFFFFF, "Overdrive (tilt) · Left", "D-pad left"},
           {int(Bind::kLeftTrigger), "L2", 0x3A3F4B, 0xFFFFFF, "L2 · Whammy (a guitar seen as a controller)"},
           {int(Bind::kRightTrigger), "R2", 0x3A3F4B, 0xFFFFFF, "R2 · Whammy (a controller playing guitar)"},
           {int(Bind::kLStickPress), "L3", 0x3A3F4B, 0xFFFFFF, "Solo frets (with the frets) · L3"},
       }},
      {"System",
       {
           {int(Bind::kStart), "", 0x3A3F4B, 0xFFFFFF, "Options (pause)"},
           {int(Bind::kBack), "", 0x3A3F4B, 0xFFFFFF, "Touchpad"},
       }},
  };
  return kControls;
}

// A player playing drums, as RB4.exe reads a controller then (src/input/instruments.cpp: Circle red, Triangle yellow,
// Square blue, Cross green, L1 the kick, R1 held a cymbal) and the keyboard (lib_pad.cpp's ApplyKeyboardDrums, the
// same buttons' keys).
const std::vector<GameControlGroup>& GameDrumPadsFor(uint32_t) {
  static const std::vector<GameControlGroup> kPads = {
      {"Drums",
       {
           {int(Bind::kB), "", 0xE8343A, 0xFFFFFF, "Red pad"},
           {int(Bind::kY), "", 0xF2C318, 0x000000, "Yellow pad"},
           {int(Bind::kX), "", 0x2F7CF6, 0xFFFFFF, "Blue pad"},
           {int(Bind::kA), "", 0x2ECC40, 0xFFFFFF, "Green pad"},
           {int(Bind::kLeftShoulder), "", 0xF5821F, 0xFFFFFF, "Kick (Orange)"},
           {-1, "", 0xF2C318, 0x000000, "Yellow cymbal", "R1 + Triangle"},
           {-1, "", 0x2F7CF6, 0xFFFFFF, "Blue cymbal", "R1 + Square"},
           {-1, "", 0x2ECC40, 0xFFFFFF, "Green cymbal", "R1 + Cross"},
       }},
  };
  return kPads;
}

}  // namespace launcher::game
