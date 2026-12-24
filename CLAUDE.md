DS/DSi port of Meteo3DS: check whether weather/geocode fixes apply there too.

- Build: `make` with BlocksDS, not devkitPro (its dswifi has no WPA2). There are no automated tests.
- `tr()` takes German first, then English. Every UI string needs both.
- HTTP only: dswifi has no TLS.
- `tools/genfont.ps1` is unused: nothing includes the `font_data.h` it generates.
