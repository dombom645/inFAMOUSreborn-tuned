<h1 align="center">inFAMOUSreborn Tuned</h1>

<p align="center">
  <b>inFamous (PlayStation 3, 2009) as a native Windows program, tuned for speed.</b><br>
  A fork of <a href="https://github.com/whompay/inFAMOUSreborn">inFAMOUSreborn</a> by whompay and contributors.
</p>

<p align="center">
  <a href="https://github.com/dombom645/inFAMOUSreborn-tuned/releases"><b>Download</b></a> ·
  <a href="#install">Install</a> ·
  <a href="#performance">Performance</a> ·
  <a href="#whats-different">What's different</a> ·
  <a href="#playing">Playing</a> ·
  <a href="https://github.com/dombom645/inFAMOUSreborn-tuned/issues">Report a problem</a>
</p>

![Cole on a roof above the train tracks at sunset](docs/top.jpg)

The game's PowerPC (PPU) and SPU code is statically recompiled to x86-64 C/C++ with
[ps3recomp](https://github.com/sp00nznet/ps3recomp), so it runs as a normal Windows program and not in an emulator. The port itself
is the work of whompay and contributors. This version builds on it and is published with the developer's permission.

> [!IMPORTANT]
> **You need your own copy of the game.** You build the game yourself, on your own PC, from that copy. The game and its data files are
> not included here; the patches quote parts of its translated code, the subtitles for the TV broadcasts are the words spoken in them,
> and the pictures on this page show the game.

> [!NOTE]
> **This is a test version, and the whole game has not been tested yet.** So far the story up to the second island has been completed,
> with all of the side missions on the first island done, on an Evil playthrough. Later missions may have unknown problems. A Good
> playthrough has not been verified yet and may reveal issues. If you find a problem, please report it
> [here](https://github.com/dombom645/inFAMOUSreborn-tuned/issues), not in the original repository, and say which mission you were in.

The newest version is **test version 6**. What is new and what was fixed in each version is on the
[download page](https://github.com/dombom645/inFAMOUSreborn-tuned/releases).

## Performance

Measured on the test PC: Ryzen 7 5700X3D (8 cores), RTX 4060 Ti, Windows 10. Other PCs will see other numbers.

Average frame rate over the same lap around the plaza on the first island, at 1080p, without upscaling and without a frame rate limit, with the
default detail (1.5x). All versions ran the same route with the same settings and the same save.

| Version | Average | Slowest 1% of the frames |
|---|---:|---:|
| Original port (17 November 2026) | 38 fps | 15 to 30 fps |
| Test version 5.5 | 154 fps | 74 fps |
| **Test version 6** | **181 fps** | **78 fps** |

**CPUs with fewer cores.** The same lap with a part of this CPU switched off for the game. A real older CPU will be slower, because this one
has 96 MB of cache.

| Cores / threads | Test version 5.5 | Test version 6 | Gain |
|---|---:|---:|---:|
| 8 / 16 | 154 fps | **181 fps** | +18% |
| 6 / 12 | 137 fps | **160 fps** | +16% |
| 4 / 8 | 98 fps | **120 fps** | +22% |
| 4 / 4 | 78 fps | **105 fps** | +35% |

**A heavy place.** The Warren at 1080p with the most detail (16 city blocks, 3x detail and shadow distance) while the camera turns.

| Cores / threads | Test version 5.5 | Test version 6 | Gain |
|---|---:|---:|---:|
| 8 / 16 | 183 fps | **214 fps** | +17% |
| 4 / 4 | 93 fps | **126 fps** | +36% |

Other places can gain less.

**4K.** The plaza lap with test version 6. The game is light on the graphics card, so DLSS and DLAA give a better picture here, not more
speed: they cost time of their own.

| | Average |
|---|---:|
| 4K, no upscaling | 176 fps |
| 4K, DLSS Quality | 128 fps |
| 4K, DLAA | 105 fps |

## What's different

Compared with the original port before it took over test version 5.5 of this fork as its version 1.2.

### Sharper picture

| The PS3's settings at 720p | Maximum at 4K |
|---|---|
| ![The PS3's settings at 720p](docs/look-ps3.jpg) | ![The Maximum preset at 4K](docs/look-maximum.jpg) |

**Graphics presets** go from Minimum to Maximum, with the look of the PS3 game as **Default (PS3)**. Everything can also be set one by
one, in the launcher or while you play, and you see the change right away. This version starts with Detail Distance at 1.5x like the
original port, one step above the PS3 game, so the preset says Custom at first.

| Setting | What it does |
|---|---|
| **Detailed City Blocks** | 8 to 16 blocks around you in full detail instead of blurry stand-ins ([picture below](#more-of-the-city)) |
| **Shadow Quality, Shadow Distance** | Up to 8 times finer shadows, and sharp ones up to 3 times as far away ([picture below](#finer-shadows)) |
| **Distance Blur** | The blur and the haze in the distance, as in the original, without the haze, or off |
| **Detail Distance** | Things keep their full detail up to 3 times as far away |
| **Ambient Occlusion** *(new in 6)* | Darkens corners and the places where things stand close together. Off by default |
| **Anti-Aliasing** *(new in 6)* | FXAA or SMAA for smoother edges, for when you don't use DLSS or FSR 3. Off by default |
| **Effects Resolution** *(new in 6)* | Smoke, fire and glow at the resolution the game renders at instead of 512x288. Off by default |
| **Upscaling** | FSR 1.0 is built in. DLSS, DLAA and newer FSR can be [added from the launcher](#dlss-and-fsr-optional) |
| **Skip Covered Scenery** | Scenery that stands fully behind buildings is not drawn, which raises the frame rate when the CPU is the limit. On by default |

#### More of the city

The original keeps the 8 nearest blocks in full detail and shows blurry stand-ins behind them. Up to 16 are possible now. It costs
frame rate, most of all from high up.

![Before and after: 8 detailed city blocks as in the original, and 16](docs/city-blocks.webp)

Full size: [8 blocks](docs/city-blocks-8.jpg), [16 blocks](docs/city-blocks-16.jpg)

#### Finer shadows

| Original | Ultra, Shadow Distance 3x |
|---|---|
| ![Shadows of the railway on the street, original](docs/shadows-original.jpg) | ![The same shadows with Ultra](docs/shadows-ultra.jpg) |

### Sharper HUD, menus and maps

They are drawn at the full output resolution, with DLSS and FSR too, and the map symbols have been redrawn in the original look. If
you would like the old icons back, turn off **Map Icons** in the Graphics settings.

| Original, at 4K | Now, at 4K |
|---|---|
| ![The minimap of the original](docs/map-original.jpg) | ![The sharper minimap](docs/map-redrawn.jpg) |

### TV broadcasts in the corner

Inspired by inFamous 2: when the news or the TV Jacker come on a TV near you, the broadcast is also shown in the top right corner, so
you can keep walking. Its sound is centered then, instead of coming from a point in the game world. Ads and cartoons stay on the TVs.
The setting **TV Broadcasts** switches back to the original way.

![The TV Jacker in the top right corner, with a subtitle](docs/tv-corner.jpg)

With the game in English there are subtitles for these broadcasts too, which the original does not have; the game's own **Subtitles**
option turns them on and off. They were transcribed with a speech recognition program and reviewed by hand, so there may still be wrong
words or problems with the timing. The text is in `infamous-recomp\tv_subs\en.txt`.

### A screen for saving and loading

In the style of the PS3's, instead of a Windows box. The chosen save shows its picture, date, size and how far it is. The colours
follow your karma, blue for good and red for evil, and the light around each save shows which side that save is on.

![The save screen](docs/saves.jpg)

New saves get a picture of the moment you paused; older ones show the game's logo until you save over them. You can delete a save there
too, and it always asks first.

### Button icons for your controller

DualShock 3 and 4, DualSense, Xbox 360, One and Series, and Switch Pro. The game picks the set by itself, or you choose one under
**Settings**, **Controls**. Button mods are prioritized.

![The seven sets of button icons](docs/button-icons.png)

They are not official icons: we drew them ourselves and tried to stay close to the style of the original game.

### One launcher

It installs the game and then starts it, with pages for settings, [picture mods](#picture-mods-optional), saves with backups, and
updates.

![The launcher](docs/launcher.png)

### Also

- **Low Latency:** the picture follows the controller sooner, with NVIDIA Reflex as an extra choice on cards that have it.
- **Even frame pacing** with a frame rate limit, up to 240 fps.
- **Parkour Grab Search:** how often the game looks for something to grab while Cole is in the air. Fewer searches save CPU time in
  jumps. The default is every frame, as in the original port. If something feels off, try 30 or 60.
- **Controller:** dead zones and camera acceleration can be set.
- **Skip intro**, if you don't want to see the logos every time.
- **More discs:** the US disc and the Polish and Russian ones work too, not only `BCES00220`.
- While its window is minimized or another window is in front, the game runs on at 30 fps, so that it takes less from the PC.

## Install

> [!TIP]
> **Already have an earlier version?** You don't need the file again. Start the game's launcher and use **Updates**. Your saves,
> settings and mods stay.

1. Download **inFamous.exe** from the [Releases page](https://github.com/dombom645/inFAMOUSreborn-tuned/releases) and start it.
   Windows may warn about an unknown publisher, because the program is not signed.
2. Follow the pages: it checks for Python and the C++ build tools (and can install them for you), asks for your own
   copy of the game (a disc image or a game folder) and where to install.
3. It builds the game on your PC, which took about 8 minutes on the test PC and takes longer on slower ones. If
   something interrupts it, start it again and it continues where it stopped.

From then on **inFamous.exe** is the game's launcher: **Play**, **Settings**, **Mods**, **Saves** and **Updates**. An installation made with
the original version's Setup is separate. Install this version into its own folder.

<details>
<summary>Install without the window</summary>

Download this repository (**Code**, then **Download ZIP**), unpack it where the game should live and run

```bat
installer\bin\infamous-installer.exe install --root . --game "D:\Dumps\inFamous"
```

</details>

### Requirements

| | |
|---|---|
| **Game** | Your own disc dump: European `BCES00220`, Polish `BCES00591`, Russian `BCES00609` or US `BCUS98119` (disc versions 1.00 and 2.00) |
| **Windows** | 10 or 11, 64-bit |
| **Graphics card** | Direct3D 12 |
| **CPU** | With AVX2: Intel Core since 2013 or any AMD Ryzen. Many Pentium and Celeron models do not have it |
| **Memory and disk** | 16 GB of RAM and about 12 GB of free disk space |
| **Tools** | [Python 3.10+](https://www.python.org/downloads/) and the [Visual Studio Build Tools](https://visualstudio.microsoft.com/downloads/) 2022 or 2026, with **Desktop development with C++** and **C++ Clang Compiler for Windows**. The launcher can install both for you |
| **[RPCS3](https://rpcs3.net)** | Only if your `PS3_GAME\USRDIR` has `EBOOT.BIN` but no decrypted `EBOOT.elf` |

- The US release has been tested less than the European one. The Polish disc should hold the same program as `BCES00220`, but nobody has
  confirmed it with this port yet.
- Without AVX2 (SSE4.1 is still needed) the installer builds a slower, **experimental** version by itself. On the test PC it reached 70
  to 80% of the normal frame rate. Nobody has tried it on a real older CPU yet, so a report either way helps.

### Updating

Open **Updates** in the launcher. It downloads only what changed and builds only the affected parts again. Your saves, settings and
mods stay. **Repair** on the same page builds what is missing or damaged again. `Update inFamous.cmd` in the install folder updates
without the window.

## Playing

Start **inFamous.exe** and press **Play**. The first start prepares the shaders, so it takes a little longer. Controllers work as on the
console, and keyboard and mouse are supported. `inFamous.exe --play` or `Play inFamous.cmd` starts the game straight away.

| Key | |
|---|---|
| **F1** | Frame rate; a second press shows details (a graph of the frame times, the slowest 1% and 0.1%, graphics card, memory and CPU use), a third hides it |
| **F10** | Trainer: God Mode, Infinite Energy, Refill Health, Max Health x2/x5/x10, Add XP, Karma +/-, Kill Enemies / Civilians, Super Speed and Player Model (play as Zeke, Trish, Kessler, Alden or John). `TRAINER=0` turns it off |
| **F11** | Full screen |
| **F12** | Settings, without the pause menu |
| **F3** to **F9** | Test keys that are still active: F4, F5, F6 and F8 change how the city is drawn, and F3, F7 and F9 write test recordings into the game folder. If part of the city disappears after pressing **F4**, press it twice more |

**Settings** are in the launcher and in the game's pause menu, both saved to `settings.ini`. If the frame rate often drops for a moment,
try **Graphics Memory** on Reserved (Settings, Video).

![The settings in the game](docs/settings.jpg)

**Saves:** to save or load in the game, open the pause menu and choose **Saved Data**. Saves deleted there are moved to the folder
`savedata_deleted` next to your saves, so a mistake can be undone by hand. **Saves** in the launcher shows how far each save is, makes
backups, restores them and copies saves from another install of this port. Saves that are replaced are backed up first. Backups are in
`infamous-recomp\gamedata\save-backups`.

## Picture mods (optional)

Mods for the PS3 game that replace pictures work here: other button prompts, a recoloured HUD, new clothes for Cole. You
can recognise them by a `texture_patches` folder inside. They belong to their authors and are not included.

1. Open **Mods** in the launcher, press **Add a mod...** and choose the file you downloaded.
2. Switch it on or off there and press **Play**.

In the game, every mod also has a row in the **Mods** tab of the settings, where you can switch it on and off while playing. If two mods
replace the same picture, the upper one is shown. No game file is changed.

<details>
<summary>Unpack a mod yourself</summary>

Put it into a folder of its own in `mods` in your inFamous install folder (**Open mods folder** creates it), and press **Refresh**:

```
inFamous\
  mods\
    Some Mod\
      mod.json
      texture_patches\
  infamous-recomp\
  ps3recomp\
  ...
```

</details>

<details>
<summary>If a picture is missed or lands in the wrong place</summary>

The game finds the picture a mod replaces by comparing the two. That works well for recoloured and partly redrawn pictures; one that
looks nothing like the original can be missed or land in the wrong place. The game's Mods tab shows how many were found.

A text file `mods\places.txt` can correct it, one line per picture: the pack, the place in the mod's file name and the right place in
this version, for example `core.xpp 04ebb080 04f261a0`. `shadercache\picmods.txt` in `infamous-recomp` lists what was found.

</details>

- With other button prompts, the lines on the game's Controls page keep their places from the PlayStation 3 controller, so a
  few of them point at the wrong part.
- Mods that replace whole `.xpp` files (new models, for example) do not work.

## DLSS and FSR (optional)

FSR 1.0 is built in. DLSS / DLAA and newer FSR are not part of this port, because their files belong to NVIDIA and AMD, but the
launcher can add them:

1. In the launcher, open **Settings**, **Video**, **Upscaling** and pick an option marked
   **(download)**.
2. The launcher shows the license of NVIDIA or AMD, what will be downloaded and what your graphics card needs.
   Nothing is downloaded until you click **I agree, download**.
3. It then gets only the files the game needs from the official GitHub page of NVIDIA (about 60 MB) or AMD (about 55 MB),
   checks them, builds the game again and switches the option on. The build takes some minutes. Updates keep the files.

| | Needs |
|---|---|
| **DLSS / DLAA** | An NVIDIA RTX graphics card |
| **FSR 3.1** | Any modern graphics card (NVIDIA, AMD or Intel) |
| **FSR 4** | A Radeon RX 9000 card; other cards get FSR 3.1 automatically |

After that the options are also in the game: pause, then **Settings**, then the **Video** tab. Changes apply right away.

Frame generation is not included. DLSS and FSR 3.1 were tested for a short time on an RTX 4060 Ti; FSR 4, and AMD and Intel cards,
have not been tested. Please report problems.

## For developers

<details>
<summary>How it works</summary>

| Path | Contents |
|---|---|
| `ps3recomp` | The recompiler toolkit and runtime: PPU and SPU lifters, HLE system libraries, RSX on Direct3D 12, audio and input |
| `infamous-recomp` | The inFamous-specific parts: program entry, game stubs and fixes, asset tools |
| `installer` | The installer: reads the disc, regenerates the code from your game, applies `installer/base-patches`, runs this version's passes, builds |
| `installer/infamous.toml` | Everything about the game and the port: pipeline steps, generated files, build and launch settings |
| `installer/base-patches` | The original port's patches for the lifted code, and the hashes of its files |
| `installer/generated.lock`, `generated-us.lock` | Hashes of the finished generated files, European and US release |
| `infamous-recomp/spu/*/native.h`, `infamous-recomp/main_*.h` | Hand-written replacements for the heaviest parts of the game code |

</details>

<details>
<summary>Building the installer</summary>

```bat
cd installer
cargo build --release
```

This makes `infamous-launch.exe` (the launcher, published as `inFamous.exe`) and `infamous-installer.exe` (the command-line
tool behind it). See [installer/README.md](installer/README.md) for every step and the maintainer commands.

</details>

## Contributors

- [dombom645](https://github.com/dombom645), who makes this fork.
- [Drakfix](https://github.com/Drakfix), who fixed:
  - scenes that were much too bright, and the pink line around movies
  - crackling in loud scenes, and music that stayed silent at high frame rates
  - controllers, keyboard and mouse not working right after the start on some PCs
  - skipped cutscenes on the US disc, and green or wrong textures on some starts
  - the helicopter in "Hunt for the Ray Sphere" that was missing at high frame rates, and the flickering plane over the first roof
  - the first mission skipping the shockwave with more than 8 detailed city blocks
  - a thread left over by every save that is loaded, and blank Russian message boxes
  - Setup with older versions of Visual Studio 2022, and when it adds missing parts to it

  Drakfix also found that the graphics code reserved far more room than it used at long draw distances, and that the game runs out
  of room for its drawing commands there.
- [AletheiaXeno](https://github.com/AletheiaXeno), who found the cause of a crash in heavy fights.

## Credits

- [whompay and the contributors of inFAMOUSreborn](https://github.com/whompay/inFAMOUSreborn), who made the port this fork is based on.
- [ps3recomp](https://github.com/sp00nznet/ps3recomp) by sp00nznet and
  contributors (see [ps3recomp/CONTRIBUTORS.md](ps3recomp/CONTRIBUTORS.md)).
- [RPCS3](https://rpcs3.net), used to decrypt the game executable.
- The subtitles were made with [Whisper](https://github.com/openai/whisper) by OpenAI, then corrected by hand.
- The controller icons use the font [Libre Franklin](https://github.com/googlefonts/Libre-Franklin) (SIL Open Font License,
  [text](infamous-recomp/tools/fonts/OFL.txt)).
- DLSS is technology of NVIDIA, FSR of AMD. Neither company is connected with this project.
- Sucker Punch Productions, for the game.
- [Lorenzo Aiello](https://github.com/aiellolorenzo23) and [ibrahimpuri](https://github.com/ibrahimpuri), who supported the original project.
