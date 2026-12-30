package com.perpendox.phem;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.text.MessageFormat;

import android.app.Application;
import android.content.ActivityNotFoundException;
import android.content.Context;
import android.content.Intent;
import android.os.Build;
import android.os.HandlerThread;
import android.os.Looper;
import android.util.Log;
import android.widget.Toast;

import com.perpendox.phem.PHEMNativeIF;

// We need an object that can be called from native. It must
// always exist; so, we create the PHEMNativeIF object at the
// application level as a singleton. It will exist as long as
// the app does, and there will only ever be one of them.
// 我們需要一個可供原生程式呼叫且永遠存在的物件，因此在 Application 層級以單例（singleton）建立
// PHEMNativeIF；它與 App 同生共死，且只會有一個。

public class PHEMApp extends Application {
	private static final String LOG_TAG = PHEMApp.class.getSimpleName();
	// The idle thread. It is separate from the UI thread because HandleIdle can block, for example
	// while a dialog is open.
	// idle 執行緒。由於 HandleIdle 可能阻塞（例如對話框開啟時），因此與 UI 執行緒分開。
	private static HandlerThread idle_thread;
	private static Looper idle_looper;
	public static IdleHandler idle_handler;
	// Hold this lock while calling into the emulator, so that input doesn't collide with the
	// idle processing.
	// 呼叫模擬器時需持有此鎖，避免輸入事件與 idle 處理互相衝突。
	public static Object idle_sync = new Object();

	@Override
	public void onCreate() {
		super.onCreate();

		// Initialize the singletons so their instances
		// are bound to the application process.
		initSingletons();
	}

	protected void initSingletons() {
		// Initialize the instance of PHEMNativeIF
		// Loads native code library, etc.
		if (MainActivity.enable_logging) {
			Log.d(LOG_TAG, "initSingletons().");
		}
		PHEMNativeIF.initInstance();
		// Set up the idle thread.
		// 建立 idle 執行緒。
		idle_thread = new HandlerThread("IdleThread",
	            android.os.Process.THREAD_PRIORITY_DISPLAY
	            + android.os.Process.THREAD_PRIORITY_LESS_FAVORABLE );
		idle_thread.start();
		idle_looper = idle_thread.getLooper();
	    idle_handler = new IdleHandler(idle_looper);
	}

	// Used to fetch the log for crash reports.
	// 用於取得當機報告的記錄內容。
	public static String readAllOf(InputStream s) throws IOException {
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "readAllOf...");}
		BufferedReader bufferedReader = new BufferedReader(
				new InputStreamReader(s), 8096);
		String line;
		StringBuilder log = new StringBuilder();
		if (MainActivity.enable_logging) {Log.d(LOG_TAG, "About to read lines.");}
		while ((line = bufferedReader.readLine()) != null) {
			log.append(line);
			log.append("\n");
		}
		if (MainActivity.enable_logging) {
			Log.d(LOG_TAG, "Done fetching log");
		}
		return log.toString();

	}

	// Version name of the app
	// App 的版本名稱
	static String getVersion(Context c) {
		try {
			return c.getPackageManager().getPackageInfo(c.getPackageName(), 0).versionName;
		} catch (Exception e) {
			return c.getString(R.string.unknown_version);
		}
	}

	// Open the email app with a crash report. Returns false if there is none.
	// 開啟電子郵件程式並帶入當機報告；若沒有郵件程式則回傳 false。
	static boolean tryEmailAuthor(Context c, boolean isCrash, String body) {
		String addr = c.getString(R.string.author_email);
		Intent i = new Intent(Intent.ACTION_SEND);
		String modVer = "";
		if (MainActivity.enable_logging) {
			Log.d(LOG_TAG, "Tying to send email.");
		}
		try {
			Process p = Runtime.getRuntime().exec(
					new String[] { "getprop", "ro.modversion" });
			modVer = readAllOf(p.getInputStream()).trim();
		} catch (Exception e) {
			// Really, what would we do here?
		}
		if (modVer.length() == 0) {
			modVer = "original";
		}
		// second empty address because of
		// http://code.google.com/p/k9mail/issues/detail?id=589
		i.putExtra(Intent.EXTRA_EMAIL, new String[] { addr, "" });
		i.putExtra(Intent.EXTRA_SUBJECT, MessageFormat.format(
				c.getString(R.string.crash_subject), getVersion(c),
				Build.MODEL, modVer, Build.FINGERPRINT));
		i.setType("message/rfc822");
		i.putExtra(Intent.EXTRA_TEXT, body != null ? body : "");
		try {
			c.startActivity(i);
			return true;
		} catch (ActivityNotFoundException e) {
			try {
				// Get the OS to present a nicely formatted, translated error
				c.startActivity(Intent.createChooser(i, null));
			} catch (Exception e2) {
				e2.printStackTrace();
				Toast.makeText(c, e2.toString(), Toast.LENGTH_LONG).show();
			}
			return false;
		}
	}
}