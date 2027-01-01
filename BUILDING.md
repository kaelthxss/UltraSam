# Building UltraSam

You only need this to change the mod. To play it, take the zip from [Releases](../../releases/latest).

## The plugin (`UltraSam.dll`)

It is a [Serious Sam Classics Patch](https://github.com/SamClassicPatch/SuperProject) plugin, C++, 32-bit.

You need Windows, Visual Studio 2022 (or its Build Tools) with C++ and the v143 toolset, and Git with Git Bash.

```
git clone --recurse-submodules https://github.com/kaelthxss/UltraSam.git
git clone --branch 1.9.4 --recurse-submodules https://github.com/SamClassicPatch/SuperProject.git
bash UltraSam/plugin/build.sh
```

The result is `UltraSam/plugin/dist/Release_TSE107/UltraSam.dll`. Put it into the game's `Bin\Plugins`. If Classics Patch's
folder is somewhere else, name it in `SUPERPROJECT`.

`SeriousBridge` inside is animeliodas's own repository, at the commit UltraSam is built with: it hooks the player's movement in
Sam's engine.

The DLL alone shows nothing of ULTRAKILL's: install the released version first, so that the models, sounds and music are
there.

| Folder | What's in it |
|---|---|
| `plugin/Source/Movement` | V1's movement: the rules (`UkRules`) and their place in Sam's engine (`UsMove`) |
| `plugin/Source/Weapons` | the guns, the arms, coins, rockets, explosions, the shop |
| `plugin/Source/Combat` | damage, blood, bosses, knockback, the enemies' shots |
| `plugin/Source/Hud`, `Feel`, `Viewmodel` | the HUD and style, sounds, particles, music, menus, the drawing of the guns |
| `plugin/Source/Game` | levels: checkpoints, ranks, water, out of bounds |
| `plugin/Source/Input`, `Speed` | keys and the mouse, what makes it all fast |
| `plugin/Source/Update` | the update from the main menu |
| `plugin/*.txt` | tables you can edit: music by level, bosses, checkpoints, ranks |

## The setup (`UltraSamSetup.exe`)

Python 3.13 with `UnityPy`, `numpy`, `Pillow` and `pyinstaller`:

```
python installer/build_release.py --dll plugin/dist/Release_TSE107/UltraSam.dll
```

It also needs three things it doesn't download by itself: Classics Patch 1.10's official zip, an ffmpeg build, and the robo-voice's
sounds (take them from a release: `payload/Sounds/UltraSam/Quotes`). Its `--help` says where it looks for them.

The main menu's **UPDATE** reads `latest.txt` from the newest release here and takes only what my key signed (`Key.h` has its public
half, `Release.cpp` says what's in the file). If you put out a version of your own, give it your own page in `Update.cpp` and your own
key: with mine in it, it would offer my next version instead of yours.

`tools/` has the converters the setup runs on the player's computer. They read ULTRAKILL's files from the player's copy and
write them in Serious Sam's formats. Please keep it that way: no pull request with game files in it can be taken.
