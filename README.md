# Dinonauts 4ever · JEEP Native

A native C++20 runtime for the 1995 Windows edition of **Dinonauts: Adventures in Space**. Bring your own disc image. The native player reads the game's original scripts, artwork, animations, bitmap font and voices from the ISO. Pinball also reads the board geometry and scoring table from the data segment of the disc's WINJEEP.EXE. All gameplay runs in native code. The player never executes the Win16 program.

**[Download for Windows x64](https://github.com/xXJSONDeruloXx/dinonauts-4ever/releases/latest/download/JeepNative-Windows-x64.zip)** · [Release notes](https://github.com/xXJSONDeruloXx/dinonauts-4ever/releases/latest)

## DOSBox and native captures

These pairs show the same scenes. Click either image to inspect its original 640×480 pixels. The two runs have independent clocks, so moving objects and palette cycles can differ.

| DOSBox · Windows 3.1 | JEEP Native |
|:---:|:---:|
| [![Title screen with black character interiors](docs/dos-title.png)](docs/dos-title.png) | [![Title screen with the character colors restored](docs/native-title.png)](docs/native-title.png) |
| [![Opening menu with the Windows title bar](docs/dos-menu.png)](docs/dos-menu.png) | [![Opening menu showing the full bottom border](docs/native-menu.png)](docs/native-menu.png) |
| [![Flight scene with dark windows and engine](docs/dos-space.png)](docs/dos-space.png) | [![Flight scene with colored windows and engine](docs/native-space.png)](docs/native-space.png) |
| [![Control room with orange viewport](docs/dos-room.png)](docs/dos-room.png) | [![Control room with blue viewport and colored instruments](docs/native-room.png)](docs/native-room.png) |
| [![Planet map with blue sun](docs/dos-map.png)](docs/dos-map.png) | [![Planet map with yellow sun](docs/native-map.png)](docs/native-map.png) |
| [![Scaler after 4.17 seconds of holding right](docs/dos-scaler.png)](docs/dos-scaler.png) | [![Native scaler after the same hold](docs/native-scaler.png)](docs/native-scaler.png) |
| [![Gravity room after selecting the purple dinosaur and falling down](docs/dos-gravity.png)](docs/dos-gravity.png) | [![Native gravity room after the same selection and fall](docs/native-gravity.png)](docs/native-gravity.png) |
| [![Pinball 3.384 seconds after launch](docs/dos-pinball.png)](docs/dos-pinball.png) | [![Native pinball at the same time, with 225 points](docs/native-pinball.png)](docs/native-pinball.png) |
| [![DOSBox pinball after all five balls, 59,165 points](docs/dos-five.png)](docs/dos-five.png) | [![Native pinball after the same five launches, 59,165 points](docs/native-five.png)](docs/native-five.png) |
| [![Crane arrow assembled with three blocks in DOSBox](docs/dos-crane.png)](docs/dos-crane.png) | [![Crane arrow assembled with the native joystick and magnet](docs/native-crane.png)](docs/native-crane.png) |
| [![Roman numerals at 11:37 PM in DOSBox](docs/dos-clock.png)](docs/dos-clock.png) | [![Native Roman numerals and alarm hand at 11:37 PM](docs/native-clock.png)](docs/native-clock.png) |
| [![Musitron entrance with black instruments in DOSBox](docs/dos-arrival.png)](docs/dos-arrival.png) | [![Musitron entrance with native instrument colors](docs/native-arrival.png)](docs/native-arrival.png) |

The left column uses DOSBox SVN, the Windows 3.1 S3 640×480 true-color driver and original game. Capture used windowed surface output with no scaler and mouse locking disabled. The first five pairs come from continuous play. The activities use isolated starts and muted output. The title bar is part of the guest display. Results may differ with other drivers or configurations.

The right column comes straight from the native framebuffer. The renderer reads the background palette and applies the animation files' palette offsets. This recovers colors missing in the DOSBox title and flight captures. The screenshots document this particular comparison. They do not certify every color, transition or animation against period hardware.

## Try the Windows build

Extract the ZIP. Drag your `DINONAUTS.iso` onto `Play.cmd`, or put the ISO beside it and double-click `Play.cmd`. The launcher starts muted. Press **F8** for sound.

If you built the player from source, run it from the command line.

    build\jeep-native.exe "D:\path\to\DINONAUTS.iso"

Click the original hotspots. In the puzzle, pick a grid size to scramble the picture. In the crane room, hold an arrow to move, click the magnet switch to pick up or drop a piece, and click the folded upper corners of the blueprint to browse designs. The first design uses a square with two triangles balanced on top. On the scaler, hold the arrows to transfer size between the two characters.

The player keeps the 4:3 aspect ratio and uses Windows audio for the disc's voices, effects and General MIDI tracks. The MIDI sequencer uses a temporary file during playback.

| Key | Action |
|---|---|
| F5 / F9 | Save / load a native input replay in `%LOCALAPPDATA%\JeepNative\quick.save` |
| F8 | Toggle all native audio, including MIDI. Set `JEEP_MUTE=1` before launching to start muted. |
| Escape | Quit |
| Home / M | Jump to the opening / map for development |
| Left or Backspace / Right | Previous / next master entry |

## What works

The automated journey starts at boot and uses 109 timed clicks to visit the seven planets, repair the machine, reach the final destination, roll credits and return to the map. The extended route uses 185 clicks. It also plays the optional introduction, launches all eight activities from the control room, tries alternate stadium choices, tests the six Chronos videos and opens the zoo map.

The extended run enters **148 of 149 master entries** through gameplay, including brief redirects. The exception is slot 69, a duplicate map redirect bypassed by the two neighboring scripts. The test renders 131 distinct entries at its sampling points. Both routes reload a saved input replay and check the final frame and script flags. The tests use accelerated game time with long waits between clicks. They do not prove every interaction works in real time.

The separate activity tests exercise tile swaps, keyboard recording and playback, crane stacking, pinball collisions, clock controls, scaling, gravity changes and slideshow soundtracks. On the repair screen, each tool and part has a cursor with its own pickup point.

**Known differences.** Pinball flipper input and custom layouts, crane objectives, clock alarms, scaling and some movement sequences remain approximate. Dialogue, music timing, palette cycles and transitions need more comparison. On the tested disc the decoder substitutes two damaged rows in one `cityclk1.mbm` frame from the next frame and realigns the remaining original rows. The ISO stays read-only. Quick saves depend on the runtime version and the disc. New saves preserve the clock's starting minute. In-progress sounds may restart or be skipped on load. The player does not import original saves.

## Headless native testing

These commands run without a virtual desktop or graphics driver. The audit enters each scripted slot and renders at zero and four seconds. Repeated entries in the master list count separately. Activity slots are reported separately.

    build/jeep-native disc.iso --verify
    build/jeep-native disc.iso --audit
    build/jeep-native disc.iso --exercise
    build/jeep-journey disc.iso
    build/jeep-journey disc.iso --branches
    build/test_activity disc.iso
    build/jeep-native disc.iso machine.sct 90000,55,36 92600@320,240:tool.ppm 93000,568,89 95500@320,240:part.ppm
    build/jeep-native disc.iso scaler.app 1000:before.ppm 1100,365,300,4200 5500:middle.ppm 6000,365,300,7000 13500:after.ppm
    build/jeep-native disc.iso xxxclock.app --minute 1439 0,405,380 54:before.ppm 55:midnight.ppm 1000:after.ppm
    build/jeep-native disc.iso xxxclock.app --minute 1417 0,230,435 0:roman.ppm

Drag a hand or click it and then click its destination. The blue hand sets a 12-hour alarm. Select a sound from the three icons above the Alarm button. The button clears the selection. To compare the three dial styles at 11:37 PM, we aligned the DOSBox image by the 10-pixel title bar. All 65,985 pixels in the dial area (x 185–449, y 91–339) matched for each style.
    build/jeep-native disc.iso boot.sct 32000:title.ppm 34000,446,446 36500:menu.ppm 38000,446,350 43000:space.ppm 67000,595,447 70000:room.ppm 118000,595,447 122000:map.ppm

Use `--minute N` immediately after the page name to set the initial clock to N minutes after midnight (0–1439). Otherwise it starts at the host's local time. The example above checks the clock crossing midnight. In a muted DOSBox run the right arrow advanced 77 minutes in about 4.2 seconds. Both arrows now step one minute per 55 ms.

Each event is an elapsed time in milliseconds followed by a colon and output path, or a comma and the two click coordinates. Add `@x,y` before the colon to capture the script cursor at that position. Events are processed in order. JSON lines on standard output report the zero-based page, sprite count, pending events and unresolved references.

A fourth click field holds a control for the specified milliseconds. The scaler example holds right for 4.2 seconds and then another seven. Native snapshots and tests do not open an audio device.

The exercise run also tries hotspot centers from fresh scene states. On the tested disc it loaded all 149 entries including 16 activity slots and tried 779 actions with no unresolved references. This checks resource resolution and dispatch. A successful click can still produce the wrong behavior.

## Build and test

The C++20 reader runs independently of the Windows launcher. Build with a 64-bit compiler on Windows or Linux.

    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DJEEP_DISC="/absolute/path/to/disc.iso"
    cmake --build build
    ctest --test-dir build --output-on-failure
    build/jeep-inspect path/to/disc.iso

The interactive player requires Windows. Both Windows and Linux support the headless commands. Omitting JEEP_DISC runs only the synthetic archive test under CTest. Keep the build directory and disc out of Git.

Pass a single BAG or a 2048-byte-sector ISO 9660 image up to 1 GiB. The inspector validates archive tables and emits JSON totals without writing any assets. Only root-level BAG files are scanned. Multi-extent and interleaved records are unsupported. Entry spans borrow the original input buffer. Keep that buffer alive while using them. Structural validation does not check payload integrity or execute scripts.

## Original-engine reference

The separate Windows x64 reference harness runs the original engine under [WineVDM 0.9.0](https://github.com/otya128/winevdm/releases/tag/v0.9.0) or a local DOSBox installation. No game archives, disc images or third-party executables are included. The PNGs above are documentation captures.

### Setup

Use a Windows developer prompt with MSVC, Windows SDK, CMake and Ninja.

    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    python test_smoke.py

Extract the portable WineVDM release to a local folder. Use your own trusted game disc extracted to a short local path, preserving its subdirectories. Copy the installed game directory containing JEEP.INI, SYSTEM.BAG, GOTOMAP.BAG and GOTOACT.BAG to a separate writable profile. In that copy set datapath to the absolute disc directory with a trailing backslash. The tested profile uses general_midi for musicdevice. Use a separate test profile and WineVDM directory for simultaneous play and testing.

### Run the original

    build\jeep.exe C:\vdm\otvdmw.exe C:\disc\WINJEEP.EXE C:\profile

The host requests 256-color compatibility for the child and adjusts the game client to 640×480. Set JEEP_DEFAULT_COLOR=1 to compare with ordinary Windows color handling.

### Headless reference testing

For a muted test of the original, point `silent_reference.py` at the private-desktop runner, your DOSBox SVN executable, a prepared Windows 3.1 guest directory, your ISO and a fresh output path. The guest root should contain WINDOWS, RUNEXIT.EXE and DINONAUT with the installed profile. Use a trusted local guest. The tool copies it to a temporary folder, disables mixer output and MIDI in a fresh DOSBox configuration, and keeps the original guest and ISO unchanged.

    python silent_reference.py build\jeep.exe C:\dos\dosboxsvn.exe C:\guest C:\disc.iso C:\runs\pinball --slot 61 --seconds 36 --period 100 --click 9600,435,478,130

Omit `--slot` for a normal boot. A nonzero slot substitutes the desired entry in a temporary master script for isolated startup tests. Navigation from that entry can differ from normal gameplay. Repeat `--click` for additional input. The runner samples during holds, stores BMPs and capture.jsonl, then prints a JSON summary. The 100 ms example takes about 420 MiB. The guest mouse driver applies acceleration, so check clicks against the recorded frames. The native CLI uses direct 640×480 coordinates.

For the full first pinball shot, run the same command with a fresh directory and `--seconds 45`. Leave the flipper alone. The original and native player both drained the first ball at about 30.2 seconds with **11,530 points**. Across two muted reference runs, 422 tracked ball centers matched native positions within 100 ms after accounting for the guest title bar. This checks one starting layout and one input sequence.

The activity test checks exact ball centers and cumulative scores at 16 points with a 100 ms timing tolerance, then checks the drain, final score and independence from render cadence. It also tests a timed flipper hit and moving a bumper during play. The simulation uses 55 ms ticks, integer hit tests and fractional velocity. The table reader targets the tested 1995 Windows edition.

For the complete five-ball comparison, use these arguments after the reference output directory. The native command replays the same launch schedule. The windowed DOSBox guest and native player have different mouse coordinates.

    --slot 61 --seconds 193 --period 550 --click 9600,435,478,130 --click 42500,435,478,130 --click 66500,435,478,130 --click 79000,435,478,130 --click 127000,435,478,130
    build/jeep-native disc.iso pinball.app 9600,550,438 42500,550,438 66500,550,438 79000,550,438 127000,550,438 180000:finished.ppm

Both runs scored **11,530 → 17,765 → 23,265 → 42,850 → 59,165**. The regression test checks all five totals. Use a fresh session for this comparison because the jet bumpers use a sequence of pseudorandom impulses.

### WineVDM and custom reference commands

Run from a logged-in Windows session. No screen interaction, administrator access or desktop switching is needed. A private desktop separates the windows and input. It does not isolate filesystem changes or audio. Only run trusted programs. Test processes are terminated after the deadline, so use disposable profiles.

    python smoke.py C:\runs\new01 --run build\jeep.exe C:\vdm\otvdmw.exe C:\disc\WINJEEP.EXE C:\profile
    python smoke.py C:\runs\new01

The first command runs a 50-second startup test. The second rechecks the JSONL log without launching the game. JSON on stdout reports checks. Exit 0 indicates a pass, 1 a failed assertion, 2 a runner error. Python 3.10+ uses only the standard library. Keep run directories private. Expect about 60 MiB per run.

For custom runs supply a fresh output directory, duration in seconds (1–600) and optional clicks in strictly increasing milliseconds with client coordinates. A fourth comma-separated number holds the mouse button for that many milliseconds. Capture continues during holds. Set `JEEP_CAPTURE_MS=250` to sample four times per second. The default is 1000 ms. For silent DOSBox runs set `nosound=true` and `mididevice=none` in the private test configuration.

    build\jeep.exe C:\vdm\otvdmw.exe C:\disc\WINJEEP.EXE C:\profile C:\runs\new02 60 34000,446,446 38000,446,350
    build\jeep.exe C:\dos\DOSBox.exe C:\dos\test.conf C:\dos C:\runs\dos01 162 42000,446,446 47000,380,305 78000,457,468 86000,457,475 145000,457,475
    build\jeep.exe build\jeep-native.exe C:\disc.iso C:\runs C:\runs\native01 56 34000,446,446 38000,446,350 47000,595,447 52000,595,447

The native runner emits JSONL to stdout and captures one BMP per second. Each frame records elapsed milliseconds, distinct RGB count, pure black pixel count, and a non-cryptographic fingerprint. Input events report dispatch only. Check subsequent frames for the effect. The native exit code tests basic capture and dispatch. Use the Python checker for scene heuristics.

These thresholds were calibrated on one 1995 Windows copy. Timings can vary. The checks detect common startup regressions, not fidelity to a reference engine. They do not verify audio, later navigation, minigames, saves or completion.

### Compare scene rendering

    python capture_scenes.py build\jeep.exe C:\vdm\otvdmw.exe C:\disc\WINJEEP.EXE C:\profile C:\runs\matrix
    build\jeep-compare C:\disc.iso C:\runs\matrix > comparison.csv

The Python tool swaps each target scene into the starting slot of a disposable SYSTEM.BAG and runs the Windows original under WineVDM for four seconds. Add `--slots 2 14` for a quick title and map capture. The comparator expects a complete run and returns a failure for missing or invalid captures.

For each of 115 distinct scene scripts, the comparator takes the last original capture and checks every pixel against native frames at 100 ms intervals from 0 to 4.5 seconds or until the scene changes. On the tested copy the best frame per scene averaged **98.93% exact RGB agreement** across 640×480 pixels. Static backgrounds can dominate this number. The test excludes activities and routing scripts, allows different animation phases and measures neither gameplay nor audio. The five DOSBox examples above come from a separate continuous run.

### Script timing

I ran short timing probes with the original executable and disposable copies of the boot script in muted DOSBox. Each probe showed the same blank background before advancing. The timer runs measured time until the page changed. The voice runs measured the added delay relative to playing the same voice with no pause.

| Instruction | Measured delay | Native model |
|---|---:|---:|
| `timer 60` | 3.19 s | 3.30 s |
| `timer secs 3` | 5.00 s | 4.95 s |
| `pause 40` | 2.25 s | 2.20 s |
| `pause secs 3` | 5.00 s | 4.95 s |

The interpreter uses 55 ms per tick and 30 ticks per script second for these commands. Reference frames were sampled every 200–250 ms. These are estimates from one guest configuration.

For motion studies use a separate directory with, for example, `--slots 27 110 --seconds 20`. The ship in scene 110 plays three bitmaps for 25 passes at three ticks per bitmap. The first leg takes 12.375 seconds in the native engine. In a muted DOSBox replay the first red ship pixel in the upper sky moved from x=599 to x=487 between 7,703 and 14,625 ms after launch. Native entered the scene directly and moved from x=598 to x=486 between 4,848 and 11,770 ms.

The Musitron comparison uses an isolated start at slot 32. Three walkers each play three animation passes. Repeated poses count toward playback time, while the number of distinct bitmap records determines the fixed-point movement increment. The native test checks the three arrival switches at 2,640, 4,290 and 6,600 ms. The DOSBox instrument colors also differ from the separate Win16 reference used for the scene comparison.
