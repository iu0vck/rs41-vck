# RS41-VCK — Firmware Flasher & Configurator

Web flasher and configurator for the **RS41-VCK** firmware: a low power,
beacon-oriented fork of [RS41-NFW](https://github.com/Nevvman18/rs41-nfw)
(by Franek SP5FRA) for Vaisala RS41 radiosondes (PCB RSM4x1/4x2 and RSM4x4/4x5).

The site compiles the firmware **server-side** with `arduino-cli` without any
local software needed, except for the ST-Link driver.
## Features

- APRS (AFSK Bell 202 via DDS), RTTY (UKHAS) and CW beacon modes, each with its
  own interval, frequency and TX power
- GNSS settings: fixed coordinates (GNSS off), always-on tracker mode, or
  intelligent power management
- Sensor boom support with factory (Vaisala) calibration downloaded from SondeHub
- Battery cutoff voltage and voltage-readout offset
- LED mode selection (Minimal / Normal / Full)
- XDATA port: disabled or debug log + GCS commands
- Optional import of a pre-compiled `.bin`

## Repository layout

| Path | Content |
| --- | --- |
| `app.py` | Flask/Waitress backend: config patching, compile queue, SondeHub cal download |
| `rs41_subframe.py` | SondeHub factory-calibration subframe fetch/parse |
| `rs41-vck/` | The firmware (`.ino`, `CONFIG.h`, UBX GNSS driver, STM32 clock) |
| `static/` | Web UI (`index.html`, `vck.js`, `flasher.js`, vendored webstlink) |
| `fw/` | Custom STM32L412 variant files installed into the Arduino core |

## License

Mixed license, inherited from RS41-NFW, see [rs41-vck/LICENSING.md](rs41-vck/LICENSING.md).
Most of the firmware is GPL-3.0 (with a linking exception); the sensor-boom and
GNSS modules are under the RS41-NFW Source-Available License
(`rs41-vck/LICENSE.source-available`).
