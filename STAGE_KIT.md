# Stage Kit

Rock Band's Stage Kit was a ring of colored lights, a strobe and a fog machine that followed the song. Rock Band 4 PC can
do the same with lights of your own, in two ways:

- **[WLED](#wled):** the game lights an LED strip itself. All you need is a cheap controller and a strip.
- **[StageKitPied](#stagekitpied):** the game sends the Stage Kit's commands over your network, to a Raspberry Pi or any
  other program that understands them.

Both are in the launcher under **Settings → Stage Kit**, and you can use both at once. Changes apply the next time the game
starts.

> [!WARNING]
> These lights flash, and the strobe flashes fast. Don't use them around anyone with photosensitive epilepsy.

## The lights

A Stage Kit has 33 lights: a ring of eight in each of four colors, and a strobe.

| | Lights |
|---|---|
| 🟥 Red | R1 to R8 |
| 🟩 Green | G1 to G8 |
| 🟦 Blue | B1 to B8 |
| 🟨 Yellow | Y1 to Y8 |
| ⬜ Strobe | one light |

The numbers go around the ring, so a pattern that spins lights R1, R2, R3 and so on.

## WLED

### What you need

- **An ESP32 LED strip controller that runs [WLED](https://kno.wled.ge/).** Search for "ESP32 LED light strip controller". Many come
  with WLED installed.
- **One WS2812B strip.** The example below uses 144 LEDs.
- **A 5V power supply.** For 144 LEDs, 10A covers every LED at full white.

> [!CAUTION]
> WS2812B strips run on **5V**. Most of these controllers accept 5V to 24V and pass it straight to the strip, so a 12V supply
> will destroy a WS2812B strip. To use 12V, buy a 12V strip such as WS2815, and choose that type in WLED.

### Wire it

Turn the power off first, and check the labels on your own controller, since they vary.

| Power supply | Controller | Strip |
|---|---|---|
| 5V | V+ in, V+ out | 5V |
| GND | GND in, GND out | GND |
| | Data | DIN |

Connect the controller to the strip's **input** end. The arrows printed on the strip point away from it.

### Set up WLED

1. Join WLED to the same network as your PC, and note its IP address.
2. In **Config → LED Preferences**, choose your strip's type and data pin, and set its length. WLED starts with 30 LEDs,
   so a longer strip stays partly dark until you change it.
3. On the same page, set the current limit to what your power supply can give.
4. In **Config → Sync Interfaces**, check that **Receive UDP realtime** is on, as it is by default.

If red and green are swapped, change the color order in LED Preferences.

### Set up the launcher

In **Settings → Stage Kit**:

1. Turn on **WLED**.
2. Type its **IP address**. Reserve the address in your router so it doesn't change.
3. Turn on **Automatically turn on/off** if you want the strip on when the game starts, and off when you are back in the
   launcher.
4. Open **Colors and LEDs** to choose which LEDs show each light.

Between songs, the strip goes back to its own WLED effect.

### The 256 LED limit

The game uses WLED's **WARLS** protocol, which can only reach 256 LEDs. They must be the **first 256** connected to WLED. A
longer strip works, but the game can't light anything after LED 256.

### Example: 144 LEDs

This is a real setup. Each colored light has four LEDs, in two pairs, so every part of the strip has all four colors. The
strobe has the pairs in between. Every square is one LED, from the start of the strip to its end:

| LEDs | | | | | | | | | |
|---|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| **1–18** | 🟥🟥<br>R1 | 🟩🟩<br>G1 | 🟦🟦<br>B1 | 🟨🟨<br>Y1 | 🟥🟥<br>R1 | 🟩🟩<br>G1 | 🟦🟦<br>B1 | 🟨🟨<br>Y1 | ⬜⬜<br>Strobe |
| **19–36** | 🟥🟥<br>R2 | 🟩🟩<br>G2 | 🟦🟦<br>B2 | 🟨🟨<br>Y2 | 🟥🟥<br>R2 | 🟩🟩<br>G2 | 🟦🟦<br>B2 | 🟨🟨<br>Y2 | ⬜⬜<br>Strobe |
| **37–54** | 🟥🟥<br>R3 | 🟩🟩<br>G3 | 🟦🟦<br>B3 | 🟨🟨<br>Y3 | 🟥🟥<br>R3 | 🟩🟩<br>G3 | 🟦🟦<br>B3 | 🟨🟨<br>Y3 | ⬜⬜<br>Strobe |
| **55–72** | 🟥🟥<br>R4 | 🟩🟩<br>G4 | 🟦🟦<br>B4 | 🟨🟨<br>Y4 | 🟥🟥<br>R4 | 🟩🟩<br>G4 | 🟦🟦<br>B4 | 🟨🟨<br>Y4 | ⬜⬜<br>Strobe |
| **73–90** | ⬜⬜<br>Strobe | 🟥🟥<br>R5 | 🟩🟩<br>G5 | 🟦🟦<br>B5 | 🟨🟨<br>Y5 | 🟥🟥<br>R5 | 🟩🟩<br>G5 | 🟦🟦<br>B5 | 🟨🟨<br>Y5 |
| **91–108** | ⬜⬜<br>Strobe | 🟥🟥<br>R6 | 🟩🟩<br>G6 | 🟦🟦<br>B6 | 🟨🟨<br>Y6 | 🟥🟥<br>R6 | 🟩🟩<br>G6 | 🟦🟦<br>B6 | 🟨🟨<br>Y6 |
| **109–126** | ⬜⬜<br>Strobe | 🟥🟥<br>R7 | 🟩🟩<br>G7 | 🟦🟦<br>B7 | 🟨🟨<br>Y7 | 🟥🟥<br>R7 | 🟩🟩<br>G7 | 🟦🟦<br>B7 | 🟨🟨<br>Y7 |
| **127–144** | ⬜⬜<br>Strobe | 🟥🟥<br>R8 | 🟩🟩<br>G8 | 🟦🟦<br>B8 | 🟨🟨<br>Y8 | 🟥🟥<br>R8 | 🟩🟩<br>G8 | 🟦🟦<br>B8 | 🟨🟨<br>Y8 |

This is what **Colors and LEDs** has until you change it, so a strip of 144 LEDs needs no typing:

| | 🟥 R | 🟩 G | 🟦 B | 🟨 Y |
|---|---|---|---|---|
| **1** | `1,2,9,10` | `3,4,11,12` | `5,6,13,14` | `7,8,15,16` |
| **2** | `19,20,27,28` | `21,22,29,30` | `23,24,31,32` | `25,26,33,34` |
| **3** | `37,38,45,46` | `39,40,47,48` | `41,42,49,50` | `43,44,51,52` |
| **4** | `55,56,63,64` | `57,58,65,66` | `59,60,67,68` | `61,62,69,70` |
| **5** | `75,76,83,84` | `77,78,85,86` | `79,80,87,88` | `81,82,89,90` |
| **6** | `93,94,101,102` | `95,96,103,104` | `97,98,105,106` | `99,100,107,108` |
| **7** | `111,112,119,120` | `113,114,121,122` | `115,116,123,124` | `117,118,125,126` |
| **8** | `129,130,137,138` | `131,132,139,140` | `133,134,141,142` | `135,136,143,144` |

**Strobe:** `17,18,35,36,53,54,71,72,73,74,91,92,109,110,127,128`

For another strip, type your own there, or close the launcher and change the `rb4_wled_leds` line in `rb4_options.toml`,
next to the game. The layout above, as that line has it:

```toml
rb4_wled_leds = "1+2+9+10,3+4+11+12,5+6+13+14,7+8+15+16,19+20+27+28,21+22+29+30,23+24+31+32,25+26+33+34,37+38+45+46,39+40+47+48,41+42+49+50,43+44+51+52,55+56+63+64,57+58+65+66,59+60+67+68,61+62+69+70,75+76+83+84,77+78+85+86,79+80+87+88,81+82+89+90,93+94+101+102,95+96+103+104,97+98+105+106,99+100+107+108,111+112+119+120,113+114+121+122,115+116+123+124,117+118+125+126,129+130+137+138,131+132+139+140,133+134+141+142,135+136+143+144,17+18+35+36+53+54+71+72+73+74+91+92+109+110+127+128"
```

### Your own layout

- **LED numbers start at 1**, the first on the strip.
- **Several LEDs for one light:** `1,2,9,10`, or a range such as `8-11`.
- **No LEDs for a light:** leave its field empty.
- **One LED for several lights:** it mixes their colors.
- **Reset** brings back the layout for 144 LEDs above.
- **Darker colors make dimmer lights:** `800000` is red at about half.

## StageKitPied

[StageKitPied](https://github.com/Blasteroids/StageKitPied) runs on a Raspberry Pi and lights an SK9822 strip. It was made for the
Xbox 360, but it also listens to [RB3Enhanced](https://github.com/RBEnhanced/RB3Enhanced), a Rock Band 3 mod. Rock Band 4 PC sends the
same commands, so follow StageKitPied's directions for RB3Enhanced:

1. Build the LED array as [its readme](https://github.com/Blasteroids/StageKitPied#readme) describes. You don't need a Stage Kit or the
   USB adapter.
2. Set up `lights.ini` as its **RB3Enhanced** section says: turn on RB3E mode and keep port `21070`.
3. Skip the part about RB3Enhanced's `rb3.ini`. Instead, turn on **Broadcast on the network** in the launcher, under
   **Settings → Stage Kit**.
4. Run StageKitPied, then start the game.

**Send to** can stay empty, which sends the commands to your whole network. If StageKitPied gets nothing, type the Raspberry
Pi's address there, as some routers don't pass broadcasts on.

Songs with fog cues send those too.

## If the lights don't work

| Problem | Try |
|---|---|
| Nothing lights up | Restart the game after changing a setting. Check the address, and that the PC and the lights are on the same network. |
| WLED works, but not with songs | Turn on **Receive UDP realtime** in WLED. |
| Only the start of the strip lights up | Set the strip's length in WLED's LED Preferences. |
| Everything is one LED off | Count from 1 in **Colors and LEDs**, not 0. |
| Colors are swapped | Change the color order in WLED's LED Preferences. |
| Lights flicker between two pictures | Another program is lighting the same device. Turn it off there. |
| Still dark | Look for `stage kit` in the newest file in `logs`, next to the game. |
