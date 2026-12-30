package com.perpendox.phem;

import java.nio.ByteBuffer;

import com.perpendox.phem.MainActivity;

import android.graphics.Point;
import android.os.ConditionVariable;
import android.os.SystemClock;
import android.util.Log;
import android.widget.Toast;

//This is a singleton that persists with the application.
//Activities come and go, but applications persist. This
//way the native thread(s) can have a fixed reference to a
//persistent object.
// 與 App 共存亡的單例。Activity 會來來去去，但 Application 會持續存在，因此原生執行緒可以固定
// 參考同一個物件。
// This is the only class that talks to libpose.so. Names in the style Pen_Down are Java wrappers
// that check whether there is a session; PenDown is the native function; names ending in _cb are
// called by native code. The native side finds methods by name, so don't rename them.
// 這是唯一與 libpose.so 溝通的類別。Pen_Down 這類名稱是 Java 包裝函式，會先檢查是否有工作階段；
// PenDown 是原生函式；以 _cb 結尾的則由原生程式呼叫。原生端以名稱尋找方法，因此請勿改名。

public class PHEMNativeIF {
	// Size of the built-in skin at double scale
	// 內建外觀在兩倍大小時的尺寸
	public static final int INITIAL_BITMAP_WIDTH = 332;
	public static final int INITIAL_BITMAP_HEIGHT = 452;
	public static final int POWER_BUTTON_ID = 6;
	public static Boolean session_active = false;
	// Whether the ROM supports memory cards: -1 unknown, 0 no, otherwise the version
	// ROM 是否支援記憶卡：-1 未知，0 不支援，其他值為版本
	private static int has_vfs = -1;
	private static PHEMNativeIF instance;
	// The picture as RGB 565. A direct buffer, so that native code can write to it.
	// RGB 565 格式的畫面；使用 direct buffer，讓原生程式可以直接寫入。
	private static ByteBuffer palm_screen_buffer;
	private static String LOG_TAG = PHEMNativeIF.class.getSimpleName();
	// Directory with roms, skins and card; also holds the sessions (.psf)
	// 內含 roms、skins 與 card 的目錄，也存放工作階段檔（.psf）
	public static String phem_base_dir;
	public static String session_file_name;
	private static int win_w = INITIAL_BITMAP_WIDTH,
			win_h = INITIAL_BITMAP_HEIGHT;
	// The dialogs store the selected button here before they release the waiting thread.
	// 對話框會先將所選按鈕存於此處，再釋放等待中的執行緒。
	public static int button_pushed;

	public final static int SOFT_RESET = 0;
	public final static int NOEXT_RESET = 1;
	public final static int HARD_RESET = 2;

	public static void initInstance() {
		if (MainActivity.enable_logging) {
			Log.d(LOG_TAG, "initInstance().");
		}
		if (instance == null) {
			// Create the instance
			if (MainActivity.enable_logging) {
				Log.d(LOG_TAG, "Creating native instance.");
			}
			instance = new PHEMNativeIF();
		}
	}

	// Might need to synchronize this, eventually.
	public static PHEMNativeIF getInstance() {
		// Return the instance
		if (instance == null) {
			initInstance();
		}
		return instance;
	}

	// Loads the native library.
	// 載入原生函式庫。
	private PHEMNativeIF() {
		// Constructor hidden because this is a singleton
		// Log.d(LOG_TAG, "Loading libs; in constructor.");
		// System.loadLibrary("gnustl_shared");
		System.loadLibrary("pose");
		session_file_name = "autosave.psf";
		Init_Screen_Buffer();
	}

	// **************************************************
	// *** Methods called by Activities and Fragments ***
	// 供 Activity 與 Fragment 呼叫的方法
	// **************************************************

	// Two bytes per pixel
	// 每個像素兩個位元組
	private static void Init_Screen_Buffer() {
		win_w = INITIAL_BITMAP_WIDTH;
		win_h = INITIAL_BITMAP_HEIGHT;
		palm_screen_buffer = ByteBuffer.allocateDirect(INITIAL_BITMAP_WIDTH
				* INITIAL_BITMAP_HEIGHT * 2);
		MainActivity.set_Bitmap_Size(win_w, win_h);
		//MainActivity.update_Screen_Bitmap();
	}

	// Whether to offer the card menu. False as long as we don't know.
	// 是否提供記憶卡選單；尚未確定前一律為 false。
	public static Boolean Has_VFS() {
		if (-1 == has_vfs && session_active) {
			// Haven't been able to figure out if there's a VFS or not yet.
			has_vfs = IsVFSManagerPresent();
		}
		switch (has_vfs) {
		case -1:
			if (MainActivity.enable_logging) { Log.d(LOG_TAG, "Couldn't check VFSManager yet.");}
			return false;
		case 0:
			if (MainActivity.enable_logging) { Log.d(LOG_TAG, "No VFSManager found.");}					
			return false;
		default:
			if (MainActivity.enable_logging) { Log.d(LOG_TAG, "VFSManager found.");}					
			return true;
		}
	}

	public static String Get_Session_File_With_Path() {
		// Returns the current session file name w/path.
		if (MainActivity.enable_logging) { Log.d(LOG_TAG, "Returning " + phem_base_dir + "/"
					+ session_file_name);
		}
		return phem_base_dir + "/" + session_file_name;
	}

	public static void Save_Session(String file_name) {
		if (session_active) {
			if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Saving session " + file_name);}
			session_file_name = file_name;
			SaveSession(Get_Session_File_With_Path());
		} else {
			Log.e(LOG_TAG, "Saving but no active session!");
		}
	}

	public static Boolean Is_Session_Active() {
		return session_active;
	}

	// Called on the idle thread. Lets the emulator do its periodic work and shows the new
	// picture, if any.
	// 於 idle 執行緒呼叫：讓模擬器執行週期性工作，若有新畫面則顯示。
	public static void Handle_Idle() {
		// long init = System.currentTimeMillis();
		// Log.d(LOG_TAG, "...calling HandleIdle, " + init);
		if (HandleIdle(palm_screen_buffer) != 0) {
			// Log.d(LOG_TAG, "idle call took " + (System.currentTimeMillis() -
			// init));
			//Log.d(LOG_TAG, "screen update");
			MainActivity.update_Screen_Bitmap();
		} else {
			// Log.d(LOG_TAG, "no update took " + (System.currentTimeMillis() -
			// init));
		}
	}

	public static ByteBuffer Get_PHEM_Screen_Buffer() {
		// Log.d(LOG_TAG, "Giving buffer.");
		return palm_screen_buffer;
	}

	// Load a session from phem_base_dir.
	// 從 phem_base_dir 載入工作階段。
	public static void Restart_Session(String session_name) {
		// Record the session
		session_file_name = session_name;
		// Call the native code
		String the_file_name = phem_base_dir + "/" + session_name;
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Restarting with: " + the_file_name);}
		RestartSession(the_file_name);
		has_vfs = -1;
	}

	// Start a new session from a ROM.
	// 以 ROM 建立新的工作階段。
	public static void New_Session(String rom_file, String ram_size,
			String dev_name, String skin_name) {
		// Call the native code
		NewSession(rom_file, ram_size, dev_name, skin_name);
		has_vfs = -1;
	}

	public static void Get_Window_Size(Point window_specs) {
		window_specs.x = win_w;
		window_specs.y = win_h;
	}

	// Must be called before a session is started.
	// 必須在啟動工作階段之前呼叫。
	public void Set_PHEM_Dir(String phem_dir) {
		// Log.d(LOG_TAG, "Setting PHEM dir.");
		// Create message, send to UI thread.
		phem_base_dir = phem_dir;
		SetPHEMDir(phem_dir);
	}

	public static String Get_PHEM_Dir() {
		return phem_base_dir;
	}

	// The input functions below return true if the Palm is still booting. Tell the user why
	// nothing happens.
	// 下列輸入函式若回傳 true，表示 Palm 仍在開機，因此提示使用者為何沒有反應。
	private static void Warn_User_Reset() {
		Toast toaster = Toast.makeText(MainActivity.instance,
				"Events blocked during Palm OS boot-up.", Toast.LENGTH_SHORT);
		toaster.show();
	}

	public static void Pen_Down(int x, int y) {
		if (session_active) {
			if (PenDown(x, y)) {
				Warn_User_Reset();
			}
		}
	}

	public static void Pen_Move(int x, int y) {
		if (session_active) {
			if (PenMove(x, y)) {
				Warn_User_Reset();			
			}
		}
	}

	public static void Pen_Up(int x, int y) {
		if (session_active) {
			if (PenUp(x, y)) {
				Warn_User_Reset();
			}
		}
	}

	public static void Key_Event(int key) {
		if (MainActivity.enable_logging) { Log.d(LOG_TAG, "Key_Event."); }
		if (session_active && key != 0) {
			if (KeyEvent(key)) {
				Warn_User_Reset();
			}
		}
	}

	// Physical key of the AlphaSmart Dana; see DanaKeyboard for the codes.
	// AlphaSmart Dana 的實體按鍵，按鍵碼參見 DanaKeyboard。
	public static void Matrix_Key(int code, boolean down) {
		if (session_active) {
			if (MatrixKey(code, down)) {
				Warn_User_Reset();
			}
		}
	}

	public static boolean Has_Dana_Keyboard() {
		return session_active && HasDanaKeyboard();
	}

	// Whether the screen of the device is much wider than high, as on the AlphaSmart Dana
	// 機種的螢幕是否遠比高度寬，例如 AlphaSmart Dana
	public static boolean Is_Wide_Screen() {
		return session_active && win_w > 2 * win_h;
	}

	public static void Button_Event(int button, boolean down) {
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Button_Event.");}
		if (session_active) {
			if (ButtonEvent(button, down)) {
				Warn_User_Reset();
			}
		}
	}

	public static void Pause_Emulation() {
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Pausing emulation.");}
		if (session_active) {
			PauseEmulation(); // tell the native side to pause
		} else {
			if (MainActivity.enable_logging) {Log.d(LOG_TAG, "No active session.");}
		}
	}

	public static void Resume_Emulation() {
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Resume_Emulation.");}
		if (session_active) {
			if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Resuming.");}
			ResumeEmulation(); // tell the native side to pause
		}
	}

	// Save the session and end it. Does nothing if there is none.
	// 儲存並結束工作階段；若沒有工作階段則不做任何事。
	public static synchronized void Shutdown_Emulator(String save_file_name) {
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Shutting down emulation.");}
		if (session_active) {
			ShutdownEmulator(save_file_name); // tell the native side to pause
			session_active = false;
		} else {
			if (MainActivity.enable_logging) {Log.d(LOG_TAG, "No active session!");}
		}
	}

	public static int Install_Palm_File(String palm_file) {
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Install_Palm_File.");}
		return InstallPalmFile(palm_file);
	}

	public static String[] Get_Session_Info() {
		return GetSessionInfo();
	}

	public static void Set_Serial_Device(String serial_dev) {
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Setting serial dev: " + serial_dev);}
		SetSerialDevice(serial_dev);
	}

	public static void Pass_NMEA(String nmea_string) {
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Passing NMEA: " + nmea_string);}
		PassNMEA(nmea_string);
	}

	// ****************************************
	// *** Native methods called from Java. ***
	// 由 Java 呼叫的原生方法，實作於 PHEMNativeIF.cpp
	// ****************************************

	// Tell the native code where to look for skins, ROMs, etc.
	// 告訴原生程式外觀、ROM 等檔案的位置。
	private static native void SetPHEMDir(String phem_dir);

	// Get info about the current session.
	// 取得目前工作階段的資訊。
	private static native String[] GetSessionInfo();

	// Get supported devices for a given ROM
	// 取得指定 ROM 支援的機種
	public static native String[] GetROMDevices(String rom_file);

	// Get supported memory sizes for a given device
	// 取得指定機種支援的記憶體大小
	public static native String[] GetDeviceMemories(String device);

	// Get supported skins for a given device
	// 取得指定機種支援的外觀
	public static native String[] GetDeviceSkins(String device);

	// Start a new emulation session with the indicated settings
	// 以指定的設定啟動新的工作階段
	private static native void NewSession(String rom_file, String ram_size,
			String dev_name, String skin_name);

	// Use the indicated PSF file to resume an emulation session
	// 以指定的 PSF 檔繼續工作階段
	private static native void RestartSession(String psf_file);

	private static native void SaveSession(String psf_file);

	// Get device
	// 取得機種
	public static native String GetCurrentDevice();

	// Install a file into the emulated Palm.
	// 將檔案安裝到模擬的 Palm。
	private static native int InstallPalmFile(String file_name);

	// Update the bitmap with any new screen changes
	// 以畫面變更更新點陣圖；有變更時回傳 1
	private static native int HandleIdle(ByteBuffer buffer);

	// Touch events
	// 觸控事件
	private static native boolean PenDown(int x, int y);

	private static native boolean PenMove(int x, int y);

	private static native boolean PenUp(int x, int y);

	// Keyboard
	// 鍵盤
	private static native boolean KeyEvent(int key);

	private static native boolean MatrixKey(int code, boolean down);

	private static native boolean HasDanaKeyboard();

	// Button
	// 按鍵
	private static native boolean ButtonEvent(int button, boolean down);

	// Tell the emulator to execute a reset.
	// 要求模擬器重置（SOFT_RESET、NOEXT_RESET 或 HARD_RESET）。
	public static native void ResetEmulator(int reset_type);

	// Used when the activity/fragment is paused
	// Activity 或 Fragment 暫停時使用
	public static native void PauseEmulation();

	// Used when the activity/fragment is resumed
	// Activity 或 Fragment 恢復時使用
	public static native void ResumeEmulation();

	// Used when the activity/fragment is closed/destroyed
	// Activity 或 Fragment 關閉時使用
	private static native void ShutdownEmulator(String save_file_name);

	// *** Card management ***

	// See if current ROM supports VFS Manager
	// 檢查目前的 ROM 是否支援 VFS Manager
	public static native int IsVFSManagerPresent();

	// See if current session has HostFS installed.
	// 檢查目前的工作階段是否已安裝 HostFS。
	public static native boolean IsHostFSPresent();

	// See what encoding the current Palm session is using
	// 取得目前 Palm 工作階段使用的字元編碼
	public static native int GetPalmEncoding();

	// Manage what dir we use as 'card'
	// 管理作為「記憶卡」的目錄
	public static native String GetCurrentCardDir();

	public static native void SetCurrentCardDir(String the_dir);

	// Mount/unmount card
	// 掛載或卸載記憶卡
	public static native boolean GetCardMountStatus();

	public static native void SetCardMountStatus(boolean mounted);

	// *** Network control ***
	// Redirect/block net access
	// 轉接或封鎖網路存取
	public static native boolean GetNetlibRedirect();

	public static native void SetNetlibRedirect(boolean mounted);

	// Skin resolution
	// 外觀解析度（true 為兩倍大小）
	public static native boolean GetScale();

	public static native void SetScale(boolean mounted);

	// HotSync name
	// HotSync 使用者名稱（Palm 編碼）
	public static native byte[] GetHotSyncName();
	public static native void SetHotSyncName(ByteBuffer sync_name);

	// Serial port management
	// Also used for fake GPS
	// 序列埠管理，也用於模擬 GPS
	public static native String GetSerialDevice();
	private static native void SetSerialDevice(String serial_dev);

	// USB data channel for HotSync; see EmUsbPipe.h. Only for HotSyncBridge. All of these can be
	// called on any thread and don't affect the emulation.
	// HotSync 使用的 USB 資料通道，參見 EmUsbPipe.h；僅供 HotSyncBridge 使用。可在任何執行緒上呼叫，不會
	// 影響模擬器運作。
	static native boolean UsbWaitForDevice(int timeout_ms);
	static native boolean UsbOpen();
	static native void UsbClose();
	// Return the number of bytes, 0 after a timeout, or -1 if the connection is closed.
	// 回傳位元組數；逾時回傳 0，連線已關閉則回傳 -1。
	static native int UsbRead(byte[] buffer, int timeout_ms);
	static native int UsbWrite(byte[] buffer, int offset, int count, int timeout_ms);

	// Needed for passing NMEA data to Palm via fake serial port.
	// 透過虛擬序列埠將 NMEA 資料傳給 Palm。
	private static native void PassNMEA(String nmea_string);
	
	// *********************************************
	// *** Java methods called from native code. ***
	// 由原生程式呼叫的 Java 方法；可能在任何執行緒上執行
	// *********************************************

	// The native code has crashed. Show a dialog and wait for the user before the process dies.
	// 原生程式已當掉。顯示對話框，並在行程結束前等待使用者回應。
	public static void Native_Crash_cb() {
		Log.d(LOG_TAG, "Native crashed! Sad face.");
		MainActivity.Pause_Idle();
		MainActivity.app_crashed = true;
		MainActivity.instance.Save_Prefs();
		try {
			System.err.println("Session was:\n" + session_file_name);
		} catch (Exception e) {
			// Can't really do much here.
		}
		Log.d(LOG_TAG, "Runtime exception:");
		new RuntimeException(
				"PHEM crashed here (native trace should follow after the Java trace)")
				.printStackTrace();
		ConditionVariable the_cond = new ConditionVariable(false);
		Log.d(LOG_TAG, "Calling showCrashDialog.");
		MainActivity.instance.showCrashDialog(the_cond);
		the_cond.block(); // TODO: add a timeout?
	}

	public static void Post_Error(String native_err) {
		Log.d(LOG_TAG, "Posting error from native code.");
		// Create message, send to UI thread.
		// MainActivity.setFromNative(native_err);
	}

	// These clipboard functions are called by native code.
	// 以下剪貼簿函式由原生程式呼叫；文字以 Palm 編碼傳遞，在此轉換。

	public static void Set_Clip_cb(byte[] clip_arr) {
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Setting clipboard from native.");}
		MainActivity.set_Clip(MainActivity.Convert_Palm_Chars_To_Native(ByteBuffer.wrap(clip_arr)));
	}

	public static ByteBuffer Get_Clip_cb() {
		return MainActivity.Make_Palm_Chars_From_Native(MainActivity.get_Clip());
	}
	
//	public static String oldGet_Clip_cb() {
//		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Getting clipboard for native.");}
//		
//		final Charset windowsCharset = Charset.forName("windows-1252");
//		final ByteBuffer windowsEncoded = windowsCharset.encode(CharBuffer.wrap(MainActivity.get_Clip()));
//		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "string being sent: "+ windowsEncoded.toString());}
//		return windowsEncoded.toString();
////		String the_clip;
////		try {
////			// Palm OS natively uses the CP1252 ("Windows-1252") encoding (or CP932 for
////			// Japanese). For ASCII it doesn't matter, but many European languages have
////			// chars which don't match. So we try to encode it here.
////			// Note we use a resource to specify the Palm codepage. This is overridden
////			// in the "values-ja" strings file.
////			the_clip = URLEncoder.encode(MainActivity.get_Clip(),
////					MainActivity.Get_Palm_Codepage());
////		} catch (UnsupportedEncodingException e) {
////			// All we can do is pass the original string through.
////			the_clip = MainActivity.get_Clip();
////		}
////		return the_clip;
//	}

	// The emulator has started or changed its skin. Allocate a buffer of the new size.
	// 模擬器已啟動或更換外觀，依新的大小配置緩衝區。
	public static void Resize_Window_cb(final int w, final int h) {
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Resize_Window called.");
		Log.d(LOG_TAG, "w=" + w + " h=" + h);
		}
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Copying size.");}
		win_w = w;
		win_h = h;
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Allocating buffer, size: " + (win_w*win_h*2));}
		palm_screen_buffer = ByteBuffer.allocateDirect(win_w * win_h * 2);
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Buffer allocated. ");}
		session_active = true; // Know it's running now, by gum!
		// Create message, send to UI thread.
		MainActivity.set_Bitmap_Size(win_w, win_h);
	}

	public static void Queue_Sound_cb(final int freq, final int dur, final int amp) {
		// Log.d(LOG_TAG, "Queue_Sound called.");
		MainActivity.Play_Sound(freq, dur, amp);
	}

	// Android just *loathes* modal dialogs. But the emulator expects them. So,
	// we have to
	// block on a condition variable until the user picks something from an
	// uncancelable dialog.
	// Android 不支援強制回應式對話框，但模擬器需要它，因此以條件變數阻塞，直到使用者在無法取消的對
	// 話框中做出選擇。
	public static int Common_Dialog_cb(Integer item_ids[], String labels[],
			Boolean properties[]) {
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Common_Dialog called.");}
		// Note that it's possible that we try to fire off a dialog *just* when
		// the MainActivity is being torn down/rebuilt for a configuration
		// change.
		// In that case, we'll get -1 back from the Activity, and so we try
		// again
		// until we get a valid item_id.
		// Activity 可能正因設定變更（例如旋轉）而重建；此時會得到 -1，便重試直到取得有效的項目編號。
		button_pushed = -1;
		while (-1 == button_pushed) {
			ConditionVariable the_cond = new ConditionVariable(false);
			MainActivity.Do_Alert_Dialog(R.string.emulator_alert_title,
					labels[3], item_ids, labels, properties, the_cond);
			// MainActivity.Do_Common_Dialog(item_ids, labels, properties,
			// the_cond);
			if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Waiting on common dialog condition.");}
			the_cond.block(); // TODO: add a timeout?
			if (-1 == button_pushed) {
				SystemClock.sleep(100); // sleep a tenth of a second, give the
										// activity a chance to start up.
			}
		}
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Common dialog condition opened, returning "
				+ button_pushed);}
		return button_pushed;
	}

	public static int Reset_Dialog_cb(Integer item_ids[], String labels[],
			Boolean properties[]) {
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "Reset_Dialog called.");}
		// Note that it's possible that we try to fire off a dialog *just* when
		// the MainActivity is being torn down/rebuilt for a configuration
		// change. In that case, we'll get -1 back from the Activity, and so we
		// try again until we get a valid item_id.
		button_pushed = -1;
		while (-1 == button_pushed) {
			ConditionVariable the_cond = new ConditionVariable(false);
			String message = "";
			if (null != MainActivity.instance) {
				message = MainActivity.instance.getResources().getString(
						R.string.choose_reset_type);
			}
			MainActivity.Do_Alert_Dialog(R.string.emulator_reset_title,
					message, item_ids, labels, properties, the_cond);
			// MainActivity.Do_Reset_Dialog(item_ids, labels, properties,
			// the_cond);
			the_cond.block();
			if (-1 == button_pushed) {
				SystemClock.sleep(100); // sleep a tenth of a second, give the
										// activity a chance to start up.
			}
		}
		return button_pushed;
	}

	public static void Start_Vibration_cb() {
		MainActivity.Do_Vibration();
	}

	public static void Stop_Vibration_cb() {
		MainActivity.End_Vibration();
	}

	public static void Set_LED_cb(int red, int green, int blue) {
		int color = (0xff << 24) | ((red & 0xff) << 16) | ((green & 0xff) << 8) | (blue & 0xff);
		MainActivity.Do_LED(color);
	}

	public static void Clear_LED_cb() {
		MainActivity.Clear_LED();
	}
}
