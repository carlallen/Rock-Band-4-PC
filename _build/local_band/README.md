# Local Band (put aside 2026-12-27)

Online friends as local players of the host's game, for Rockudrama, Play a Show and Tour. It is not in the build:
online shows are made another way now (`../online/docs/PROTOCOL.md`, "Play a Show"). Nothing in this folder is read by
`build_all.ps1`.

| | |
|---|---|
| `patches\` | The game's part, patches 0208, 0209, 0211 and 0212. They apply in this order on top of 0210 |
| `launcher-and-online.patch` | The switch in the launcher's Online tab, the server's part (`band.mjs`), the Steam tunnel's higher send rate and the notes on how it works (`DESIGN.md`) |

To put it back: move the four patches into `_build\patches`, and in the project's folder run
`git apply _build/local_band/launcher-and-online.patch`. Later changes to the same files may have to be merged by hand.

Where it was left: two PCs joined and saw the picture. The picture was slow, a friend who came late was there twice, and
the picture stayed on during songs. 0211 and 0212 change all three, and have not been tried on two PCs.
