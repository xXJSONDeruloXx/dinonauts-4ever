# JeepHost

## Native archive library

The C++20 reader runs independently of the Windows launcher. Build with a 64-bit compiler on Windows or Linux.

    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    ctest --test-dir build --output-on-failure
    build/jeep-inspect path/to/disc.iso

Pass a single BAG or a 2048-byte-sector ISO 9660 image up to 1 GiB. The inspector validates archive tables and emits JSON totals without writing any assets. Only root-level BAG files are scanned. Multi-extent and interleaved records are unsupported. Entry spans borrow the original input buffer. Keep that buffer alive while using them. Structural validation does not check payload integrity or execute scripts.

## Original-engine reference

Windows x64 launcher and private-desktop regression runner for an original Win16 JEEP installation. The original engine runs under [WineVDM 0.9.0](https://github.com/otya128/winevdm/releases/tag/v0.9.0). This repository contains no game files, WineVDM binaries, or game logic.

## Setup

Use a Windows developer prompt with MSVC, Windows SDK, CMake and Ninja.

    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    python test_smoke.py

Extract the portable WineVDM release to a local folder. Use your own trusted game disc extracted to a short local path, preserving its subdirectories. Copy the installed game directory containing JEEP.INI, SYSTEM.BAG, GOTOMAP.BAG and GOTOACT.BAG to a separate writable profile. In that copy set datapath to the absolute disc directory with a trailing backslash. The tested profile uses general_midi for musicdevice. Use a separate test profile and WineVDM directory for simultaneous play and testing.

## Run

    build\jeep.exe C:\vdm\otvdmw.exe C:\disc\WINJEEP.EXE C:\profile

The host requests 256-color compatibility for the child and adjusts the game client to 640×480. Set JEEP_DEFAULT_COLOR=1 to compare with ordinary Windows color handling.

## Headless testing

Run from a logged-in Windows session. No screen interaction, administrator access or desktop switching is needed. A private desktop separates the windows and input. It does not isolate filesystem changes or audio. Only run trusted programs. Test processes are terminated after the deadline, so use disposable profiles.

    python smoke.py C:\runs\new01 --run build\jeep.exe C:\vdm\otvdmw.exe C:\disc\WINJEEP.EXE C:\profile
    python smoke.py C:\runs\new01

The first command runs a 50-second startup test. The second rechecks the JSONL log without launching the game. JSON on stdout reports checks. Exit 0 indicates a pass, 1 a failed assertion, 2 a runner error. Python 3.10+ uses only the standard library. Keep run directories private. Expect about 60 MiB per run.

For custom runs supply a fresh output directory, duration in seconds (1–600) and optional clicks in strictly increasing milliseconds with client coordinates.

    build\jeep.exe C:\vdm\otvdmw.exe C:\disc\WINJEEP.EXE C:\profile C:\runs\new02 60 34000,446,446 38000,446,350

The native runner emits JSONL to stdout and captures one BMP per second. Each frame records elapsed milliseconds, distinct RGB count, pure black pixel count, and a non-cryptographic fingerprint. Input events report dispatch only. Check subsequent frames for the effect. The native exit code tests basic capture and dispatch. Use the Python checker for scene heuristics.

These thresholds were calibrated on one 1995 Windows copy. Timings can vary. The checks detect common startup regressions, not fidelity to a reference engine. They do not verify audio, later navigation, minigames, saves or completion.
