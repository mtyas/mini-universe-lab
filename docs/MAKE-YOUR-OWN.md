# Make your own firmware

Everything we know about the M-VAVE Mini Universe, so you can make it do something else. No permission needed: see [the licences](../NOTICE.md).

Facts marked † come from [miniuniverse-open](https://github.com/sereneware-releases/miniuniverse-open), whose research made this possible. The rest was measured on one pedal, so yours may differ.

## Quick start

You need Python 3.12 or newer, and git.

```
python -m venv .venv
.venv/bin/pip install -r requirements-dev.txt      (Windows: .venv\Scripts\pip)
.venv/bin/python tools/setup.py                    fetches the compiler and four small files, checked
.venv/bin/python tools/test_all.py                 runs the tests and builds everything
```

You get:

- `build/fw/mu_fx.bin`: the firmware. In the app, choose **Add a file** to install it.
- `build/fw/mu_masquerade.bin`, `mu_night.bin`, `mu_furnace.bin`, `mu_terrarium.bin`, `mu_matter.bin`: the other five.
- `build/MiniUniverse.clap` and `build/MiniUniverse.vst3`: the same sound code as Windows plugins.

The unchanged source gives exactly the published files, so you can check what you are flashing.

## Listen on the computer first

The effects in `dsp/` are plain C with no hardware access. The plugin, the tests and the pedal all compile the same files. Change something, run `tools/build.py`, and play through the plugin in your DAW. Flash only when you like it. Most of our work happened this way.

## Your first effect

[examples/fx_example.c](../examples/fx_example.c) is a complete, commented echo. To put it in place of Wow & Flutter:

1. Copy it to `dsp/`.
2. In `dsp/mu_engine.c`, add `extern const Effect fx_example;` above `table`, and in `table` change `&fx_wow` to `&fx_example`.
3. Add the file to the source lists in `tools/build.py` (keep `exports.c` last) and `firmware/build_fw.py`.
4. For the plugin's knob names, edit the tables at the top of `plugin/mu_clap.c`.

An effect is three functions and four settings:

| Part | What it does |
| --- | --- |
| `init` | runs when the effect is selected; get memory here with `dl_init` or `mu_alloc` |
| `ctl(k)` | every 16 samples; `k[0..4]` are knobs A to E, 0 to 1, already smoothed |
| `tick(x)` | every sample; return the effect only, the engine mixes in the dry sound |
| `law` | how the Mix knob works: 0 effect over dry, 1 crossfade with effect only from noon, 2 effect only, 3 even crossfade |
| `zones` | if above 0, knob E picks one of this many types; read `mu_zone` |
| `latency` | samples to delay the dry sound so it lines up with yours (up to 31) |
| `straight` | types that use law 1 while the rest use law 0, one bit each |

The engine also handles click-free switching, the tails after bypass and a safety limiter. It gives tails to positions 1 to 5 and 8, by position number, so look at `mu_engine.c` if you move effects around.

## A whole new set of nine

One source tree makes six firmwares. `MU_SET` in `dsp/mu_core.h` says which: the pedal build compiles one set, the plugin all of them. To add yours:

1. Write a file with nine effects, like `dsp/fx_terra.c`, and declare its table in `mu_core.h`.
2. Add the set to `effect()` in `dsp/mu_engine.c`, to `SRC` in `tools/build.py`, and to `SETS` and `DSP` in `firmware/build_fw.py`.
3. Add its names to the tables in `plugin/mu_clap.c` and a picture to `plugin/gui.c`.

Parts you can build on:

- `dsp/ear.h` finds up to six notes at once, with their strength and the moment they were picked
- `dsp/synth.h` and `waves.h`: a polyphonic synthesizer, up to the job of organs, strings, bells and leads
- `dsp/over.h`: oversampling, for clean distortion
- `dsp/space.h`: a small reverb
- `dsp/fx_night.c`: drums, and finding the tempo of what is played

**The new five have not run on a pedal.** Their load is estimated on a computer against effects we did measure, and can be off by a third.

## What the chip can do

| | |
| --- | --- |
| Chip | JieLi AC7911B8 (WL82 family), pi32v2 core, single-precision floating point † |
| Audio | mono in, 24-bit, 44.1 kHz, blocks of 32 samples (0.73 ms) |
| Memory for effects | 288 KiB, about 1.67 s as 32-bit floats. Our delay stores 16-bit samples at a reduced rate to reach 2.7 s |
| Program space | 581,564 bytes; our nine effects use 68,832 |
| Load | about 6 % (tremolo) to 61 % (Plate) while playing, up to 74 % for a moment when switching |

- The chip has a second core and more memory that we don't use. The second core's start-up code is in `firmware/bsp`, untested by us.
- **There is no maths library.** `mu_core.h` has fast `sin1`, `exp2_`, `sqrt_` and `sat`.
- Use `float` only, and write `0.5f`, not `0.5`.
- Code that runs too slowly for about 160 blocks is switched to pass-through, so you can still reach the pedal.
- Add a tiny noise to feedback loops (the engine already adds some at the input), or numbers fading to nothing get slow.

## Pins and controls

| Pin | Use |
| --- | --- |
| PA10, PC9, PC10, PC1, PC0 | knobs A to E (ADC channels 2, 8, 9, 7, 6) † |
| PB1 | nine-way selector, one voltage per position (ADC channel 3) † |
| PC2 and PC5 | light, on when low. Always drive both the same way † |
| PC7 | footswitch, on when low, input only † |
| PA4 to PA8 | sound to and from the converter (I2S). Never read PA7 or PA8 as knobs † |
| PA9 | output amplifier, on when high † |

- The guitar arrives in the left input channel. The right one carries only noise.
- At selector position 1, PB1 sits near ground, which the chip treats as a held reset button. `PINR_CON` must be set to 0 at start-up, or the pedal restarts after 8 seconds. †
- Selector voltages vary between pedals. Ours are in `firmware/board/mu_rotary_cal.h`. The console's `status` shows `rot_raw`.
- The pedal runs from USB, or from 9 V **with a cable in the input jack**. †

## Flash memory

| Range | Content |
| --- | --- |
| `0x00000` to `0x03FFF` | start-up code. **Never write here** |
| `0x04000` to `0xA2FFF` | the firmware. The only part our tools write |
| `0xA3000` to `0xFFFFF` | settings and keys. Left alone |

The firmware area is a small directory of 32-byte records with CRC-16 checks, scrambled with chip key `0x980F`. `firmware/mkapparea.py` packs it, and `app/jobs.py` unpacks and checks it.

## Flash mode

The chip has a USB flash mode in ROM that no firmware can erase. It shows up as USB `4C4A:8057`. Ways in:

- **Original firmware:** the MIDI message `F0 22 24 35 7D F7`
- **This firmware:** `uboot yes` on its USB serial console
- **A firmware that keeps restarting:** if two starts in a row end in a restart within 6 seconds, the start-up code goes to flash mode by itself. Keep that code in yours. The count is kept in memory, so it covers crashes and watchdog restarts, but don't count on it across unplugging
- **Holding the footswitch** for 3 seconds while plugging in, if your switch reaches the chip

So the risky firmware is one that runs longer than 6 seconds with USB broken, on a pedal whose footswitch doesn't reach the chip. Always keep the console and its `uboot yes` working. If nothing else gets you in, there is hardware recovery, described by [FM-1-transporter](https://github.com/kurogedelic/FM-1-transporter); we have not tried it.

The flash tools always:

1. check the loader's checksum, the chip key and the flash size
2. read the whole flash twice, compare, and save it
3. write only sectors that differ, inside the firmware area
4. read everything back

**If writing stops halfway, leave the pedal powered and connected** and run it again. Please keep these checks in anything you build on this.

## Talking to a running pedal

The firmware opens a USB serial port. On Windows, `python firmware/console.py status` shows load, levels, knobs and crashes. Other systems can use any serial terminal.

- `test 4 100 50 30 60 95` sets effect 4 (counted from 0) and five knobs from 0 to 100; `test off` gives the real knobs back
- `watch 2` prints the status every 2 seconds
- `mode thru` and `mode fx` switch between pass-through and effects
- `crash` shows where it last crashed

`firmware/measure_all.py` measures the load of every effect and type in about a minute.

## What we learned the hard way

**A chip bug corrupts registers.** 64-bit multiplies next to 16-bit loads now and then flip a bit, and the firmware crashes minutes later. [felucca-bsp](https://github.com/hugelton/felucca-bsp) documents it. `build_fw.py` searches the finished code for the pattern and refuses to build it. If that happens, put the multiply in a `noinline` function of its own.

**Don't dim the light.** Dimming switches it 500 times a second. You can hear that, and it leaks into the guitar input. Use fully on or off.

**On our pedal the footswitch never reaches the chip.** It is a true-bypass switch only, although PC7 is listed as the footswitch. Watch `presses` in the console before you plan features around it.

**Finding out whether the pedal is bypassed** is possible anyway. In bypass the input is left open and picks up more interference. Hum alone was not reliable. What worked: flicker the light for 60 ms and see if the input jumps. See `sw_sense` in `firmware/mu_switch.h`. Its limits fit one pedal and one guitar.

**Keep loops short on latency.** Players feel a few milliseconds. Small audio blocks, and oversampling with short filters in the drives, made the largest difference to how the pedal feels.

**Metallic reverbs** come from too few echoes and from delay lengths that share factors. More diffusion before the loop, unrelated lengths and slow, slightly random movement fixed ours.

**Clear memory in small pieces.** Wiping 288 KiB in one go when changing effect interrupts the sound.

**USB and the audio share the chip.** Poll USB from a timer, keep its work tiny, and check `late` in the console: it should stay at 0.

## Share it

A firmware in the library is a folder with three files, plus an entry in `library/index.json`:

```
library/your-firmware-1.0/
    firmware.bin
    manual.md           headings, bullets and **bold** are shown
    cheatsheet.png
```

The `id` is the folder's name, and `sha256` is the checksum of `firmware.bin`. `tested` says on which pedal it ran. If it starts with "Not yet", the app lists the firmware last and warns before installing it. Run `python app/test_app.py`, then open a pull request that says which pedal you tested on and links to your source. The app offers it to everyone under **Look online**.

Please never include a backup of the original firmware: it belongs to M-VAVE.

**USB identity:** this firmware uses `1209:0001`, a shared ID meant for testing. If you make a product, get your own at [pid.codes](https://pid.codes).
