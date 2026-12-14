# JoAT SDR for NanoVNA-F V3: display compatibility test

This experimental build adapts JoAT SDR v1.5 for a NanoVNA-F V3 display that
reports panel ID `00 40 00`. The original firmware started, but the display
remained black with its backlight on.

## What changed

- Detect the display ID at startup.
- For `00 40 00`, use the OTM8009A initialization from the
  [NanoVNA-DipStick V0.2 V3 release](https://github.com/HamRadioDude/NanoVNA-DipStick/tree/fv3-0.2).
- Keep the original JoAT display initialization for other panel IDs.
- Add USB diagnostic commands: `V` identifies this build, and `I` reports the
  panel ID before and after initialization.

## Tested

On one NanoVNA-F V3 Rev.D unit previously running stock firmware 0.6.0:

- The display showed the application with correct orientation and colors.
- Touch input worked.
- A calibrated 50-ohm load read approximately 1.0 SWR on the tested range.

Other frequency ranges and features have not been independently verified on
this unit. This is not an official JoAT, NanoVNA-DipStick, or manufacturer release.

## Install

1. Keep a copy of the manufacturer's stock `update.bin` for recovery.
2. Switch off the device, then hold the middle button while switching it on.
3. Connect USB and copy [update.bin](https://github.com/pumatrax/joat-nanovna-f-v3/releases/download/panel-test-v0.1/update.bin) to the bootloader drive.
4. Eject the drive and power-cycle the device.

The update is experimental and is used at your own risk. To return to stock,
repeat these steps with the manufacturer's firmware.

## Source and credits

The JoAT SDR app and original firmware were created by [JoAT](https://j0at.com/firmware/nanovna-f-v3/).
The original firmware did not support the `00 40 00` display on my unit; I added
initialization support for that panel, using the GPL-3.0 NanoVNA-DipStick V0.2
panel initialization. The matching [source](source/) includes its build
instructions. See [LICENSE](source/LICENSE).
