<p align="right"><b>English</b> · <a href="README.ru.md"><b>Русский</b></a></p>

<p align="center"><img src="img/banner.png" alt="ULTRASAM" width="100%"></p>

<h3 align="center">You are V1. The hordes are Sam's.</h3>

<p align="center">
A free gameplay overhaul for <b>Serious Sam Classic: The Second Encounter</b><br>
<a href="../../releases/latest"><b>Download</b></a> ·
<a href="#install">Install</a> ·
<a href="#controls">Controls</a> ·
<a href="TECHNIQUES.md">Techniques</a>
</p>

UltraSam puts ULTRAKILL's player into a shooter from 2002. The levels, the enemies and the size of the fights are still
Serious Sam's. The movement, the guns, the arms, the style meter and healing by blood are ULTRAKILL's: rebuilt from
scratch for Sam's engine and checked against ULTRAKILL number by number.

It covers The Second Encounter's campaign, and The First Encounter's levels too if you own that game.

> **Nothing of ULTRAKILL's is in the download.** Its models, sounds and music are made on your computer from your own copy
> while the mod installs. You need both games.

<p align="center"><img src="img/shot_horde.jpg" alt="Kleers rush V1 before the temple of Karnak; a shot ricochets off a coin into a head, the style meter at SSmokin' Style" width="99%"></p>
<p align="center">
<img src="img/shot_fire.jpg" alt="Night at the castle: Kleers and a bull burst out of a wall of burning gasoline, the shotgun in hand" width="49%">
<img src="img/shot_bulls.jpg" alt="A rocket throws two bulls higher than a Mayan pyramid: FIREWORKS, EXPLODED" width="49%">
</p>
<p align="center">
<img src="img/shot_sunset.jpg" alt="The Alley of the Sphinxes at sunset: Kleers leap at V1 right out of an explosion" width="49%">
<img src="img/shot_cathedral.jpg" alt="A shot off three coins into a head, on the field before the Grand Cathedral" width="49%">
</p>
<p align="center">
<img src="img/shot_moon.jpg" alt="A Kleer in mid-leap, the moon between his horns, the Freezeframe rocket launcher in hand" width="49%">
<img src="img/shot_pyramid.jpg" alt="Sunset at the Great Pyramid: the horde comes out of the fire in black silhouettes, the Electric railcannon in hand" width="49%">
</p>

## What's inside

**Movement.** Dash, slide, slam, wall jumps, and everything players have built out of them: slam storage, dash jumps, super
slide jumps, rocket jumps. It feels like ULTRAKILL because it follows the same rules, down to the 8 ms physics step.

**Weapons.** Five slots with three weapons each. You find them where Sam used to find his.

| Slot | Weapon | Variants | Alternate version |
|:-:|---|---|---|
| 1 | Revolver | Piercer · Marksman (coins!) · Sharpshooter | the heavy revolver |
| 2 | Nailgun | Attractor · Overheat · JumpStart | the saw launcher |
| 3 | Shotgun | Core Eject · Pump Charge · Sawed-On | the Jackhammer |
| 4 | Rocket launcher | Freezeframe · S.R.S. Cannon · the flamethrower with gasoline, in the shape of Sam's own three guns | |
| X | Railcannon | Electric · Screwdriver · Malicious | |

**Arms.** The Feedbacker parries whatever Sam's enemies throw at you, and their claws too. The Knuckleblaster sends the
crowd flying. The Whiplash pulls small enemies to you, and you to the big ones.

**Style.** ULTRAKILL's meter and bonuses, plus a few that only exist because the enemies are Sam's:

| Bonus | How to get it |
|---|---|
| **OLE!** | dash out of a charging Werebull's way at the last moment |
| **SPECIAL DELIVERY** | punch a running kamikaze: he is your bomb now |
| **CHAIN REACTION** | let one kamikaze's blast take his neighbours |
| **HITCHHIKER** | drop onto an enemy's rocket and ride it |
| **FIRST CLASS DELIVERY** | ride that rocket back into whoever fired it |
| **WELCOME PARTY** | kill an enemy within a second of him teleporting in |

**Levels.** Checkpoints instead of quicksaves. A shop at the start of each level to pick your variants. ULTRAKILL's music,
calm until the fight starts, and separate tracks for the bosses. A results screen with ranks for time, kills and style.

**Sam.** He still talks. His lines are now read by SAM, a speech synthesizer from 1982.

## You need

- **Serious Sam Classic: The Second Encounter** on Steam. The setup looks for the GOG version too, but it hasn't been
  tested there yet.
- **ULTRAKILL** on Steam, installed.
- For The First Encounter's levels: **Serious Sam Classic: The First Encounter**, installed in the same Steam library.
- Windows 10 or 11, 1 GB on the game's drive and 3.5 GB of temporary space while it installs.

UltraSam is single player only.

## Install

1. Download the zip from [Releases](../../releases/latest) and unzip it anywhere.
2. Run `UltraSamSetup.exe`. It finds both games by itself; press **Install**. It takes a few minutes: that's ULTRAKILL's
   files being converted. If you don't have Serious Sam Classics Patch 1.10, the setup installs it.
3. Start the game with the **UltraSam** shortcut on your desktop.

The game has to run in OpenGL (Options → Video options → Driver).

The Second Encounter's campaign starts with **New Game**. The First Encounter's levels are in **Single Player → Custom Level →
The First Encounter**.

If Windows says it protected your PC, press **More info**, then **Run anyway**: the setup isn't signed, so Windows doesn't know
who made it. The code it is built from is in this repository.

**Update:** when a new version is out, the main menu has an **UPDATE** button. Press it, and the game downloads the new version,
closes, updates and starts again. From 1.0, or by hand: run the new setup over the old one and press **Update**. Either way your
records, checkpoints and settings stay.<br>
**Uninstall:** run the setup again and press **Uninstall**. Only UltraSam's files go.

## Controls

| | Key | | Key |
|---|:-:|---|:-:|
| Dash | `Shift` | Weapon slots | `1` `2` `3` `4` `X` |
| Slide / slam in the air | `Ctrl` | Next variant | `Q` or the slot's key again |
| Punch, parry | `F` | Fire / alternate fire | left / right mouse |
| Change arm | `G` | Restart after death | `R` |
| Whiplash | `R` | Pause, checkpoint, restart | `Esc` |

Moving, jumping and looking are Sam's own keys. Everything else can be changed in **Options → UltraSam**,
together with the screen shake, the speedometer and the number of enemies.

New to ULTRAKILL? Start with [Techniques](TECHNIQUES.md).

## Questions

**Will an ULTRAKILL update break it?** No. The files are made once, when you install. If a newer ULTRAKILL ever stops the
setup from making them, it shows how to get the version it was tested with through Steam.

**Does it change my Serious Sam?** UltraSam adds `Bin\Plugins\UltraSam.dll` and its own folders, `Mods\UltraSam` and
`Sounds\UltraSam`; it doesn't touch the game's own files. If you didn't have Classics Patch, the setup installs it too, and that
one replaces two libraries in `Bin`, `EngineGUI.dll` and `Shaders.dll`, keeping the old ones beside them with `_OG` in the name.
If you agree, the setup also lets Classics Patch's exe use 4 GB of memory. The mod's picture and mouse settings are its own: when
you quit, the game's settings file has yours again. Start the game the usual way through Steam and it is the old Sam.

**Does it go online?** Once at each start: it asks GitHub for the newest version's number, the way a browser opens a page. Nothing about
you is sent. To turn it off: **Options → UltraSam → Look for updates**.

**Other gameplay plugins?** Take them out of `Bin\Plugins` first. SeriousHL and UltraSam both want the player.

**I fell into deep water and can't swim up.** V1 doesn't swim, it walks along the bottom. Restart from the checkpoint. In
the first level's lake there is another way out, if you find what is hidden down there.

**I flew out of the map.** After half a second you are put back on the last safe ground. Speedrunners can turn that off in the
settings.

## Something broke?

Open an [issue](../../issues) and say which level it was and what you were doing. Attach `SeriousSam_Custom.log` from the game's
folder. If it is about the frame rate, attach `Mods\UltraSam\Strazh.txt` too: it holds what each second of your last game
cost.

## Who made it

UltraSam is by **kaelthxs**, a Serious Sam speedrunner, made together with Claude Code (AI). How it plays was decided and
tested by hand, in the game; the code was written with the AI.

The mod is free and stays free.

## Credits

- **ULTRAKILL**: Arsi "Hakita" Patala and New Blood Interactive. If you don't have it yet,
  [buy it](https://store.steampowered.com/app/1229490/ULTRAKILL/).
- **Serious Sam** and **Serious Engine**: Croteam.
- **[Serious Sam Classics Patch](https://github.com/SamClassicPatch/SuperProject)**: Dreamy Cecil and contributors. UltraSam is
  a plugin for it.
- **[SeriousBridge](https://github.com/animeliodas/SeriousBridge)** and **SeriousHL**: animeliodas, whose code UltraSam grew
  from, with permission.
- **SAM**, the voice: Don't Ask Software, 1982.
- Everything else that ships in the setup is listed in [THIRD_PARTY.txt](installer/THIRD_PARTY.txt).

The code is under the [GPL-2.0](LICENSE). UltraSam is a fan-made mod, not affiliated with New Blood Interactive, Hakita,
Croteam or Devolver Digital.

## Contact

Questions, ideas or just a chat: kaelthxs is on Discord, [KaelPunks](https://discord.com/invite/bUgJEfY).

If you ever feel like tossing the author a coin: [DonationAlerts](https://www.donationalerts.com/r/kaelthxs) ·
[destream](https://destream.net/live/kaelthxs/donate). It unlocks nothing: the mod is free, and everything is already in it.
