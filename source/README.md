# JoAT SDR Antenna Analyzer firmware for the NanoVNA-F V3

## Screen variant support

JoAT created the JoAT SDR app and original firmware
(https://j0at.com/firmware/nanovna-f-v3/). That firmware did not support the
`00 40 00` display on my unit, so I added initialization support for that panel.
This screen-variant build uses the OTM8009A register table and V3 handling from
NanoVNA-DipStick `fv3-0.2` (GPL-3.0):
https://github.com/HamRadioDude/NanoVNA-DipStick/tree/fv3-0.2. Other panel IDs
keep the original JoAT initialization. The USB `V` command identifies this
build as `JOAT OTM PANEL TEST V3`; `I` reports the panel ID before and after
initialization.

On one Rev.D unit with the `00 40 00` display, the screen and touch worked,
and a calibrated 50-ohm load read approximately 1.0 SWR on the tested range.
Other frequencies and features have not been independently verified on this unit.

Version 1.5. A replacement firmware that turns the NanoVNA-F V3 into a simple antenna analyzer:
pick a band, calibrate once, read SWR and impedance. Version 1.5 adds a live screen view over USB (with taps and
buttons from the computer or phone) and a J0AT.com QR code on the start-up and About screens.

**Tested on:** NanoVNA-F V3, hardware Rev.D (LMX2572 synthesizers), stock firmware 0.6.0.
**Checked on that unit:** HF (160 m, 20 m, 15 m), 2 m, 315 MHz, 70 cm, 915 MHz, 2.4 GHz, 5.8 GHz and the three
RFID / NFC bands calibrate correctly (VHF, UHF and both Meshtastic plans since 1.1) (a 50 ohm load reads SWR 1.0 afterwards). On a 70 cm antenna, readings were
within about 0.15 SWR of the stock firmware. In 1.3, FAST and NORMAL sweeps gave the same readings on 2 m,
2.4 GHz and 5.8 GHz, and drone scan picked up a Remote ID beacon (Wi-Fi channel 6 and the Bluetooth advertising
channels) on 2.4 GHz. In 1.4, a 6 ft RG-174 SMA jumper measured 6.3 ft at spec VF (VF 0.63 against 0.66),
51 ohm impedance, and 1.13-1.27 dB loss on 70 cm against a 1.10 dB spec. In 1.5, the USB screen view ran on
an Android phone through the JoAT SDR app, with taps and the three buttons working.
**Not tested:** units with MAX2870 synthesizers (the code is there but has never run on one). ADS-B, 23 cm and
GPS L1 have not been opened on hardware; they sit between bands that work.
**Limits:** above about 3 GHz, and on the LF RFID band (100-150 kHz, below the analyzer's rated 1 MHz), use the
readings for tuning rather than as precise measurements.
This is not made or supported by the NanoVNA-F manufacturer. Use at your own risk.

## What it does

- Two pages of band pads: the popular bands on page 1 (2 m, 70 cm, VHF, UHF, 20 m, Meshtastic, GMRS/FRS, 315 and 433 MHz,
  RFID / NFC, Wi-Fi, GPS, ADS-B, airband, marine, CB) and the other HF bands plus 23 cm on page 2, plus a custom frequency range
- US and EU band edges (Menu > Region). The Meshtastic pad offers MESH US (902-928 MHz) and MESH EU (863-870 MHz)
  side by side whatever the region, each with its own calibration
- SWR chart or Smith chart per band, with selectable scale
- Open / short / load calibration per band, saved in the unit (survives power-off and firmware updates)
- Sweep margin beyond the band edges (normal or wide) so an off-tune antenna is still visible, with a
  below-band / in-band / above-band hint
- Movable marker showing frequency, SWR and impedance: tap the chart to place it, then step it with the left/right buttons
- Waterfall (1.3): VIEW steps through SWR, Smith, SPLIT (SWR chart over a waterfall) and full-screen WATERFALL.
  Each sweep adds a row, 64 sweeps are kept, colour follows SCALE. Tap the waterfall to put the marker on that
  frequency and sweep: the readout shows the SWR then and how many sweeps ago
- Drone scan (1.3, home page 2): receive only, nothing is transmitted. An antenna on port 2 feeds the receiver,
  which steps across 5.8 GHz FPV, 2.4 GHz, 1.2 GHz FPV or 900 MHz and shows the level above the noise floor, with
  analog FPV channel names, peak hold, an alert threshold and its own waterfall (VIEW: split / waterfall / bars).
  It shows RF energy only; it cannot identify a drone or decode Remote ID
- Sweep speed (1.3): Menu > SWEEP is FAST (about 0.5 s per sweep), NORMAL (about 0.9 s), AVERAGE 2X or 4X. The
  band screen shows the sweep time
- Cable test (1.4, home page 2): LENGTH from the delay of the far-end reflection (1-12 MHz sweep, far end left
  open or shorted, which it detects), VELOCITY FACTOR once you enter the real length, IMPEDANCE from one open
  and one shorted sweep, and LOSS on 20 m, 10 m, 6 m, 2 m, 70 cm or 23 cm compared with the datasheet figure for
  the cable type and length, with a one-line verdict. Types: RG-58, RG-8X, RG-213 / RG-8, LMR-400, LMR-240,
  LMR-195, LMR-600, Belden 9913, RG-174, RG-316, RG-6 (75 ohm), RG-178, RG-405 and RG-402
- USB screen view (1.5): the analyzer appears as a USB serial port and sends its screen as drawing commands.
  `viewer/joatview.py` shows it on a Mac, Linux or a Raspberry Pi / HackberryPi (window, or a browser page), and
  the JoAT SDR app's Screen tab shows it on Android over USB-C OTG and on a computer. Click or tap the picture to
  tap the analyzer, use the three on-screen buttons or the keyboard, and save screenshots
- J0AT.com QR code (1.5) on the start-up screen and, larger, on About / Diagnostics
- Brightness, battery level, touch calibration

Not included, on purpose: S21 / transmission measurements, TDR, extra trace formats, the stock PC serial
commands (NanoVNA-Saver and similar programs do not work with this firmware).

## Installing

1. Switch the unit off. Hold the **middle button** and switch it on. It shows the bootloader screen.
2. Connect USB. A 16 MB drive called `NO NAME` appears.
3. Copy the firmware file to that drive **named exactly `update.bin`**
   (on macOS check it was not renamed `update 2.bin`).
4. Eject the drive and power-cycle the unit.

## Going back to stock

Same steps with the manufacturer's `update.bin` (stock 0.6.0 was used during development).
The bootloader is never modified. Stock's own calibration files on the drive are not touched.

## Using it

1. Tap a band. Until it is calibrated the screen says NOT CALIBRATED and shows the raw trace only.
2. Tap **CALIBRATE** and fit the open, short and load when asked - at the end of whatever cable or adapter you
   will measure through.
3. Tap **SAVE** to keep the calibration. Tapping SAVE twice on an already-saved band clears it.
4. Connect the antenna. Read BEST SWR, the centre-of-band SWR and impedance, and the hint.

A calibration belongs to its sweep range: changing Region or Margin hides the calibrations made for the other
setting and brings them back when you switch back.

The battery percentage is worked out from the cell voltage with the same table stock uses. It reads high while
the unit is charging (stock does too).

### Cable test

1. Home page 2 > **CABLE TEST**. Press **CALIBRATE** and fit open, short and load directly on port 1 (or on
   the end of the adapter you will plug the cable into), not on the far end of the cable. The calibration saves
   itself.
2. Pick the **CABLE TYPE**, fit the cable and leave its far end open. Read LENGTH, DELAY and LOSS 11 MHZ.
3. Short the far end: FAR END changes to SHORT and IMPEDANCE appears (about 50 or 75 ohm).
4. If you know the real length, enter it under **KNOWN LENGTH** to get the velocity factor.
5. For loss at a working frequency, press **TEST** (LOSS), choose the **LOSS BAND**, calibrate that band once,
   and fit the cable with its far end open or shorted. Loss is half the return loss, so a load or an antenna on
   the far end gives a wrong reading.

Limits: the length range is about 700 ft of RG-58 or 950 ft of LMR-400; longer cables read short. Cables over
about 25 ft have only been checked in the simulator so far. On short jumpers the SMA connectors add a little
delay, so the velocity factor reads a few hundredths low. Cheap "RG-316" jumpers are often RG-174.

### Screen view over USB

1. Turn the analyzer on and plug it into the computer or phone with a USB data cable (on a phone, USB-C OTG).
2. Computer: `pip3 install pyserial`, then `python3 viewer/joatview.py`. It finds the analyzer itself. Click =
   tap, Left / Right / Enter = buttons, S = screenshot, + / - = size, Q = quit. `--web` shows it in a browser at
   http://localhost:8800 instead, and `--shot` saves one screenshot and exits.
3. Android: in the JoAT SDR app, open the Screen tab, pick "JoAT SDR NanoVNA" and press Show screen.

The protocol (for anyone writing their own viewer): send `S` and the analyzer sends `A5 5A 'J' 'V' 01`, width and
height (u16, little-endian), then redraws everything; after that each drawing call arrives as a command: fill
`01 x y w h colour`, glyph `02 x y scale fg bg char`, line `03 x0 y0 x1 y1 thickness colour`, clipped circle `04 cx cy
r kx ky kr colour` (u16 / i16 little-endian, colours RGB565). `X` stops, `t x y` taps, `b 1|2|3` presses a button.

## Building

No vendor SDK or C library is needed. With clang, lld and llvm-objcopy:

    CF="--target=thumbv7em-none-eabihf -mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard -O2 -ffreestanding
        -fno-math-errno -nostdlib -ffunction-sections -fdata-sections"
    for f in board gfx ui logo lcd_init_tab lmx_init_tab startup main touch rf rx store usb; do clang $CF -c $f.c; done
    ld.lld -T link.ld --gc-sections *.o -o fw.elf
    llvm-objcopy -O binary fw.elf update.bin

`host.c` builds a desktop simulator of the user interface (`clang -DHOST gfx.c ui.c logo.c lcd_init_tab.c host.c -lm`)
that writes each screen as an image. Set `JV_MIRROR=stream.bin` to also record the USB screen stream, and
`python3 viewer/joatview.py --replay stream.bin out.png` redraws it.

## How it sits in the unit

The image loads at 0x08010000; the bootloader below it is untouched. Settings and calibrations are kept in the
MCU's own flash at 0x08070000-0x0807FFFF, which the stock firmware does not use.

## License

Copyright (C) 2026 JoAT (https://j0at.com).

This firmware and its viewer are free software: you can redistribute them and/or modify them under the terms of the
GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at
your option) any later version. They are distributed in the hope that they will be useful, but WITHOUT ANY WARRANTY;
without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public
License (the LICENSE file) for more details. This applies to every released version, 1.0 onwards.
