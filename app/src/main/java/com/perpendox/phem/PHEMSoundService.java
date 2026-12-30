package com.perpendox.phem;

import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

import android.media.AudioFormat;
import android.media.AudioManager;
import android.media.AudioTrack;
import android.util.Log;

// Used to play sounds sent by the emulator. Has the nice side effect that it
// lets us detect when the app is being destroyed, so we can shut down the
// native emulator.
// 播放模擬器送出的聲音。
// (The remark about shutting down is from the time when this class was an Android Service.
// MainActivity.onDestroy does that now.)
// （上文提到的關閉偵測，是此類別仍為 Android Service 時的作法；現在由 MainActivity.onDestroy 處理。）
public class PHEMSoundService {
	// Use a single-threaded Executor; sounds will be played in order and not
	// overlap.
	// 使用單一執行緒的 Executor，讓聲音依序播放、不會重疊。
	private static final String LOG_TAG = PHEMSoundService.class.getSimpleName();
	private static ExecutorService pool;
	
	// Not an Android Service: the system stops background services after a few
	// minutes, which used to shut down the emulator and break sound.
	// 刻意不使用 Android Service：系統會在數分鐘後停止背景服務，過去因此導致模擬器關閉與聲音異常。
	public static synchronized void Start() {
		if (null == pool) {
			pool = Executors.newSingleThreadExecutor();
		}
	}

	// Queue a tone: frequency in Hz, duration in ms, amplitude 0 to 64.
	// 將一個音加入佇列：頻率（Hz）、長度（毫秒）、振幅（0 到 64）。
	public static void DoSndCmd(int freq, int dur, int amp) {
		try {
			if (MainActivity.enable_logging) {
				Log.d(LOG_TAG, "Executing command: f: " + freq + " d: " + dur
						+ " a: " + amp);
			}
			Start();
			pool.execute(new PlaySndFreqDurAmp(freq, dur, amp));
		} catch (Exception ex) {
			Log.e(LOG_TAG, "Exception executing command! " + ex);
		}
	}

	// Generate a sine wave and play it. Blocks until it is finished.
	// 產生正弦波並播放，播放完畢才返回。
	public static void Actually_Play_Sound(int freq, int dur, int amp) {
		if (MainActivity.enable_logging) {
			Log.d(LOG_TAG, "Actually_Play_Sound.");
		}

		double duration = dur / 1000.0; // seconds
		double freqOfTone = freq; // hz
		int sampleRate = 8000; // a number

		double dnumSamples = duration * sampleRate;
		dnumSamples = Math.ceil(dnumSamples);
		int numSamples = (int) dnumSamples;
		double sample[] = new double[numSamples];
		byte generatedSnd[] = new byte[2 * numSamples];
		AudioTrack audioTrack = null; // Get audio track

		// First, get the audiotrack.
		try {
			//int track_state;
			audioTrack = new AudioTrack(AudioManager.STREAM_MUSIC,
					sampleRate, AudioFormat.CHANNEL_OUT_MONO,
					AudioFormat.ENCODING_PCM_16BIT, (int) numSamples * 2,
					AudioTrack.MODE_STATIC);

//			track_state = audioTrack.getState();
//			switch (track_state) {
//			case AudioTrack.STATE_INITIALIZED:
//				Log.d(LOG_TAG, "Track initialized.");
//				break;
//			case AudioTrack.STATE_NO_STATIC_DATA:
//				Log.d(LOG_TAG, "No Static Data.");
//				break;
//			case AudioTrack.STATE_UNINITIALIZED:
//				Log.d(LOG_TAG, "Track uninitialized!");
//				break;
//			}
		} catch (Exception e) {
			Log.d(LOG_TAG, "Whoops, exception! " + e);
			return;
		}

		int i;
		for (i = 0; i < numSamples; ++i) { // Fill the sample array
			sample[i] = Math.sin(freqOfTone * 2 * Math.PI * i / (sampleRate))
					* (amp / 64.0); // Palm amplitude ranges from 0-64
		}

		// convert to 16 bit pcm sound array
		// assumes the sample buffer is normalized.
		// 轉換為 16 位元 PCM 聲音資料，假設取樣緩衝區已正規化。
		int idx = 0;
		//int ramp = numSamples / 20; // Amplitude ramp as a percent of sample
									// count
		
		for (i = idx; i < numSamples; ++i) { // Full amplitude
			double dVal = sample[i];
			// scale to maximum amplitude
			final short val = (short) ((dVal * 32767));
			// in 16 bit wav PCM, first byte is the low order byte
			generatedSnd[idx++] = (byte) (val & 0x00ff);
			generatedSnd[idx++] = (byte) ((val & 0xff00) >>> 8);
		}

//		for (i = 0; i < ramp; ++i) { // Ramp amplitude up (to avoid clicks)
//			double dVal = sample[i];
//			// Ramp up to maximum
//			final short val = (short) ((dVal * 32767 * i / ramp));
//			// in 16 bit wav PCM, first byte is the low order byte
//			generatedSnd[idx++] = (byte) (val & 0x00ff);
//			generatedSnd[idx++] = (byte) ((val & 0xff00) >>> 8);
//		}
//
//		for (i = idx; i < numSamples - ramp; ++i) { // Full amplitude for most
//													// of the samples
//			double dVal = sample[i];
//			// scale to maximum amplitude
//			final short val = (short) ((dVal * 32767));
//			// in 16 bit wav PCM, first byte is the low order byte
//			generatedSnd[idx++] = (byte) (val & 0x00ff);
//			generatedSnd[idx++] = (byte) ((val & 0xff00) >>> 8);
//		}
//
//		for (i = idx; i < numSamples; ++i) { // Ramp amplitude down
//			double dVal = sample[i];
//			// Ramp down to zero
//			final short val = (short) ((dVal * 32767 * (numSamples - i) / ramp));
//			// in 16 bit wav PCM, first byte is the low order byte
//			generatedSnd[idx++] = (byte) (val & 0x00ff);
//			generatedSnd[idx++] = (byte) ((val & 0xff00) >>> 8);
//		}


		try {
			//Log.d(LOG_TAG, "Sending audiotrack.");
			audioTrack.write(generatedSnd, 0, generatedSnd.length); // Load the
																	// track
//			int track_state = audioTrack.getState();
//			switch (track_state) {
//			case AudioTrack.STATE_INITIALIZED:
//				Log.d(LOG_TAG, "Data load, track initialized.");
//				break;
//			case AudioTrack.STATE_NO_STATIC_DATA:
//				Log.d(LOG_TAG, "Data load, No Static Data.");
//				track_state = audioTrack.getState();
//				break;
//			case AudioTrack.STATE_UNINITIALIZED:
//				Log.d(LOG_TAG, "Data load, track uninitialized.");
//				break;
//			}

			audioTrack.play(); // Play the track
//			track_state = audioTrack.getState();
//			switch (track_state) {
//			case AudioTrack.STATE_INITIALIZED:
//				Log.d(LOG_TAG, "Play, track initialized.");
//				break;
//			case AudioTrack.STATE_NO_STATIC_DATA:
//				Log.d(LOG_TAG, "Play, No Static Data.");
//				break;
//			case AudioTrack.STATE_UNINITIALIZED:
//				Log.d(LOG_TAG, "Play, track uninitialized.");
//				break;
//			}
		} catch (Exception e) {
			// RunTimeError("Error: " + e);
			Log.d(LOG_TAG, "Logging exception.");
			return;
		}

		// Wait for playback to finish. Sleep rather than spin, and give up if
		// the track never gets there.
		// 等待播放完成。以休眠代替忙碌等待，若始終未播完則放棄。
		long deadline = System.currentTimeMillis() + dur + 500;
		while (audioTrack.getPlaybackHeadPosition() < numSamples
				&& System.currentTimeMillis() < deadline) {
			try {
				Thread.sleep(5);
			} catch (InterruptedException e) {
				break;
			}
		}
		audioTrack.release(); // Track play done.
	}

	// Runnable to pass to thread pool.
	// 交給執行緒池的 Runnable。
	static class PlaySndFreqDurAmp implements Runnable {
		int freq;
		int dur;
		int amp;

		PlaySndFreqDurAmp(int frequency, int duration, int amplitude) {
			freq = frequency;
			dur = duration;
			amp = amplitude;
		}

		public void run() {
			Actually_Play_Sound(freq, dur, amp);
		}
	}
}
