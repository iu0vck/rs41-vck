# RS41-VCK – Firmware Flasher & Configurator

Web-based firmware flasher and configurator for **RS41-VCK**, a low-power, beacon-oriented fork of [RS41-NFW](https://github.com/Nevvman18/rs41-nfw) by Franek (SP5FRA), designed for Vaisala RS41 radiosondes (PCB versions RSM4x1/4x2 and RSM4x4/4x5).

The platform compiles firmware **server-side** using `arduino-cli`, so no local development environment or Arduino software is required. Only the appropriate ST-Link driver is needed for USB programming.

## Online Flasher & Configurator

You can configure and flash your RS41 radiosonde directly from your browser:

**[https://rs41.iu0vck.dev](https://rs41.iu0vck.dev)**

The web interface allows you to customize firmware settings, compile your own firmware build and program your RS41 device without manually installing the Arduino development environment.

For a detailed introduction to the project, its hardware and firmware features, see the dedicated article:

**[RS41-VCK – Project Overview & Documentation](https://www.aribassolazio.it/en/rs41-vck/)**

## Features

- **Beacon modes:** APRS (AFSK Bell 202 via DDS), RTTY (UKHAS) and CW, each with independent transmission interval, frequency and TX power settings.
- **GNSS configuration:** Fixed coordinates (GNSS disabled), always-on tracker mode, or intelligent power management.
- **Sensor boom support:** Factory Vaisala calibration downloaded from SondeHub.
- **Battery management:** Configurable battery cutoff voltage and voltage-readout offset.
- **LED configuration:** Minimal, Normal and Full operating modes.
- **XDATA port:** Disabled mode or debug logging with GCS command support.
- **Custom firmware upload:** Optional import of a precompiled `.bin` firmware image.

## Repository Layout

| Path | Description |
|---|---|
| `app.py` | Flask/Waitress backend: configuration patching, compilation queue and SondeHub calibration downloads |
| `rs41_subframe.py` | SondeHub factory-calibration subframe retrieval and parsing |
| `rs41-vck/` | Firmware sources (`.ino`, `CONFIG.h`), UBX GNSS driver and STM32 clock configuration |
| `static/` | Web interface (`index.html`, `vck.js`, `flasher.js`) and vendored WebSTLink |
| `fw/` | Custom STM32L412 variant files installed into the Arduino core |

## Firmware Compilation & Programming

The web application handles firmware compilation on the server using `arduino-cli`.

This means users can generate customized firmware builds directly through the web interface without installing Arduino IDE or configuring a local compilation environment.

Firmware programming is performed through the browser using WebSTLink and an ST-Link-compatible programmer, with the appropriate driver installed.

## License

This project uses a mixed licensing model inherited from RS41-NFW. Please refer to [`rs41-vck/LICENSING.md`](rs41-vck/LICENSING.md) for full details.

Most of the firmware is licensed under **GPL-3.0 with a linking exception**. The sensor-boom and GNSS modules are distributed under the **RS41-NFW Source-Available License** (`rs41-vck/LICENSE.source-available`).

Please review the individual license files before redistributing or reusing any part of the project.

---

**Project links**

- 🌐 [Online Flasher & Configurator](https://rs41.iu0vck.dev)
- 📖 [RS41-VCK – Article & Documentation](https://www.aribassolazio.it/en/rs41-vck/)
- 💻 [RS41-NFW – Original upstream project](https://github.com/Nevvman18/rs41-nfw)
