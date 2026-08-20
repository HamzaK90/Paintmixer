# Building, flashing and running

## Try the color engine with no hardware

Open [`firmware/esp32_controller/data/index.html`](../firmware/esp32_controller/data/index.html)
in any browser. That is the entire app — the picker, the Mixbox engine, the
search, the ΔE badge and the recipe table all run locally with no build step and
no internet.

Pressing **Send** will fail with a friendly "no machine" message, because there
is no ESP32 to talk to. Everything above that point works.

This is also the fastest way to iterate on the engine. Edit the file, refresh,
done.

## Flashing the ESP32

**Board:** ESP32 Dev Module. **Sketch:**
[`firmware/esp32_controller/`](../firmware/esp32_controller/)

The ESP32 needs **two separate uploads**: the filesystem holding the web app,
and the sketch itself. Miss the first and the server returns nothing; miss the
second and the WiFi network never appears.

### One-time: install the LittleFS upload plugin

Arduino IDE 2.2.1 or newer. Download the `.vsix` from
[earlephilhower/arduino-littlefs-upload](https://github.com/earlephilhower/arduino-littlefs-upload/releases)
and drop it in:

```
Windows   C:\Users\<you>\.arduinoIDE\plugins\
macOS     ~/.arduinoIDE/plugins/
Linux     ~/.arduinoIDE/plugins/
```

Restart the IDE.

### Upload

1. Open `firmware/esp32_controller/esp32_controller.ino`. Select **ESP32 Dev
   Module** and the right port.
2. **Filesystem first.** Close the Serial Monitor — the upload fails while it
   holds the port. Then `Ctrl+Shift+P` → *"Upload LittleFS to
   Pico/ESP8266/ESP32"*. This flashes everything in the sketch's `data/` folder.
3. **Then the sketch.** Normal Upload button. If it stalls on `Connecting...`,
   hold the **BOOT** button until it catches.
4. Open the Serial Monitor at **115200**. Expect:

```
LittleFS mounted
softAP "PaintMixer" started
Open http://192.168.4.1
Web server running.
>>> FINAL MODE (talking to Mega)
```

Warnings about `/index.html` or `/mixbox.js` missing mean step 2 did not happen.

### Connect

1. On your phone, join WiFi **`PaintMixer`**, password **`mixmixer`**.
2. Android will warn there is no internet — choose **stay connected**. Otherwise
   it silently drops back to mobile data and the page will not load.
3. Open **http://192.168.4.1** (type `http://`, or the browser will search).
4. Pick a color, set a volume, Compute, Send.

> Phones cache aggressively. After re-uploading the filesystem, hard-refresh or
> close and reopen the tab, or you will keep seeing the old app.

## Flashing the Mega

**Board:** Arduino Mega 2560. **Sketch:**
[`firmware/mega_driver/`](../firmware/mega_driver/) — a plain upload, no
filesystem.

Set `#define DEBUG 1` for verbose logs on the USB serial monitor while bringing
things up. It is `0` by default so the port stays clean.

Test it standalone at 115200 before connecting the ESP32:

```
S              show syringe volumes
LEVELS         read the tanks
P1 SET 60      tell it pump 1 is full
P1 D 5         dispense 5 ml
MIX 150 3      run the mixer
```

If those work, the actuation half is good and anything left is the link.

## Bench testing without the Mega

`esp32_controller.ino` has a `PC_TEST` flag:

```cpp
#define PC_TEST true
```

The USB Serial Monitor becomes a fake Mega. Recipes from the phone print
instead of being forwarded, and you can type Mega messages by hand to drive the
screen:

```
STATUS:80,60,90,40,99;95,70,50,85,30
STAGE:Dispensing Cyan
```

Pressing the physical MIX button on the Nextion prints the `MOTOR:` line it
would have sent. Set it back to `false` for the real machine.

## Bring-up order

When nothing works, go in this order rather than debugging the whole chain:

1. [`firmware/tests/testing_the_pump/`](../firmware/tests/testing_the_pump/) — one
   pump moving and dispensing an accurate volume.
2. [`firmware/tests/test_ultra_sonic/`](../firmware/tests/test_ultra_sonic/) — one
   sensor reporting a sane distance.
3. [`firmware/tests/pwm_dc/`](../firmware/tests/pwm_dc/) — mixer motor forward,
   reverse, stop.
4. [`firmware/tests/esp32_webserver_only/`](../firmware/tests/esp32_webserver_only/) —
   phone → WiFi → ESP32, recipe printing on serial. Copy
   `firmware/esp32_controller/data/` next to this sketch first.
5. `mega_driver` alone over USB, using the commands above.
6. Both final sketches together.

These bench sketches use their own pin numbers, which no longer all match the
final wiring — check [hardware.md](hardware.md) before wiring one up.

## Updating the web app

The app lives in exactly one place: `firmware/esp32_controller/data/index.html`.
Edit it, test it in a browser, then re-upload the filesystem. There is no build
step and no copy step.

(Earlier versions of this project kept four copies of this file in different
folders and required copying between them before every flash. If you find an
old branch or backup that does, that is why.)
