# Mini Universe Lab

New effects for the **M-VAVE Mini Universe** pedal, an app to install them, and all you need to make your own.

![The app](docs/app.png)

**Unofficial, and at your own risk.** This replaces the pedal's firmware. It may end your warranty, and a firmware change can always go wrong. The app saves a full copy of your pedal first, so you can go back.

## Six firmwares, nine positions each

| | | |
| --- | --- | --- |
| **Mini Universe Lab** | Plate, Hall, Room, Spring, Nebula, Wow & Flutter, Drive, Delay, Modulation | [manual](library/mini-universe-lab-1.0/manual.md) · [cheat sheet](library/mini-universe-lab-1.0/cheatsheet.png) |
| **Masquerade** | your guitar plays organs, strings, keys, bells and synths, chords included | [manual](library/masquerade-1.0/manual.md) · [cheat sheet](library/masquerade-1.0/cheatsheet.png) |
| **Night Shift** | a band that follows your tempo and chords | [manual](library/night-shift-1.0/manual.md) · [cheat sheet](library/night-shift-1.0/cheatsheet.png) |
| **Furnace** | nine kinds of saturation, with a noise gate | [manual](library/furnace-1.0/manual.md) · [cheat sheet](library/furnace-1.0/cheatsheet.png) |
| **Terrarium** | a living looper: phrases repeat, mutate and die | [manual](library/terrarium-1.0/manual.md) · [cheat sheet](library/terrarium-1.0/cheatsheet.png) |
| **Matter** | your guitar makes strings, metal, glass, pipes, skins and ice ring | [manual](library/matter-1.0/manual.md) · [cheat sheet](library/matter-1.0/cheatsheet.png) |

**Only Mini Universe Lab has been played on a real pedal.** The other five have passed tests on a computer and nothing more. If one of them failed badly enough to break USB, you might not get another firmware onto the pedal without opening it. Try them in the plugin first.

## Hear them in your DAW

![The plugin](docs/plugin.png)

For Windows, the [release](https://github.com/mtyas/mini-universe-lab/releases/latest) has one plugin with all six firmwares, as **CLAP** and **VST3**. It runs the same sound code as the pedal. Unpack `MiniUniversePlugin-windows.zip` and copy one of them:

- `MiniUniverse.clap` to `C:\Program Files\Common Files\CLAP`
- the whole folder `MiniUniverse.vst3` to `C:\Program Files\Common Files\VST3`

## Install it on your pedal

1. Download the app from the [latest release](https://github.com/mtyas/mini-universe-lab/releases/latest) and unpack it.
2. Turn your amp off. Connect the pedal to the computer by USB.
3. Choose a firmware and press **Install on the pedal**.
4. When it says finished, unplug the pedal, wait 5 seconds and plug it in again.

If it stops halfway, leave the pedal connected and powered, and press the button again.

The app is also a library: it keeps every firmware with its manual and cheat sheet, finds new ones online, takes your own files, and lists your backups.

### Your computer will warn you

The app isn't signed, because certificates cost money. Each download's checksum is in `SHA256SUMS.txt`.

- **Windows:** choose *More info*, then *Run anyway*.
- **Mac:** open it once, then allow it in *System Settings, Privacy & Security*. Apple silicon and Intel have separate downloads.
- **Linux:** needs `pkexec`, which most desktops have.

It asks for administrator rights only while it reads or writes the pedal.

## What has been tested

| | |
| --- | --- |
| Mini Universe Lab | on one pedal, in real use |
| **The other five firmwares** | **on a computer only, not on a pedal yet** |
| The plugin | in our own test programs and Steinberg's VST3 validator |
| Writing from Windows | on that pedal, with the same flash code the app uses |
| The app itself, all systems | against a simulated pedal only |
| **Mac and Linux with a real pedal** | **not yet.** If you try it, please [open an issue](https://github.com/mtyas/mini-universe-lab/issues) and tell us how it went |

Other pedals may differ: the footswitch may be wired differently, and the light's bypass detection was tuned on one unit.

## Make your own firmware

[docs/MAKE-YOUR-OWN.md](docs/MAKE-YOUR-OWN.md) has the pins, memory, flash layout, a worked example effect and the mistakes we already made for you. Firmwares by others are welcome in the library.

## Licence

[MIT](LICENSE): use it, change it, share it. A few parts by others keep their own open licences, listed in [NOTICE.md](NOTICE.md). This project stands on [miniuniverse-open](https://github.com/sereneware-releases/miniuniverse-open), [felucca-bsp](https://github.com/hugelton/felucca-bsp), [Muni](https://github.com/bbmusichun/Muni) and [jl-uboot-tool](https://github.com/kagaimiq/jl-uboot-tool).
