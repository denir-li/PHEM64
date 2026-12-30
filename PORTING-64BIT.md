# PHEM 64-bit port: step 1 (native core)

## Where the code comes from
- `app/src/main/jni/SrcShared`: three-way merge. Base POSE 3.5, one side pose64
  (commit 2f143aa, GPLv3), other side PHEM 1.44. pose64's Qt remote-control files are left out.
- `app/src/main/jni/SrcAndroid`: PHEM 1.44, ported to LP64.
- The combined work is GPLv3 (`LICENSE-GPLv3.txt`). `assets/HostFS.prc` is PHEM's original
  binary; its Palm-derived source is NOT included because Palm's sample licence forbids it.

## Fixed on top of the merge
- `HostOpenDir`/`HostTmpFile` returned truncated host pointers, so HostFS cards looked empty on 64-bit
  hosts. They now use 32-bit handles, like `HostFOpen`.
- `EmExgMgr` pointer was stored in a 32-bit guest field; now a token.
- `HostGetVolSize/Free` clamped with LONG_MAX, which is not 2 GB on LP64.
- `HostFOpen` registered each file twice after the merge (double fclose).
- Some `(uintptr_t)` casts turned host pointers into guest addresses (`HostTmpNam`, ExgMgr logging).
- JNI: JNIEnv was shared across threads and class local refs were kept as globals. ART aborts on both.
- App thread waited on a condition variable without holding its mutex.
- Corrupt ROM headers could read outside the buffer in `Card::CheckChecksum`.

## Behaviour that now differs from PHEM 1.44 (inherited from pose64)
- Cycle-accurate timers and throttling to 1x real-device speed; the CPU thread sleeps when idle.
- Button input is state-based; UI painting no longer suspends the CPU thread.

## Verified
- All 178 sources compile and link (no undefined symbols) for aarch64, armv7 and x86_64 with
  clang/libc++ against musl or glibc. NOT yet built with the Android NDK (bionic).
- `tests/hostjvm`: x86_64 build loaded in a real JVM with -Xcheck:jni, running a tiny home-made
  68k ROM: session start, card mount, directory listing, volume size, input, save, restore, restart.
- NOT tested: a real Palm OS ROM, sound, HotSync, networking, app installation, ARM execution.

## Still to do (step 2)
Gradle/AGP/NDK versions and ABI filters (the old arm/intel flavors exclude arm64), AndroidX,
storage access, NmeaListener, notifications.

## Step 2: Android side (2.0-alpha1)

- AGP 8.7.3, Gradle 8.9, JDK 17, NDK 27.2.12479018; compileSdk 35, targetSdk 34, minSdk 24.
- ABIs: arm64-v8a, armeabi-v7a, x86_64 (one APK).
- AndroidX replaces the support libraries.
- Storage: `/sdcard/phem`, via "All files access" on Android 11+.
- GPS: `OnNmeaMessageListener`; location permission requested when enabled; `$GN` fixes are rewritten to `$GP`.
- Palm LED: notification channel.
- Sound: no longer an Android Service.

### Build

- GitHub: push this folder to a repository; the "Build APK" workflow uploads `PHEM64-debug-apk`.
- Local: open in Android Studio, or run `gradle assembleDebug` with the SDK installed.

Each CI run signs with a new debug key, so uninstall the old APK before installing
a new one. Data in `/sdcard/phem` is kept.

### Not verified

No Gradle build has been run. Java was type-checked against android-23 plus stubs for
newer and AndroidX APIs; native sources were syntax-checked against bionic headers
(API 24), not linked with the NDK.

## Fossil Wrist PDA and watches (2.0-alpha2)

- New device "Fossil Wrist PDA" (Palm OS 4.1.2): 68SZ328, UC1611 LCD controller, 8 MB RAM,
  no Graffiti area. Ported from CloudpilotEmu (GPLv3) plus Denir Li's
  `cloudpilot-fossil-wrist-pda.patch`. The 68SZ328 was only a stub in PHEM and POSE 3.5.
- Fixes found on the way: buttons were rarely polled while the guest dozes at a low clock
  rate; boot keys stayed pressed if the ROM executes RESET while booting.
- Watch mode (same APK, enabled if the device reports `android.hardware.type.watch`):
  files live in `/sdcard/Android/data/com.perpendox.phem/files`, the first usable ROM in
  `roms` is started automatically, swipe-to-dismiss is off.
  Round: buttons in the ring. Square: long press shows the buttons.
  Holding "back" for 3 seconds offers a reset.

Tested with the real ROM on x86-64 inside a Java VM: setup, launcher, all buttons,
save/restore, soft/no-extensions/hard reset. Not tested: any watch, ARM execution, sound,
HotSync, IrDA, installing applications. Alarm and backlight are unverified.
