// Interface between the emulator core and Android. The functions declared here are called by
// native code; most of them call back into PHEMNativeIF.java. The functions called by Java are
// declared in com_perpendox_phem_PHEMNativeIF.h.
// 模擬核心與 Android 之間的介面。此處宣告的函式由原生程式呼叫，多數會再回呼 PHEMNativeIF.java。由
// Java 呼叫的函式則宣告於 com_perpendox_phem_PHEMNativeIF.h。
#ifndef PHEMNativeIF_h
#define PHEMNativeIF_h

#include "EmDlgAndroid.h"
#include "EmStructs.h"

typedef enum {
   // Touch and key events passed from Java to the window
   // 由 Java 傳給視窗的觸控與按鍵事件
   PHEM_PEN_DOWN=0,
   PHEM_PEN_MOVE,
   PHEM_PEN_UP,
   PHEM_KEY
} PHEM_EVENT_TYPE;
   
typedef struct phem_evt {
  // x_pos and y_pos are pixels of the skin, not of the Android screen.
  // x_pos 與 y_pos 是外觀圖上的像素座標，不是 Android 螢幕座標。
  PHEM_EVENT_TYPE type;
  int x_pos;
  int y_pos;
} PHEM_Event;

typedef enum {
   PHEM_SOUND=0,
   PHEM_CLIPBOARD
} PHEM_CMD_TYPE;
 
// Uncomment to enable logging.
// 取消註解即可啟用記錄輸出（adb logcat，標籤為 libpose）。
//#define PHEM_LOGGING 1

// Only existed for experimental path for sound support
#if 0
typedef struct phem_cmd {
  PHEM_CMD_TYPE type;
  struct phem_cmd *next;
  int freq;
  int dur;
  int amp;
} PHEM_Cmd;
#endif

// Debugging
#if 0
void PHEM_Log_Place(int code);
void PHEM_Log_Hex(unsigned int code);
void PHEM_Log_Msg(const char *msg);
#endif

#ifdef PHEM_LOGGING
void PHEM_Logger_Place(int code);
void PHEM_Logger_Hex(unsigned int code);
void PHEM_Logger_Msg(const char *msg);
#define PHEM_Log_Place(x) PHEM_Logger_Place(x)
#define PHEM_Log_Hex(x)   PHEM_Logger_Hex(x)
#define PHEM_Log_Msg(x)   PHEM_Logger_Msg(x)
#else
#define PHEM_Log_Place(x)
#define PHEM_Log_Hex(x)
#define PHEM_Log_Msg(x)
#endif

// Directory that holds ROMs, skins, sessions and the card, set by SetPHEMDir
// 存放 ROM、外觀、存檔與記憶卡內容的目錄，由 SetPHEMDir 設定
const char *PHEM_Get_Base_Dir();

// Screen management
// 畫面管理。緩衝區格式為 RGB 565，大小等同目前的外觀。
void PHEM_Mark_Screen_Updated(int first, int last);
unsigned char *PHEM_Get_Buffer();
void PHEM_Reset_Window(int w, int h);

// Allow CPU thread to make JNI calls
// 讓 CPU 執行緒可以進行 JNI 呼叫
void PHEM_Bind_CPU_Thread();
void PHEM_Unbind_CPU_Thread();

// Clipboard management (CPU thread)
// 剪貼簿（由 CPU 執行緒呼叫）。PHEM_Get_Host_Clip 的回傳值由呼叫端負責釋放。
const char *PHEM_Get_Host_Clip();
void PHEM_Set_Host_Clip(const char *clip);

// Play sound (a JNI call CPU thread makes)
// 播放聲音（由 CPU 執行緒呼叫）：頻率為 Hz、長度為毫秒、振幅為 0 到 64
void PHEM_Queue_Sound(int freq, int duration, int amplitude);

// Vibration
// 震動
void PHEM_Begin_Vibration();
void PHEM_End_Vibration();

// LED
// LED 指示燈（目前停用）
void PHEM_Enable_LED(Bool draw);
void PHEM_Set_LED(RGBType color);

// Last touch position
// 最後一次觸控的位置
extern int PHEM_mouse_x;
extern int PHEM_mouse_y;

// Dialogs
// 對話框。會阻塞呼叫的執行緒，直到使用者做出選擇，並回傳所按的按鈕。
EmDlgItemID PHEM_Do_Common_Dialog(PHEM_Dialog *dlg);
EmDlgItemID PHEM_Do_Reset_Dialog(PHEM_Dialog *dlg);

// Tick speed calibration
//void PHEM_Measure_Ticks(unsigned long cur_ticks);

#endif /* PHEMNativeIF_h */
