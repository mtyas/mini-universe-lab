# Mini Universe Lab

New effects for the **M-VAVE Mini Universe** pedal, an app to install them, and all you need to make your own.

![The app](docs/app.png)

**Unofficial, and at your own risk.** This replaces the pedal's firmware. It may end your warranty, and a firmware change can always go wrong. The app saves a full copy of your pedal first, so you can go back.

## Nine effects

Plate, Hall, Room, Spring, **Nebula** (endless evolving clouds made from your playing), Wow & Flutter, Drive (8 types), Delay (7 types) and Modulation (8 types).

[Manual](library/mini-universe-lab-1.0/manual.md) · [Cheat sheet](library/mini-universe-lab-1.0/cheatsheet.png)

On Windows you can hear them first: the [release](https://github.com/mtyas/mini-universe-lab/releases/latest) has a CLAP plugin with the same sound code. Copy the `.clap` file to `C:\Program Files\Common Files\CLAP`.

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
| Effects and firmware | on one pedal, in real use |
| Writing from Windows | on that pedal, with the same flash code the app uses |
| The app itself, all systems | against a simulated pedal only |
| **Mac and Linux with a real pedal** | **not yet.** If you try it, please [open an issue](https://github.com/mtyas/mini-universe-lab/issues) and tell us how it went |

Other pedals may differ: the footswitch may be wired differently, and the light's bypass detection was tuned on one unit.

## Make your own firmware

[docs/MAKE-YOUR-OWN.md](docs/MAKE-YOUR-OWN.md) has the pins, memory, flash layout, a worked example effect and the mistakes we already made for you. Firmwares by others are welcome in the library.

## Licence

[MIT](LICENSE): use it, change it, share it. A few parts by others keep their own open licences, listed in [NOTICE.md](NOTICE.md). This project stands on [miniuniverse-open](https://github.com/sereneware-releases/miniuniverse-open), [felucca-bsp](https://github.com/hugelton/felucca-bsp), [Muni](https://github.com/bbmusichun/Muni) and [jl-uboot-tool](https://github.com/kagaimiq/jl-uboot-tool).
