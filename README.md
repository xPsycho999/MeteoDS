# MeteoDS

A weather app for the Nintendo DS & DSi, written in C with
[libnds](https://github.com/devkitPro/libnds) / [BlocksDS](https://github.com/blocksds/sdk).
Live forecasts, animated vector weather icons, air quality and pollen, and a
touch-driven UI — fully bilingual (English / German, auto-detected from the
console language).

Port of [Meteo3DS](https://github.com/xPsycho999/Meteo3DS), my weather app for
the 3DS, down to DS/DSi hardware. Powered by the free, key-less
[Open-Meteo](https://open-meteo.com/) API over plain HTTP (dswifi has no TLS
stack, so HTTPS isn't an option on this hardware).

## Features

- **Current conditions** — temperature, "feels like", humidity, wind speed +
  direction, precipitation and UV, with a crisp seven-segment temperature readout
  on the animated top screen
- **Animated vector icons** and a per-condition **day/night** background theme
- **Hourly** temperature graph with precipitation bars, and a **7-day** forecast
- **Air quality & pollen** — European AQI, PM2.5 / PM10, grass / birch / mugwort
- **Multiple cities** (up to 6) — add by search (custom on-screen QWERTY
  keyboard) or by IP geolocation, quick-switch with the D-pad, persisted across
  restarts
- **Auto location** on first launch (IP-based)
- **Bilingual** — English & German, auto-selected from the system language and
  switchable any time in Settings (along with °C/°F and km/h ↔ m/s)
- **WPA2 WiFi** in DSi mode (via BlocksDS's dswifi — devkitPro's classic dswifi
  is WEP/open only)

## DS vs DSi

The `.nds` boots and runs the full UI on **both** original DS and DSi
hardware/modes — but **live weather data needs DSi mode**. dswifi only
supports WPA2 when it can use the DSi wireless mode; on a plain DS (or DSi
forced into DS mode) it falls back to old-school DS WiFi, which is WEP/open
only. Since virtually no router today still offers WEP or a fully open
network, a real DS will almost certainly fail to connect — DSi mode (a DSi
console, or a 3DS/2DS running DS software, or a DS run through TWiLight
Menu++ in DSi mode) is what you want.

## Controls

- **Touch / L / R** — switch tabs (Today · Hourly · 7 Days · Air · Cities)
- **D-pad ◄ / ►** — quick-switch the active city
- **A** — refresh
- **SELECT** — settings (units, language, add location by IP, credits) ·
  **B** — back/close · **START** — quit

## Running

Copy `MeteoDS.nds` to a `roms/nds/` folder on your SD card (not `/_nds/`) and
launch it from [TWiLight Menu++](https://github.com/DS-Homebrew/TWiLightMenu) —
or via any other DS/DSi homebrew launcher that supports dswifi. Use **DSi
mode** if you can (see [DS vs DSi](#ds-vs-dsi) below) so WPA2 WiFi works.
Settings and cities are stored at `sd:/MeteoDS/config.json`.

## Building

Requires the [Wonderful Toolchain](https://wonderful.asie.pl/) with the
**BlocksDS** package (`wf-pacman -S thirdparty/blocksds-toolchain`) — *not*
devkitARM/devkitPro, since its dswifi can't do WPA2.

Use BlocksDS **1.24.0**. In tests on a New 3DS, some transfers stalled with
BlocksDS 2.1.0 (8 of 300), but none with 1.24.0 (0 of 300). The Docker image
`skylyrac/blocksds:slim-v1.24.0` contains this version.

```sh
export WONDERFUL_TOOLCHAIN=/opt/wonderful
export BLOCKSDS=$WONDERFUL_TOOLCHAIN/thirdparty/blocksds/core
make            # -> MeteoDS.nds
```

## Credits & inspiration

A port of my own [Meteo3DS](https://github.com/xPsycho999/Meteo3DS). Weather,
geocoding and air-quality data by **[Open-Meteo](https://open-meteo.com/)**. IP
geolocation by [ip-api.com](http://ip-api.com/). The bitmap font is the
public-domain [font8x8](https://github.com/dhepper/font8x8) by Daniel Hepper.
Built on [libnds](https://github.com/devkitPro/libnds) /
[BlocksDS](https://github.com/blocksds/sdk) /
[Wonderful Toolchain](https://wonderful.asie.pl/).

## License

Copyright (C) 2026 xPsycho999

This program is free software: you can redistribute it and/or modify it under
the terms of the **GNU General Public License v3.0** as published by the Free
Software Foundation. See the [LICENSE](LICENSE) file for the full text, or
<https://www.gnu.org/licenses/gpl-3.0.html>.

This program is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE.
