# Trying steam_host and steam_join without Steam (Linux)

`fake_steam_api.cpp` is a stand-in for Valve's library: the same functions, with "friends" that are processes of this PC
that share a folder. It says nothing about the real Steam, only about the tunnel, the scripts and the launcher.

    cmake --build <build folder> --target fake_steam_api      # makes <build folder>/fake/libsteam_api.so

Copy it next to `steam_host` and `steam_join`, and give each player's programs:

| Variable | |
|---|---|
| `FAKE_STEAM_DIR` | The folder that the players share |
| `FAKE_STEAM_ID` | This player's number (7 digits or more) |
| `FAKE_STEAM_FRIENDS` | The friends' numbers, with commas between |
| `FAKE_STEAM_INVISIBLE` | Set: this player is invisible |

Two players need two network namespaces, as both use the same ports: `unshare -rn`, then `ip link set lo up`.
**Never ship it:** a package must not have a `libsteam_api.so`.
