package com.perpendox.phem;

import android.view.KeyEvent;

import java.util.HashSet;
import java.util.Set;

// Passes the keys of a physical keyboard on to the keyboard of the AlphaSmart Dana.
// 將實體鍵盤的按鍵傳給 AlphaSmart Dana 的鍵盤。
// Characters from on-screen keyboards don't come this way; see MainActivity.onKeyDown.
// 螢幕鍵盤輸入的字元不經過這裡，參見 MainActivity.onKeyDown。
final class DanaKeyboard {
	static final int NONE = -1;

	// Keys that are down, so that they can be released when the app loses the focus
	// 目前按下的按鍵；App 失去焦點時據此放開
	private static final Set<Integer> held = new HashSet<>();

	private DanaKeyboard() {
	}

	// Returns whether the key was handled.
	// 傳回是否已處理該按鍵。
	static boolean Handle_Key(KeyEvent event, boolean down) {
		if (!Is_Physical(event)) {
			return false;
		}
		int code = Code_For(event.getKeyCode());
		if (code == NONE) {
			return false;
		}
		// The ROM does the repeating.
		// 重複輸入由 ROM 處理。
		if (down && event.getRepeatCount() > 0) {
			return true;
		}
		// Ignore the release of keys that were pressed elsewhere.
		// 忽略不是在此按下的按鍵的放開事件。
		if (down ? held.add(code) : held.remove(code)) {
			Send(code, down);
		}
		return true;
	}

	static void Release_All() {
		for (int code : held) {
			Send(code, false);
		}
		held.clear();
	}

	private static void Send(int code, boolean down) {
		synchronized (PHEMApp.idle_sync) {
			PHEMNativeIF.Matrix_Key(code, down);
		}
	}

	private static boolean Is_Physical(KeyEvent event) {
		return event.getDeviceId() > 0
				&& (event.getFlags() & KeyEvent.FLAG_SOFT_KEYBOARD) == 0;
	}

	// The position of the key in the matrix of the keyboard: row << 4 | column
	// 按鍵在鍵盤矩陣中的位置：列 << 4 | 行
	static int Code_For(int key_code) {
		switch (key_code) {
		case KeyEvent.KEYCODE_A: return 0x2b;
		case KeyEvent.KEYCODE_B: return 0x7a;
		case KeyEvent.KEYCODE_C: return 0x6d;
		case KeyEvent.KEYCODE_D: return 0x2d;
		case KeyEvent.KEYCODE_E: return 0x3d;
		case KeyEvent.KEYCODE_F: return 0x2a;
		case KeyEvent.KEYCODE_G: return 0x1a;
		case KeyEvent.KEYCODE_H: return 0x18;
		case KeyEvent.KEYCODE_I: return 0x37;
		case KeyEvent.KEYCODE_J: return 0x28;
		case KeyEvent.KEYCODE_K: return 0x27;
		case KeyEvent.KEYCODE_L: return 0x25;
		case KeyEvent.KEYCODE_M: return 0x68;
		case KeyEvent.KEYCODE_N: return 0x78;
		case KeyEvent.KEYCODE_O: return 0x35;
		case KeyEvent.KEYCODE_P: return 0x34;
		case KeyEvent.KEYCODE_Q: return 0x3b;
		case KeyEvent.KEYCODE_R: return 0x3a;
		case KeyEvent.KEYCODE_S: return 0x2c;
		case KeyEvent.KEYCODE_T: return 0x0a;
		case KeyEvent.KEYCODE_U: return 0x38;
		case KeyEvent.KEYCODE_V: return 0x6a;
		case KeyEvent.KEYCODE_W: return 0x3c;
		case KeyEvent.KEYCODE_X: return 0x6c;
		case KeyEvent.KEYCODE_Y: return 0x08;
		case KeyEvent.KEYCODE_Z: return 0x6b;
		case KeyEvent.KEYCODE_0: return 0x54;
		case KeyEvent.KEYCODE_1: return 0x5b;
		case KeyEvent.KEYCODE_2: return 0x5c;
		case KeyEvent.KEYCODE_3: return 0x5d;
		case KeyEvent.KEYCODE_4: return 0x5a;
		case KeyEvent.KEYCODE_5: return 0x4a;
		case KeyEvent.KEYCODE_6: return 0x48;
		case KeyEvent.KEYCODE_7: return 0x58;
		case KeyEvent.KEYCODE_8: return 0x57;
		case KeyEvent.KEYCODE_9: return 0x55;
		case KeyEvent.KEYCODE_SPACE: return 0x7e;
		case KeyEvent.KEYCODE_ENTER:
		case KeyEvent.KEYCODE_NUMPAD_ENTER: return 0x6e;
		case KeyEvent.KEYCODE_TAB: return 0x0b;
		case KeyEvent.KEYCODE_DEL: return 0x0e;
		case KeyEvent.KEYCODE_FORWARD_DEL: return 0x66;
		case KeyEvent.KEYCODE_ESCAPE: return 0x73;
		case KeyEvent.KEYCODE_COMMA: return 0x67;
		case KeyEvent.KEYCODE_PERIOD: return 0x65;
		case KeyEvent.KEYCODE_SLASH: return 0x74;
		case KeyEvent.KEYCODE_SEMICOLON: return 0x24;
		case KeyEvent.KEYCODE_APOSTROPHE: return 0x14;
		case KeyEvent.KEYCODE_LEFT_BRACKET: return 0x04;
		case KeyEvent.KEYCODE_RIGHT_BRACKET: return 0x07;
		case KeyEvent.KEYCODE_BACKSLASH: return 0x2e;
		case KeyEvent.KEYCODE_GRAVE: return 0x4b;
		case KeyEvent.KEYCODE_MINUS: return 0x44;
		case KeyEvent.KEYCODE_EQUALS: return 0x47;
		case KeyEvent.KEYCODE_DPAD_UP: return 0x70;
		case KeyEvent.KEYCODE_DPAD_DOWN: return 0x12;
		case KeyEvent.KEYCODE_DPAD_LEFT: return 0x72;
		case KeyEvent.KEYCODE_DPAD_RIGHT: return 0x71;
		// Modifiers
		// 修飾鍵
		case KeyEvent.KEYCODE_SHIFT_LEFT: return 0x09;
		case KeyEvent.KEYCODE_SHIFT_RIGHT: return 0x69;
		case KeyEvent.KEYCODE_CAPS_LOCK: return 0x0c;
		case KeyEvent.KEYCODE_CTRL_LEFT: return 0x7b;
		case KeyEvent.KEYCODE_ALT_LEFT: return 0x46;
		// "Command" on the Dana. Android keeps the Windows key for itself, so use right Ctrl too.
		// Dana 的 Command 鍵。Windows 鍵常被 Android 攔截，因此右 Ctrl 也可使用。
		case KeyEvent.KEYCODE_META_LEFT:
		case KeyEvent.KEYCODE_META_RIGHT:
		case KeyEvent.KEYCODE_CTRL_RIGHT: return 0x13;
		// Function keys: F1 to F8 as they are, then the application keys
		// 功能鍵：F1 至 F8 直接對應，其後為應用程式鍵
		case KeyEvent.KEYCODE_F1: return 0x4c;
		case KeyEvent.KEYCODE_F2: return 0x4d;
		case KeyEvent.KEYCODE_F3: return 0x0d;
		case KeyEvent.KEYCODE_F4: return 0x1d;
		case KeyEvent.KEYCODE_F5: return 0x1e;
		case KeyEvent.KEYCODE_F6: return 0x17;
		case KeyEvent.KEYCODE_F7: return 0x05;
		case KeyEvent.KEYCODE_F8: return 0x45;
		case KeyEvent.KEYCODE_F9: return 0x4e; // Date Book 行事曆
		case KeyEvent.KEYCODE_F10: return 0x5e; // Address 通訊錄
		case KeyEvent.KEYCODE_F11: return 0x60; // To Do List 待辦事項
		case KeyEvent.KEYCODE_F12: return 0x53; // AlphaWord
		case KeyEvent.KEYCODE_MOVE_HOME: return 0x41; // Launcher 程式啟動器
		case KeyEvent.KEYCODE_MENU:
		case KeyEvent.KEYCODE_ALT_RIGHT: return 0x62; // Menu 選單
		case KeyEvent.KEYCODE_SEARCH:
		case KeyEvent.KEYCODE_INSERT: return 0x33; // Find 尋找
		default: return NONE;
		}
	}
}
