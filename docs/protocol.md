# Communication protocol

Three links carry messages: phone → ESP32 over HTTP, ESP32 ↔ Mega over UART,
and Nextion → ESP32 over UART. All of them are plain text and all of them can
be driven by hand from a serial monitor, which is what makes the machine
debuggable.

```
 Phone ──HTTP──> ESP32 ──UART 9600──> Mega ──> pumps / mixer
                   ^                    │
                   └────── STATUS ──────┘
                   ^
            Nextion (raw button frames)
```

## Phone → ESP32 (HTTP)

The web app is served from the ESP32's own access point, so requests are
same-origin and there is no CORS to worry about.

| Request | Response |
|---|---|
| `GET /` | The web app (`index.html` from LittleFS) |
| `GET /index.html` | Same |
| `GET /mixbox.js` | The bundled pigment-mixing library |
| `GET /recipe?C=..&M=..&Y=..&K=..&W=..` | `{"ok":true}` |

Recipe values are millilitres with one decimal place. Example:

```
GET /recipe?C=0.0&M=16.9&Y=99.5&K=21.2&W=0.0
```

Anything else returns `404 Not found`.

Note there is no `/status` endpoint — the app is fire-and-forget. Live state is
shown on the Nextion, not in the browser. The 5-second cancel window before a
recipe is sent lives **entirely in the browser**; nothing is transmitted until
the countdown reaches zero, which keeps the firmware free of any cancel state.

## ESP32 → Mega (UART, `Serial1` @ 9600)

Newline-terminated. The Mega reads until `\n`, ignores `\r`, and discards any
line longer than 120 characters.

| Message | Meaning |
|---|---|
| `MIX:c,m,y,k,w` | Dispense these millilitres, in C→M→Y→K→W order, refilling syringes as needed |
| `MOTOR:speed,seconds` | Run the mixer at PWM `speed` (0–255) for `seconds` |
| `LEVELS?` | Reply with one `STATUS:` line |

Example:

```
MIX:0.0,16.9,99.5,21.2,0.0
MOTOR:150,5
LEVELS?
```

The ESP32 sends `LEVELS?` automatically every 3 seconds while idle.

## Mega → ESP32 (UART, `Serial1` @ 9600)

| Message | Meaning |
|---|---|
| `STATUS:t,t,t,t,t;ml,ml,ml,ml,ml` | Tank levels then syringe contents, C→M→Y→K→W |
| `STAGE:text` | Human-readable stage, written straight to the display |

The semicolon matters. Before it are five **integers 0–100**, the tank
percentages that drive the progress bars. After it are five **floats with 3
decimals**, the millilitres currently in each syringe, which are written into
the text fields as-is rather than rounded.

```
STATUS:80,60,90,40,99;95.000,70.500,50.250,85.000,30.750
STAGE:Dispensing Cyan
```

Stage strings the Mega emits: `Ready`, `Dispensing <color>`,
`Done - press MIX`, `Mixing...`, `Mix complete`.

## Nextion → ESP32 (UART, `Serial2` @ 9600)

The display sends a raw 5-byte frame rather than using a library. In the
Nextion editor, the MIX button's **Touch Release Event** contains:

```
printh 23 01 FF FF FF
```

The ESP32 hunts for a leading `0x23`, buffers 5 bytes, and checks that the last
three are `FF FF FF`. Byte 2 is the button id — `0x01` is MIX, which makes the
ESP32 emit `MOTOR:150,5`. Add more buttons by giving them ids `02`, `03`, … and
extending `onMixButton()`.

## ESP32 → Nextion (UART, `Serial2` @ 9600)

Standard Nextion commands, each followed by three `0xFF` bytes:

| Call | Command sent | Component |
|---|---|---|
| `nexStage(t)` | `stage.txt="t"` | Stage label |
| `nexProg(v)` | `progBar.val=v` | Progress bar |
| `nexTankBar(i,p)` | `cBar.val=p` … `wBar.val=p` | Five tank bars |
| `nexPumpPer(i,p)` | `cPer.txt="p"` … `wPer.txt="p"` | Five syringe readouts |

An 8 ms delay separates consecutive component writes; the display drops updates
that arrive faster than it can process them.

## Mega USB test commands (`Serial` @ 115200)

Always available, in parallel with the ESP32 link. Every pump on this machine
was calibrated with these.

| Command | Effect |
|---|---|
| `P<n> D <ml>` | Dispense from pump *n* (1–5), auto-refilling if needed |
| `P<n> F <ml>` | Fill pump *n*, clamped to the 60 ml syringe capacity |
| `P<n> SET <ml>` | Declare pump *n*'s current contents without moving it |
| `S` | Show all five syringe volumes |
| `LEVELS` | Human-readable tank distances and percentages |
| `R` | Reset all volumes to 0 and save |
| `MIX <speed> <sec>` | Timed mixer run |
| `MIXON <speed>` | Mixer on indefinitely |
| `MIXOFF` | Mixer off |
| `SAVE` | Force-write volumes to EEPROM |
| `LOAD` | Reload volumes from EEPROM |

These are matched case-insensitively, unlike the `MIX:` / `MOTOR:` / `LEVELS?`
protocol messages, which are case-sensitive and take priority. Note that
`MIX 200 5` (space, mixer) and `MIX:200,5` (colon, recipe) are different
commands — the colon is what distinguishes them.

Use `P<n> SET <ml>` after manually topping up a syringe. The Mega believes its
own bookkeeping, so if the stored volume and reality disagree, it will happily
try to dispense paint that is not there.

## State persistence

Syringe volumes are written to EEPROM after every dispense or fill, behind a
magic byte `0xA7` at address 0, with five floats from address 4. On boot, a
missing magic byte means "no saved data" and the defaults (20 ml each) are
kept. This is why the machine can be switched off mid-project and resume with
correct volumes.
