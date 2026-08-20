# Third-party components

## Mixbox — bundled in this repository

**Location:** [`firmware/esp32_controller/data/mixbox.js`](firmware/esp32_controller/data/mixbox.js)
**Author:** Secret Weapons — <https://scrtwpns.com/mixbox>
**Source:** <https://github.com/scrtwpns/mixbox>
**Version:** 2.0.0
**License:** Creative Commons Attribution-NonCommercial 4.0 (CC BY-NC 4.0)

Mixbox is the pigment-mixing model at the heart of this project. It implements
Kubelka–Munk style pigment mixing, which is what makes the predicted colors
behave like real paint instead of like blended pixels. Everything the color
engine does is built on top of it — see [docs/color-engine.md](docs/color-engine.md).

It is committed into this repository rather than loaded from a CDN because the
ESP32 serves the web app from its own WiFi access point with **no internet
connection**. A remote script tag would simply fail to load on the machine.

> **⚠️ Non-commercial.** Because Mixbox is CC BY-NC 4.0 and is distributed as
> part of this repository, **this project as a whole may not be used
> commercially** without obtaining a commercial Mixbox license.
> Contact `mixbox@scrtwpns.com` for commercial terms.
>
> The original code in this repository is MIT licensed (see [LICENSE](LICENSE))
> and could be used commercially if the Mixbox dependency were removed or
> separately licensed.

## Easy Nextion Library — not bundled, credited

**Author:** Athanasios Seitanis
**Source:** <https://github.com/Seithan/EasyNextionLibrary>
**License:** MIT

Used during early prototyping when the Nextion touchscreen was the primary
input device. It is **not used by the final firmware**: its `NextionListen()`
routine crashed the ESP32 once WiFi was brought up, so the final controller
talks to the display with plain `Serial2` writes instead. See
[docs/lessons-learned.md](docs/lessons-learned.md).

Credited here because it shaped the early design, and because anyone building
a Nextion project without WiFi should genuinely consider it — the problem was
the interaction with the WiFi stack, not the library itself.

## Platform libraries

`WiFi.h`, `WebServer.h`, `LittleFS.h` (ESP32 Arduino core) and `EEPROM.h`
(Arduino AVR core) ship with their respective board packages and are used
under their own licenses.
