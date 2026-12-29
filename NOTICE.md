# Licences and credits

This is an unofficial project, not connected with M-VAVE or JieLi. Their names are used only to say what it works with. The original firmware is not included.

**Our own work is under the [MIT licence](LICENSE)**: the effects, plugin, app, firmware program, tests, manuals and guides. Use it, change it, sell it; keep the licence text.

## Parts by others

| Part | From | Licence |
| --- | --- | --- |
| `firmware/board/`, `firmware/mkapparea.py`, the base of `firmware/mu_fw.c` | [miniuniverse-open](https://github.com/sereneware-releases/miniuniverse-open), (c) 2026 miniuniverse-open contributors | [MIT](licenses/miniuniverse-open-MIT.txt) |
| Audio set-up in `firmware/mu_i2s.h` | [Muni](https://github.com/bbmusichun/Muni) | [MIT](licenses/Muni-MIT.txt) |
| `firmware/bsp/`, `firmware/app.ld` (changed) | [felucca-bsp](https://github.com/hugelton/felucca-bsp) (commit 5942e68b), (c) 2026 Leo Kuroshita and contributors | [MPL-2.0](licenses/MPL-2.0.txt) |

MPL-2.0 files can be used in any project, but changes to those files must be shared under MPL-2.0.

## Inside the built firmware

- The parts above. Their source is in this repository
- JieLi's audio driver (`iis.bc`) and two small configuration files from the [AC79 SDK](https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK), [Apache-2.0](licenses/Apache-2.0-JieLi.txt), unchanged

## Fetched when needed, not included here

- `wl82loader.bin`, the flash loader, from [jl-uboot-tool](https://github.com/kagaimiq/jl-uboot-tool), whose research the flash tool also relies on
- [pi32v2-llvm](https://github.com/jvitkauskas/pi32v2-llvm), the compiler, Apache-2.0 with LLVM exceptions
- [CLAP](https://github.com/free-audio/clap), the plugin interface, MIT
- [clap-wrapper](https://github.com/free-audio/clap-wrapper), which turns the CLAP plugin into a VST3 one, MIT
- Steinberg's [VST3 SDK](https://github.com/steinbergmedia/vst3sdk) 3.8, MIT

## Inside the plugin download

- CLAP: the [CLAP interface](licenses/CLAP-MIT.txt)
- VST3: also [clap-wrapper](licenses/clap-wrapper-MIT.txt) and the [VST3 SDK](licenses/VST3-SDK-MIT.txt), with [fmt](https://github.com/fmtlib/fmt) (MIT, notice not required in built programs) and PreSonus Plug-In Extensions (public domain)

VST is a registered trademark of Steinberg Media Technologies GmbH.

## Inside the app downloads

Python (PSF licence), Tcl/Tk (BSD-style), pyserial (BSD), pyusb (BSD), libusb-package (Apache-2.0) with [libusb](https://libusb.info) (LGPL-2.1, a separate library file), packed with PyInstaller.
