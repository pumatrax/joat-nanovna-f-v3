# NanoVNA-F V3 Screen Support

### JoAT SDR for the `00 40 00` screen variant

An unofficial compatibility build for a NanoVNA-F V3 screen variant that the
original JoAT SDR firmware did not initialize on my unit. This update adds
support for that screen while preserving the original JoAT initialization for
other screen IDs.

[Download firmware](https://github.com/pumatrax/joat-nanovna-f-v3/releases/download/screen-support-v0.1/update.bin)
| [Browse source](source/)
| [Original JoAT SDR page](https://j0at.com/firmware/nanovna-f-v3/)

## App screenshots

These are JoAT's official screenshots from the desktop simulator. They show the
upstream app interface, not captures from the `00 40 00` screen variant.

<p align="center">
  <img src="https://j0at.com/firmware/nanovna-f-v3/home.png" alt="JoAT SDR home screen showing popular bands" width="220">
  <img src="https://j0at.com/firmware/nanovna-f-v3/swr.png" alt="JoAT SDR SWR chart with marker and impedance readout" width="220">
  <img src="https://j0at.com/firmware/nanovna-f-v3/smith.png" alt="JoAT SDR Smith chart view" width="220">
</p>

## Screen variant support

| Screen ID | Initialization |
| --- | --- |
| `00 40 00` | OTM8009A initialization adapted from NanoVNA-DipStick V0.2 |
| Other IDs | Original JoAT SDR initialization |

The firmware reads the screen ID at startup and selects the matching
initialization. USB diagnostic commands are available: `V` identifies the
build, and `I` reports the screen ID before and after initialization.

## Verified on hardware

NanoVNA-F V3, hardware Rev.D, previously running stock firmware 0.6.0:

- The app displayed with the expected orientation and colors.
- Touch input worked.
- After calibration, a 50-ohm load read approximately 1.0 SWR on the range checked.

This is a one-unit verification. Other frequency ranges and features have not
been independently confirmed with this screen variant.

## Install

1. Keep a copy of the manufacturer's stock `update.bin` for recovery.
2. Switch off the device, then hold the middle button while switching it on.
3. Connect USB and copy the downloaded `update.bin` to the bootloader drive.
4. Eject the drive and power-cycle the device.

**SHA-256:** `c940fd11159bdcdc2f187d1ce5d37b4bc59fbe2962d82c0196ddc3a20cce7fd0`

To return to stock, repeat these steps with the manufacturer's firmware. The
bootloader is not modified. Use this unofficial firmware at your own risk.

## Credits and license

JoAT created the JoAT SDR application and original firmware. This project adds
support for the screen variant on my unit; it does not replace or claim
authorship of JoAT's app. The panel initialization is based on the GPL-3.0
NanoVNA-DipStick V0.2 V3 release. See the [source](source/) and
[license](source/LICENSE).

This is an independent community build, not an official release or a product
supported by JoAT or the NanoVNA-F manufacturer. Screenshot credit: [JoAT SDR
firmware page](https://j0at.com/firmware/nanovna-f-v3/); screenshots are from
the desktop simulator.
