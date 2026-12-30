package com.perpendox.phem;

import android.os.Handler;
import android.os.Looper;
import android.os.Message;

// Runs on the idle thread. Every message makes the emulator do its periodic work and deliver a new
// picture; see MainActivity.Idle_Trigger.
// 在 idle 執行緒上執行。每收到一則訊息，就讓模擬器執行週期性工作並送出新畫面；參見
// MainActivity.Idle_Trigger。
public class IdleHandler extends Handler {

	// Set by the "power" menu entry to press the power button once
	// 由選單的「電源」項目設定，用來按一次電源鍵
	public Boolean do_power_button = false;

	public IdleHandler(Looper looper) {
		super(looper);
	}

	@Override
	public void handleMessage(Message msg) {
		synchronized (PHEMApp.idle_sync) {
			// Guarantee that emulated device sees the power button pressed,
			// then released.
			// 確保模擬裝置能先後偵測到電源鍵按下與放開。
			if (do_power_button) {
				PHEMNativeIF.Button_Event(PHEMNativeIF.POWER_BUTTON_ID, true);
			}

			PHEMNativeIF.Handle_Idle();

			if (do_power_button) {
				PHEMNativeIF.Button_Event(PHEMNativeIF.POWER_BUTTON_ID, false);
				do_power_button = false;
			}
		}
	}
}