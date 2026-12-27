# Sanyo VM-4092 for the Apple-1

![Woz Monitor displaying FF00.FF7F](monitor.jpg)

This build runs ntvao in a resizable window with a 40 × 24 monochrome display. The 280 × 192 raster uses a hand-drawn 5 × 7 uppercase font, a blinking @ cursor, scanlines, curved glass and a soft halo. The cabinet follows this [VM-4092 front-panel photo](https://www.applefritter.com/files/styles/95-percent/public/2019/08/05/VM-4092%20front.jpg?itok=jOBKgyoZ).

## Build and run

On Ubuntu or WSLg, install `build-essential pkg-config libsdl2-dev`. On macOS, install the Xcode command line tools and run `brew install pkg-config sdl2`. From the ntvao root, run

```sh
./sanyo/m.sh
./sanyo/sanyo
```

On Windows, install Visual Studio C++ and the Windows SDK. From the ntvao root, run

```bat
sanyo\m.bat
ntvao.exe -sanyo
```

On Windows, `sanyo\m.bat` locates MSVC and calls the root release build script. The standard debug and release builds both produce one `ntvao.exe` with console and native GDI support. Omit `-sanyo` for the console. Neither build needs another emulator binary, a font download or a sibling repository.

## Try it

At the backslash prompt, type `FF00.FF7F` and press Return to examine the monitor ROM as shown above. Type `E000R` to enter BASIC. To start a sample directly, run `./sanyo/sanyo hello.hex` or `ntvao.exe -sanyo hello.hex`. The usual ntvao command-line options apply. Omit `-c` and `-x` to stay in the monitor after the program returns.

* F11 toggles fullscreen. The cabinet keeps its proportions as you resize the window.
* Left-click a knob to increase its setting and right-click to decrease it. On macOS and Linux, you can also Shift-click to decrease or scroll over a knob to adjust it in either direction. H-HOLD and V-HOLD shift the picture horizontally and vertically. BRIGHT changes black level and CONTRAST changes signal gain.
* Ctrl+R resets the Apple-1. Ctrl+L reads a file as keyboard input. Ctrl+Q exits at the next keyboard poll.
* Click POWER or close the window to quit, even if the program never reads the keyboard.

The renderer adapts the [Kaypro rasterizer](https://github.com/davidly/ntvcm/tree/main/kaypro) and the window handling from the [IBM PC frontend](https://github.com/davidly/ntvdm/tree/main/pc). The display reads Apple-1 output directly and sends keys through the same keyboard emulation as the console build.

## Smoke tests

On macOS or Linux, run `./sanyo/smoke.sh`. It builds a temporary executable, toggles F11 twice through SDL, checks the restored dimensions, types `ff00.ff03` and checks the Woz Monitor response. No keyboard automation permissions or xdotool are needed. For headless Linux use `SDL_VIDEODRIVER=dummy ./sanyo/smoke.sh` or `xvfb-run -a ./sanyo/smoke.sh`.

On Windows, build first, close other Sanyo windows and run `pwsh -File sanyo\smoke.ps1`. The test runs the same `ntvao.exe` in console and windowed modes. It checks console output, keyboard input in both modes, fullscreen and window restoration.
