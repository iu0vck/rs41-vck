# RS41-VCK licensing

RS41-VCK is a fork of [RS41-NFW](https://github.com/Nevvman18/rs41-nfw) by
Lorenzo IU0VCK. It is a mixed-license project, exactly like its parent:

| Part | License |
| --- | --- |
| Firmware in general (`rs41-vck.ino`, `CONFIG.h`, `clock_sync.h`, `clock_override.cpp`, most helpers) | GPL-3.0, **with a linking exception** (see below) |
| Sensor boom acquisition/calibration and GPS readout code ("Source-Available Modules") | RS41-NFW Source-Available License (`LICENSE.source-available`) |
| `gps.h` / `gps.cpp` (native u-blox UBX GNSS driver) | RS41-NFW Source-Available License (`LICENSE.source-available`), in their entirety |
| Sounding Software / web flasher (`app.py`, `rs41_subframe.py`, `static/`, `fw/`) | same terms as the firmware portions they build |
| `fw/arduino-ide_variant-files/**` | BSD-3-Clause (STMicroelectronics) |

## The GPL linking exception

The GPL-3.0 portion is offered under GPL-3.0 **with the following additional
permission**, granted by the RS41-NFW author under section 7 of the GPL:

> As a special exception, the copyright holder of RS41-NFW gives permission to
> combine the GPL-3.0 licensed portions of RS41-NFW with the "Source-Available
> Modules" described in `LICENSE.source-available`, and to distribute the
> resulting combined firmware binary. You must obey the GNU GPL in all respects
> for all of the GPL-3.0 licensed code, as well as the RS41-NFW Source-Available
> License for the Source-Available Modules.

## Source-Available Modules: the exact list

Every covered function is marked in `rs41-vck.ino` with an `// [RS41-NFW-SA]`
banner immediately above its definition (grep for `RS41-NFW-SA` to list them
all), and `gps.h`/`gps.cpp` carry the banner at the top of the file.

Covered areas: sensor-boom frequency acquisition and factory (Vaisala)
calibration conversion, boom/heater switching, the GPS readout and
intelligent-GPS power management.

Only the code between an `[RS41-NFW-SA]` marker and the end of the function it
introduces is source-available. Everything else is GPL-3.0.

## Copyright

- RS41-NFW code and the Source-Available Modules: (c) Franek Łada (nevvman, SP5FRA)
- RS41-VCK modifications: (c) Lorenzo IU0VCK
