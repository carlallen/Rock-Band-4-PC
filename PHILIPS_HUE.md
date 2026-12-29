# Philips Hue

Your Hue lights can follow the song, as a Rock Band Stage Kit does. The game sends them to your Hue bridge itself, with no
other program running.

> [!WARNING]
> These lights flash, and the strobe flashes fast. Don't use them around anyone with photosensitive epilepsy.

## What you need

- **The square Hue bridge**, on the same network as your PC. The round one can't do this.
- **Hue lights that show colors.** It was tested with three Hue Play lights.

## Set it up

1. In the **Hue app**, make an **entertainment area** with the lights you want. Place them as they stand in the room: the game
   goes by their order from left to right.
2. Close **Hue Sync** if you use it. The bridge takes one program at a time.
3. In the launcher, go to **Settings → Stage Kit** and turn on **Philips Hue**.
4. Choose **Bridge**, then press the round button on your Hue bridge within a minute. This is only needed once.
5. If the bridge has more than one area, type the name of yours in **Entertainment area**. Empty is the first one.
6. Start the game and play a song.

## In a song

- **Colors:** a Stage Kit has a ring of eight places. Your lights share it from left to right, so what goes around the ring goes
  from light to light.
- **Strobe:** the lights flash white in time with the beat.
- **Between songs:** your lights go back to what they were, about four seconds after the song stops.
- **Early or late:** the bridge and the lamps take a moment, so the lights are sent 100 ms ahead of the song. To change it, open
  the Start menu in a song and go to **RB4PC Settings → Visuals → Graphics → Picture → Lights Ahead**. It is also in the main
  menu, under **RB4PC Settings → Stage and Menus**.

Hue works together with the other two choices under Stage Kit, WLED and the network broadcast.

## If the lights don't work

| Problem | Try |
|---|---|
| No bridge is found | Type its address in **Bridge address**. The Hue app shows it in the bridge's settings. |
| It is connected, but has no entertainment area | Make one in the Hue app. |
| The lights stay as they are in a song | Restart the game after changing a setting, and close Hue Sync. |
| The wrong lights follow the song | Type the name of the right area in **Entertainment area**. |
| The order is wrong | Place the lights in the Hue app as they stand in the room. |
| Still nothing | Look for `hue` in the newest file in `logs`, next to the game. |

The bridge's two keys are saved in `rb4_options.toml`, next to the game. Don't share that file.
