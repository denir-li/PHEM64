# PHEM64：重生的 Palm 硬體模擬器

[English](README.md) | **正體中文**

PHEM64 是可在 64 位元 Android 與 Wear OS 手錶上執行的 Palm OS（Motorola 68k）模擬器。它延續了
[PHEM](https://web.archive.org/web/20190429145551/http://www.perpendox.com/phem/)：
一款將 Palm OS Emulator（POSE）移植到 Android、但官網已經關閉的應用程式。

感謝 [Florin9doi/PHEM](https://github.com/Florin9doi/PHEM) 熱心備份並公開 PHEM 原始碼，
這個新世代版本才得以延續開發。

> **目前狀態：實驗階段（2.0-alpha2）。** 尚未在任何實體手機或手錶上執行過，
> 詳見[測試狀況](#測試狀況)。

## 功能展示

Fossil Wrist PDA（Palm OS 4.1.2）在模擬器核心上的執行畫面，以 x86_64 電腦上的測試程式擷取，並非手機或手錶實機照片。本專案不附 ROM。

| 首次開機設定 | 程式啟動器 | 通訊錄 |
|:---:|:---:|:---:|
| <img src="docs/screenshots/setup.png" width="200" alt="首次開機設定"> | <img src="docs/screenshots/home.png" width="200" alt="程式啟動器"> | <img src="docs/screenshots/address.png" width="200" alt="通訊錄"> |

| 行事曆 | 計算機 |   |
|:---:|:---:|:---:|
| <img src="docs/screenshots/datebook.png" width="200" alt="行事曆"> | <img src="docs/screenshots/calc.png" width="200" alt="計算機"> | |

### AlphaSmart Dana

Dana 的 560 x 160 寬螢幕：程式啟動器與 AlphaWord。擷取方式同上。

<img src="docs/screenshots/dana-home.png" width="640" alt="Dana 程式啟動器">

<img src="docs/screenshots/dana-alphaword.png" width="640" alt="Dana 上的 AlphaWord">

以 [DTRE](https://github.com/denir-li/DTRE) 與 [DIME](https://github.com/denir-li/dime) beta 8（未附）在記事本輸入中文：

<img src="docs/screenshots/dana-chinese.png" width="640" alt="在 Dana 上輸入中文">

### 手錶版面配置

以下為示意圖，並非實機截圖。由左至右：圓形手錶（按鍵位於外圈）、方形手錶全螢幕、方形手錶叫出按鍵面板。

<img src="docs/screenshots/watch-layouts.png" width="640" alt="手錶版面配置">

## 相較於 PHEM 1.44 的新內容

- 原生核心支援 64 位元：單一 APK 內含 `arm64-v8a`、`x86_64` 與 `armeabi-v7a`
- 模擬核心併入 [pose64](https://github.com/clintonthegeek/pose64) 的成果：週期精確的計時器、
  執行速度比照實機、閒置時 CPU 休眠
- 配合新版 Android 更新：AndroidX、分區儲存、通知頻道、新版 NMEA API
- 新增機種：**Fossil Wrist PDA**（Palm OS 4.1.2，DragonBall SuperVZ 68SZ328）
- 新增機種：**AlphaSmart Dana**（Palm OS 4.1，DragonBall VZ），支援寬螢幕與鍵盤
- 支援圓形與方形螢幕的手錶模式

## 支援機種

- **承襲自 POSE：** Palm、Handspring、TRG/HandEra、Symbol 的 68k 機種，
  Palm OS 1.0 至 4.x
- **本專案新增：** Fossil Wrist PDA、AlphaSmart Dana

需要 Android 7.0（API 24）以上。舊款 Android Wear 手錶需升級至 Wear OS 2.0 以上。

**本專案不附任何 ROM 映像檔。** 請使用自行從實機傾印、或您有權使用的 ROM。

## 安裝與設定

### 手機或平板

1. 安裝 APK，依提示授予「所有檔案存取權」（Android 11 以上）。
2. 將 ROM 檔放入 `/sdcard/phem/roms/`。
3. 建立新的工作階段，選擇 ROM、機種與記憶體大小。

解除安裝後，`/sdcard/phem` 內的資料仍會保留。

### 手錶

1. 在手錶上啟用開發人員選項與 ADB 偵錯。
2. `adb install app-debug.apk`
3. 先開啟一次 App，讓它建立資料夾。
4. `adb push your.rom /sdcard/Android/data/com.perpendox.phem/files/roms/`
5. 再次開啟 App，會自動啟動第一個可用的 ROM。

**在手錶上解除安裝 App，會一併刪除 ROM 與存檔。**

## 手錶操作方式（Fossil Wrist PDA）

| Palm 按鍵 | 圓形螢幕（點按外圈） | 方形螢幕（長按叫出面板） |
|---|---|---|
| 返回 | 左 | 左上 |
| 搖桿上 | 上 | 中上 |
| 上翻頁 | 右上 | 右上 |
| 搖桿按下 | 右 | 左下 |
| 搖桿下 | 下 | 中下 |
| 下翻頁 | 右下 | 右下 |

- 直接點按 Palm 畫面即等同使用觸控筆。
- 按住**返回**鍵 3 秒，會詢問是否重置。
- 已停用「滑動關閉」，避免筆劃操作誤關 App。

## HotSync（Fossil Wrist PDA）

App 會模擬手錶的 USB 連接埠，並透過網路連接到電腦上的
[pilot-link](https://github.com/jichu4n/pilot-link)。

1. 將手機或手錶與電腦連接到同一個網路。
2. 在電腦上啟動 pilot-link；電腦的防火牆必須允許 TCP 連接埠 14238。

   ```sh
   pilot-xfer -p net:any -b backup      # 將所有資料備份到 backup 目錄
   pilot-xfer -p net:any -i program.prc # 安裝檔案
   ```
3. 在 Palm 上開啟 HotSync，點中間的圖示。
4. 第一次使用時，App 會詢問電腦的位址。日後若要變更，手機請至設定畫面，手錶則按住**返回**鍵 3 秒。

- 也可以先啟動 Palm 的 HotSync，再啟動 pilot-link。App 會持續重試，直到 Palm 放棄為止（約一分鐘多）。
- 同步期間請保持 App 開啟；切換到背景時，App 會暫停。
- 連線沒有加密，也沒有密碼，請只在可信任的網路中使用。
- 若在同步期間儲存工作階段，之後再載入時，該次同步會中斷。手錶會在一到兩分鐘後發現，也可以直接點
  Cancel。
- 若發生問題，請在 Android 記錄檔中尋找 `USB:`。

## AlphaSmart Dana

使用此機種時，手機會自動切換為橫向。手錶螢幕太小，不建議使用。

藍牙或 USB 鍵盤可直接當成 Dana 的鍵盤（以美式 ROM 為準）；螢幕鍵盤則可用來輸入文字。

| Dana 按鍵 | 實體鍵盤 |
|---|---|
| Command | 右 Ctrl 或 Windows 鍵 |
| 選單 | 右 Alt 或 Menu |
| Home（程式啟動器） | Home |
| 尋找 | Insert |
| 行事曆、通訊錄、待辦事項、AlphaWord | F9、F10、F11、F12 |
| 開關機 | App 選單中的「電源」 |

記憶卡請使用 PHEM 的記憶卡模擬功能：卡片會出現在程式啟動器中，也能直接執行卡片上的程式。
尚未模擬 Dana 真正的 SD 卡插槽、USB、紅外線與 Wi-Fi。

Dana 內建的 Screen 程式可將畫面左轉或右轉 90 度，此時請將手機直拿。

## 建置方式

需要 JDK 17、Gradle 8.9、Android SDK 35 與 NDK 27.2.12479018。

```sh
gradle assembleDebug
```

產出的 APK 位於 `app/build/outputs/apk/debug/`。

**使用 GitHub Actions：**「Build APK」工作流程會上傳名為 `PHEM64-debug-apk` 的成品。
Fork 出來的 repo 需先到 Actions 分頁啟用工作流程。每次建置都會使用新的除錯金鑰簽章，
安裝新版前請先移除舊版（手錶上會因此刪除資料）。

## 測試狀況

已在 x86_64 上，以桌面版 Java VM 載入原生函式庫驗證：

- 使用真實 ROM 的 Fossil Wrist PDA：初始設定、程式啟動器、六個按鍵、存檔與還原、
  軟重置、不載入擴充套件重置、硬重置
- Fossil Wrist PDA 與同一台電腦上的 pilot-link 進行 HotSync：安裝 520 KB 資料、內容完全相同的整機備份、
  取消、連線中斷，以及在 HotSync 期間還原工作階段
- 使用真實 1.5 版 ROM 的 AlphaSmart Dana：開機、程式啟動器、觸控筆、鍵盤、AlphaWord、開關機、
  背光、直式畫面（只試過其中一個方向）、安裝應用程式、從模擬記憶卡執行程式、存檔與還原、
  軟重置、不載入擴充套件重置、硬重置
- 以小型自製測試 ROM 進行的 PalmV 回歸測試

原生程式碼也已針對 arm64 與 32 位元 ARM 編譯，但**從未在 ARM 上實際執行**。

尚未測試：本原始碼的 Gradle/NDK 建置、任何手機或手錶、聲音、兩台裝置之間的 HotSync、IrDA、網路。
鬧鐘與 Fossil 的背光尚未確認。Dana 支援的 Android 端（橫向、鍵盤）只做過型別檢查。

歡迎附上 `adb logcat` 輸出回報問題。技術細節請參閱
[PORTING-64BIT.md](PORTING-64BIT.md)（英文）。

## 原始碼註解

Android 層，以及 PHEM64 在模擬核心中新增或修改的部分，都附有英文與正體中文註解；
沿用自 POSE 的程式碼則保留原有的英文註解。建議從以下檔案開始閱讀：

- `app/src/main/jni/SrcAndroid/PHEMNativeIF.cpp`：執行緒架構，以及 Java 與 C++ 之間的橋接
- `app/src/main/java/com/perpendox/phem/MainActivity.java`：App 生命週期
- `app/src/main/jni/SrcShared/Hardware/EmRegsSZFossil.cpp`：Fossil Wrist PDA 硬體
- `app/src/main/jni/SrcShared/Hardware/EmUsbDeviceSZ.cpp`：68SZ328 的 USB 裝置控制器
- `app/src/main/jni/SrcShared/Hardware/EmUsbHostSZ.cpp`：虛擬 USB 主機
- `app/src/main/jni/SrcShared/Hardware/EmUsbPipe.cpp`：供同步程式使用的資料通道
- `app/src/main/java/com/perpendox/phem/HotSyncBridge.java`：HotSync 的網路連線

## 來源與致謝

| 專案 | 用途 |
|---|---|
| [Palm OS Emulator（POSE）](https://github.com/bbarenblat/pose) 3.5，Palm, Inc. 與貢獻者 | 模擬核心 |
| [PHEM](https://web.archive.org/web/20190618190833/http://perpendox.com/phem/source.html) 1.44 | Android App 與 JNI 層 |
| [Florin9doi/PHEM](https://github.com/Florin9doi/PHEM) | 保存 PHEM 原始碼 |
| [pose64](https://github.com/clintonthegeek/pose64) | 64 位元修正與時序改進 |
| [Retro68](https://github.com/csnover/Retro68/tree/palmos/PalmUtils/poser)（palmos 分支），Colin Snover | AlphaSmart Dana 硬體模擬 |
| [DANA-emu](https://github.com/SamDelorean/DANA-emu) | Dana 硬體行為的參考資料，未使用其程式碼 |
| [CloudpilotEmu](https://github.com/cloudpilot-emu/cloudpilot-emu) | 68SZ328 與 Fossil 硬體模擬 |

Fossil Wrist PDA 支援同時參考了 Denir Li 的 CloudpilotEmu 修補檔。

## 授權

合併後的整體作品以 **GNU GPL v3** 散布（[LICENSE-GPLv3.txt](LICENSE-GPLv3.txt)）。
PHEM 與 POSE 的原始程式碼採用 GPL v2（[COPYING.txt](COPYING.txt)）。

`app/src/main/assets/HostFS.prc` 是 PHEM 隨附的原始二進位檔，不適用上述授權聲明：
其原始碼衍生自 Palm 範例程式，Palm 的範例授權不允許在此重新散布原始碼。

Palm、Palm OS、AlphaSmart、Fossil 與 Wear OS 為其各自擁有者的商標。本專案與這些公司無任何隸屬或背書關係。
