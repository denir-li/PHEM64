# PHEM64: The Palm Hardware Emulator, revived

**English** | [正體中文](README.zh-TW.md)

PHEM64 is a Palm OS (Motorola 68k) emulator for 64-bit Android and Wear OS watches. It continues
[PHEM](https://web.archive.org/web/20190429145551/http://www.perpendox.com/phem/), an Android
port of the Palm OS Emulator (POSE) whose official site has closed.

This fork exists thanks to [Florin9doi/PHEM](https://github.com/Florin9doi/PHEM), which backed up
the PHEM source code and made it public.

> **Status: experimental (2.0-alpha2).** It has not been run on any real phone or watch yet.
> See [Test status](#test-status).

## Screenshots

Fossil Wrist PDA (Palm OS 4.1.2) running on the emulator core, captured with a test harness on an x86_64 PC. These are not photos of a phone or watch. No ROM is included.

| First-run setup | Launcher | Address |
|:---:|:---:|:---:|
| <img src="docs/screenshots/setup.png" width="200" alt="First-run setup"> | <img src="docs/screenshots/home.png" width="200" alt="Launcher"> | <img src="docs/screenshots/address.png" width="200" alt="Address"> |

| Date Book | Calculator |   |
|:---:|:---:|:---:|
| <img src="docs/screenshots/datebook.png" width="200" alt="Date Book"> | <img src="docs/screenshots/calc.png" width="200" alt="Calculator"> | |

### AlphaSmart Dana

The 560 x 160 screen of the Dana: launcher and AlphaWord. Same test harness as above.

<img src="docs/screenshots/dana-home.png" width="640" alt="Dana launcher">

<img src="docs/screenshots/dana-alphaword.png" width="640" alt="AlphaWord on the Dana">

Chinese input in Memo Pad with [DTRE](https://github.com/denir-li/DTRE) and [DIME](https://github.com/denir-li/dime) beta 8 (not included):

<img src="docs/screenshots/dana-chinese.png" width="640" alt="Chinese input on the Dana">

### Watch layouts

A mock-up, not a device capture. Left to right: round watch with buttons in the ring, square watch full screen, square watch with the button panel shown.

<img src="docs/screenshots/watch-layouts.png" width="640" alt="Watch layouts">

## What is new compared with PHEM 1.44

- 64-bit native core: `arm64-v8a` and `x86_64`, plus `armeabi-v7a`, in one APK
- Emulation core merged with [pose64](https://github.com/clintonthegeek/pose64): cycle-accurate
  timers, speed throttled to the real device, idle CPU sleeps
- Updated for current Android: AndroidX, scoped storage, notification channels, new NMEA API
- New device: **Fossil Wrist PDA** (Palm OS 4.1.2, DragonBall SuperVZ 68SZ328)
- New device: **AlphaSmart Dana** (Palm OS 4.1, DragonBall VZ), with its wide screen and keyboard
- Watch mode for round and square screens

## Supported devices

- **Inherited from POSE:** 68k models from Palm, Handspring, TRG/HandEra and Symbol,
  running Palm OS 1.0 to 4.x
- **Added here:** Fossil Wrist PDA, AlphaSmart Dana

Requires Android 7.0 (API 24) or later. Old Android Wear devices need Wear OS 2.0 or later.

**No ROM images are included.** Use a ROM you dumped from your own device or are otherwise
entitled to use.

## Install and set up

### Phone or tablet

1. Install the APK and grant "All files access" when asked (Android 11 or later).
2. Put your ROM files in `/sdcard/phem/roms/`.
3. Start a new session and choose the ROM, device and memory size.

Your data stays in `/sdcard/phem` when you uninstall the app.

### Watch

1. Enable developer options and ADB debugging on the watch.
2. `adb install app-debug.apk`
3. Open the app once so that it creates its folders.
4. `adb push your.rom /sdcard/Android/data/com.perpendox.phem/files/roms/`
5. Open the app again. The first usable ROM starts automatically.

**Uninstalling the app on a watch deletes the ROM and saved sessions.**

## Watch controls (Fossil Wrist PDA)

| Palm button | Round screen (tap the ring) | Square screen (long press for the panel) |
|---|---|---|
| Back | Left | Top left |
| Rocker up | Top | Top middle |
| Page up | Upper right | Top right |
| Rocker push | Right | Bottom left |
| Rocker down | Bottom | Bottom middle |
| Page down | Lower right | Bottom right |

- Tap the Palm screen to use it as the stylus.
- Hold **Back** for 3 seconds to be offered a reset.
- Swipe-to-dismiss is turned off so that pen strokes do not close the app.

## HotSync (Fossil Wrist PDA)

The app emulates the USB port of the watch and connects it to
[pilot-link](https://github.com/jichu4n/pilot-link) on a computer over the network.

1. Connect the phone or watch and the computer to the same network.
2. Start pilot-link on the computer. Its firewall must allow TCP port 14238.

   ```sh
   pilot-xfer -p net:any -b backup      # back up everything into the directory "backup"
   pilot-xfer -p net:any -i program.prc # install a file
   ```
3. On the Palm, open HotSync and tap the icon in the middle.
4. The first time, the app asks for the address of the computer. To change it later, use the settings
   on a phone, or hold **back** for three seconds on a watch.

- pilot-link may also be started after the Palm. The app keeps trying until the Palm gives up, which
  takes a bit more than a minute.
- Keep the app open during the sync. It pauses in the background.
- The connection is not encrypted and has no password. Only use it in networks you trust.
- If a session is saved during a sync and loaded later, that sync is lost. The watch notices this
  after one to two minutes, or when you tap Cancel.
- If something goes wrong, look for `USB:` in the Android log.

## AlphaSmart Dana

Phones switch to landscape for this device. Watches are too small for it.

A Bluetooth or USB keyboard acts as the keyboard of the Dana, assuming a US ROM. On-screen
keyboards work for typing text.

| Dana key | Physical keyboard |
|---|---|
| Command | Right Ctrl or the Windows key |
| Menu | Right Alt or Menu |
| Home (launcher) | Home |
| Find | Insert |
| Date Book, Address, To Do List, AlphaWord | F9, F10, F11, F12 |
| On/off | "Power" in the app menu |

For memory cards, use the card emulation of PHEM: the card shows up in the launcher, and programs
can be run from it. The real SD card slots, USB, infrared and Wi-Fi are not emulated.

The Screen application of the Dana can turn the picture by 90 degrees in either direction. Hold
the phone upright then.

## Build

Requires JDK 17, Gradle 8.9, Android SDK 35 and NDK 27.2.12479018.

```sh
gradle assembleDebug
```

The APK is written to `app/build/outputs/apk/debug/`.

**With GitHub Actions:** the "Build APK" workflow uploads the artifact `PHEM64-debug-apk`.
On a fork, enable workflows on the Actions tab first. Each run signs with a new debug key, so
uninstall the old APK before installing a new one (on a watch, this deletes your data).

## Test status

Checked on x86_64, with the native library loaded in a desktop Java VM:

- Fossil Wrist PDA with its real ROM: setup, launcher, all six buttons, save and restore,
  soft, no-extensions and hard reset
- HotSync of the Fossil Wrist PDA with pilot-link on the same PC: installing 520 KB, full backups with
  identical content, canceling, a lost connection, and restoring a session during HotSync
- AlphaSmart Dana with a real 1.5 ROM: boot, launcher, stylus, keyboard, AlphaWord, on/off,
  backlight, tall screen mode (one of the two directions), installing applications, running
  them from the emulated card, save and restore, soft, no-extensions and hard reset
- A PalmV regression test with a small synthetic ROM

The native code was also compiled for arm64 and 32-bit ARM, but **never executed on ARM**.

Not tested: a Gradle/NDK build of this tree, any phone or watch, sound, HotSync between two devices, IrDA,
networking. Alarm is unverified, and so is the backlight of the
Fossil. The Android side of the Dana support (landscape, keyboards) has only been type-checked.

Bug reports with `adb logcat` output are welcome. See [PORTING-64BIT.md](PORTING-64BIT.md)
for technical notes.

## Source comments

The Android layer and the parts PHEM64 added or changed in the emulation core have comments in
English and Traditional Chinese. Code inherited from POSE keeps its original English comments.
Good places to start reading:

- `app/src/main/jni/SrcAndroid/PHEMNativeIF.cpp`: threads and the bridge between Java and C++
- `app/src/main/java/com/perpendox/phem/MainActivity.java`: app lifecycle
- `app/src/main/jni/SrcShared/Hardware/EmRegsSZFossil.cpp`: Fossil Wrist PDA hardware
- `app/src/main/jni/SrcShared/Hardware/EmUsbDeviceSZ.cpp`: USB device controller of the 68SZ328
- `app/src/main/jni/SrcShared/Hardware/EmUsbHostSZ.cpp`: virtual USB host
- `app/src/main/jni/SrcShared/Hardware/EmUsbPipe.cpp`: data channel for a sync program
- `app/src/main/java/com/perpendox/phem/HotSyncBridge.java`: network connection for HotSync

## Origins and credits

| Project | Used for |
|---|---|
| [Palm OS Emulator (POSE)](https://github.com/bbarenblat/pose) 3.5, by Palm, Inc. and contributors | Emulation core |
| [PHEM](https://web.archive.org/web/20190618190833/http://perpendox.com/phem/source.html) 1.44 | Android app and JNI layer |
| [Florin9doi/PHEM](https://github.com/Florin9doi/PHEM) | Preserved PHEM source |
| [pose64](https://github.com/clintonthegeek/pose64) | 64-bit fixes and timing work |
| [Retro68](https://github.com/csnover/Retro68/tree/palmos/PalmUtils/poser) (palmos branch), by Colin Snover | AlphaSmart Dana hardware emulation |
| [DANA-emu](https://github.com/SamDelorean/DANA-emu) | Reference for the behavior of the Dana hardware; no code used |
| [CloudpilotEmu](https://github.com/cloudpilot-emu/cloudpilot-emu) | 68SZ328 and Fossil hardware emulation |

Fossil Wrist PDA support also builds on Denir Li's CloudpilotEmu patch.

## License

The combined work is distributed under the **GNU GPL v3** ([LICENSE-GPLv3.txt](LICENSE-GPLv3.txt)).
The original PHEM and POSE code is GPL v2 ([COPYING.txt](COPYING.txt)).

`app/src/main/assets/HostFS.prc` is the original binary shipped with PHEM. It is not covered by
the statement above: its source derives from Palm sample code, whose license does not allow
it to be redistributed here.

Palm, Palm OS, AlphaSmart, Fossil and Wear OS are trademarks of their owners. This project is not affiliated
with or endorsed by them.
