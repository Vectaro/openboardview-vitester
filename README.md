## OpenBoardView + V-I tester (fork)

This is a fork of [OpenBoardView](https://github.com/OpenBoardView/OpenBoardView) that adds a panel for a DIY V-I curve tester (analog signature analysis, Huntron Tracker style). The tester hardware, firmware and docs live in **[Vectaro/vi-tester](https://github.com/Vectaro/vi-tester)**. A ready Windows build is on the [releases page](https://github.com/Vectaro/vi-tester/releases).

All fork work is on the `vi-tester` branch (default), on top of upstream commit `cc76e69`. `master` tracks upstream unchanged.

**What the fork adds**

- Tester panel (F2): talks to the ESP32 tester over serial (921600 baud), shows the live V-I curve, per-range calibration (zero with open probes), auto range.
- Guided probing: walks you through the board net by net, records curves into `.vitest` sessions, compares a good board against a bad one and builds a report.
- Net analysis: predicts what a net should look like from the boardview (topology, BOM values, similar "twin" nets) so a reference board is optional.
- Choose what to check: board blocks, around a part, or a rectangle.
- TVW (Teboview) boardview support, ported from eagleview's TeboBoard.cpp (MIT, Pavel Kovalenko).
- UI: full Ukrainian/English translation, soft dark and light themes, noise reduction on curves.

New code is in `src/openboardview/Tester/` and `src/openboardview/FileFormats/TVWFile.*`; the rest are small edits to upstream files (menus, hotkeys, strings wrapped for translation, themes).

**Build** is the same as upstream (see below). Cross-compiling for Windows from Linux:

```
cmake -B win_build -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=Toolchain-mingw64-x86_64.cmake \
      -DSDL2_DIR=<SDL2-mingw>/x86_64-w64-mingw32/lib/cmake/SDL2
make -C win_build
```

On Windows with MSYS2 UCRT64: `pacman -S mingw-w64-ucrt-x86_64-{toolchain,cmake,SDL2,ninja}`, then `cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build`.

Debug environment variables: `VITESTER_DUMP=1|2` dumps the board analysis and areas, `VITESTER_REPORT=<file.vitest>` prints a session report to stderr.

Licensed under MIT, like upstream.

---

## Open Board Viewer [![Build Status](../../actions/workflows/make_packages.yml/badge.svg?event=push)](../../actions/)

Linux SDL/ImGui edition software for viewing .brd files, intended as a drop-in
replacement for the "Test_Link" software and "Landrex".


[![Walkthrough of OpenBoardView R7.2](http://img.youtube.com/vi/6CrNRo1UP5g/0.jpg)](http://www.youtube.com/watch?v=6CrNRo1UP5g "OpenBoardView R7.2 demonstration, with voice-over")

[![Demo Video](https://github.com/OpenBoardView/OpenBoardView/blob/master/asset/screenshot.png)]()


![Common net pin halo](https://github.com/OpenBoardView/OpenBoardView/blob/master/asset/screenshot-halo.png)

![Part searching](https://github.com/OpenBoardView/OpenBoardView/blob/master/asset/screenshot-partsearch.png)


### Features

- Annotations (per board database file)
- Part and pin sizes better represented
- Better outlining of irregular objects (such as connectors)
- Drag and drop
- Recently used file history
- Non-orthagonally orientated caps/resistors/diodes now drawn more realistically
- Adjustable DPI (for working on 2K/4K screens)
- Works with multiple concurrent instances


### TODO

- Decode more board formats
- Compound project/file format


### Prerequisites

#### macOS
	$ brew install cmake sdl2

If you get the following error after running `build.sh`:

	urllib.error.URLError: <urlopen error [SSL: CERTIFICATE_VERIFY_FAILED] certificate verify failed: unable to get local issuer certificate (_ssl.c:997)>


Run the script at `/Applications/Python3.x/Install Certificates.command`.


#### Ubuntu

For Ubuntu developers, you'll need the following packages at a minimum;

	$ apt-get install git build-essential cmake libsdl2-dev libgtk-3-dev

#### Fedora

For Fedora, you will need the following packages at a minimum;

	$ dnf install @development-tools

	$ dnf install SDL2-devel gtk3-devel fontconfig-devel cmake

### Installation

1. Clone the project
```
$ git clone --recursive 'https://github.com/OpenBoardView/OpenBoardView'
```
2. Build it
```
$ ./build.sh
```
3. Sign it (skip if you're not on running macOS)
```
$ codesign --force --deep --sign - ./openboardview.app
```
4. Run it!
```
$ ./bin/openboardview
```
...or...
```
$ ./openboardview.sh
```
...or...
```
$ open ./openboardview.app
```

### Usage

- Ctrl-O: Open file select dialog

- w/a/s/d: pan viewport over board
- x: Reset zoom and center
- Mouse scroll, -/=: Zoom out/in
- Mouse click-hold-drag, Numeric pad up/down/left/right: pan viewport over board
- Numeric pad +/-: zoom board
- Numeric pad 5: Reset zoom and center
- Space, Middle mouse click: Flip board
- R/./Numpad-Del: Rotate clockwise
- ,/Numpad-Ins: Rotate counter-clockwise

- /, Ctrl-F: Search
- ESC: Clear search results and selected parts

- p: Toggle pin display
- m: Mirror board across Y-axis

- L: Show net list
- K: Show part list
