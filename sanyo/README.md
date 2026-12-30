# Sanyo VM-4092 for the Apple-1

![Woz Monitor displaying FF00.FF7F with the Datanetics keyboard](datanetics.jpg)

This build runs ntvao in a resizable window with a 40 × 24 monochrome display. The 280 × 192 raster uses a hand-drawn 5 × 7 uppercase font, a blinking @ cursor, scanlines, curved glass and a soft halo. The cabinet follows this [VM-4092 front-panel photo](https://www.applefritter.com/files/styles/95-percent/public/2019/08/05/VM-4092%20front.jpg?itok=jOBKgyoZ).

## Build and run

On Ubuntu or WSLg, install `build-essential pkg-config libsdl2-dev`. On macOS, install the Xcode command line tools and run `brew install pkg-config sdl2`. From the ntvao root, run

```sh
./sanyo/m.sh
./sanyo/sanyo
```

On Windows, install Visual Studio C++ with the Windows SDK and C++ CMake tools (CMake and Ninja). From the ntvao root, run

```bat
sanyo\m.bat
ntvao.exe -sanyo
```

The Windows build scripts locate MSVC and build one `ntvao.exe`.
Run it without `-sanyo` for the console. Both modes use the same embedded
6502 emulator. The window uses the same SDL2 code as macOS and Linux.

The first Windows build fetches SDL 2.32.10, checks its SHA-256 and
links it statically. No SDL DLL is required. For an offline build, set
`SDL2_SOURCE_DIR` to the absolute path of an extracted SDL2 source tree.
CMake keeps its build files under `sanyo/build-*`. The MinGW scripts
also need CMake and Ninja on PATH.

## Datanetics keyboard

The clickable keyboard under the monitor is modeled on the
[Datanetics Rev B](https://www.willegal.net/appleii/apple1-datanetics.htm).
Press **F10** to hide it for a [monitor-only view](monitor.jpg) or restore it. Your physical keyboard works in both
views. **F11** toggles fullscreen.

Click **SHIFT** or **CTRL** before the next key. Click the modifier again
to cancel. **REPT** repeats the last on-screen character. Hold it for
continuous repetition of printable characters. The Apple-1 uses uppercase
letters. For punctuation, follow the legends on the keys. For example,
SHIFT and 2 produce a double quote.

The original board has several unmarked keys. This layout uses them for
**RESET**, **CLEAR SCREEN**, underscore and brackets. RESET restarts the
CPU through its reset vector, even if a program is ignoring keyboard
input. CLEAR SCREEN erases the display and homes the cursor while the
program keeps running.

## Try it

At the backslash prompt, type `FF00.FF7F` and press Return to examine the monitor ROM as shown above. Type `E000R` to enter BASIC. To start a sample directly, run `./sanyo/sanyo hello.hex` or `ntvao.exe -sanyo hello.hex`. The usual ntvao command-line options apply. Omit `-c` and `-x` to stay in the monitor after the program returns.

* The cabinet keeps its proportions as you resize the window.
* Left-click a knob to increase its setting and right-click to decrease it. You can also Shift-click to decrease or scroll over a knob to adjust it in either direction. H-HOLD and V-HOLD shift the picture horizontally and vertically. BRIGHT changes black level and CONTRAST changes signal gain.
* Ctrl+R resets the Apple-1. Ctrl+L reads a file as keyboard input. Ctrl+Q exits at the next keyboard poll.
* Click POWER or close the window to quit, even if the program never reads the keyboard.

The renderer adapts the [Kaypro rasterizer](https://github.com/davidly/ntvcm/tree/main/kaypro) and the window handling from the [IBM PC frontend](https://github.com/davidly/ntvdm/tree/main/pc). The display reads Apple-1 output directly and sends keys through the same keyboard emulation as the console build.

## Smoke tests

On macOS or Linux, run `./sanyo/smoke.sh`. On Windows, run
`pwsh -File sanyo\smoke.ps1`. Both tests exercise the monitor controls,
toggle F10 and F11, check the restored dimensions, clear the screen and
reset a running 6502 loop. They click `FF00.FF03` and Return and check
the Woz Monitor response. No keyboard automation permissions or xdotool are needed. For headless Linux use `SDL_VIDEODRIVER=dummy ./sanyo/smoke.sh` or `xvfb-run -a ./sanyo/smoke.sh`.

The Windows test also checks the release executable in console and
windowed modes, including redirected keyboard input in console mode.
