package com.perpendox.phem;

import java.nio.ByteBuffer;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.BitmapFactory.Options;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Point;
import android.graphics.Rect;
import android.util.AttributeSet;
import android.util.Log;
import android.view.MotionEvent;
import android.view.View;

//The view that shows the emulator screen
// 顯示模擬器畫面的 View
// It scales the picture to the available space and turns touches into pen events. On watches it
// also shows the buttons.
// 將畫面縮放到可用空間，並把觸控轉為觸控筆事件；在手錶上也負責顯示按鈕。
public class PHEMView extends View {
	private static final String LOG_TAG = PHEMView.class.getSimpleName();
	// mBitmap has the size of the emulated window (bitmap_*). It is drawn into the rectangle
	// destiny, whose size is display_bm_*.
	// mBitmap 的大小等同模擬視窗（bitmap_*），會畫到 destiny 矩形內，矩形大小為 display_bm_*。
	private Bitmap mBitmap;
	int bitmap_width, bitmap_height, display_bm_w, display_bm_h;
	int view_width, view_height;
	Rect destiny = new Rect();
	// Last touch that was passed on, used to filter jitter
	// 上一次傳出的觸控，用來過濾抖動
	long last_evt_time = 0;
	int last_pix_x = 0, last_pix_y = 0;
	// The pen is down / the finger has left the picture
	// 觸控筆處於按下狀態／手指已離開畫面範圍
	private boolean active_touch = false, out_of_rect = false;
	// False while a placeholder is shown instead of the emulator
	// 顯示的是替代圖片而非模擬器畫面時為 false
	private boolean session_bitmap = false;

	// Watches: long press opens the button panel, holding "back" offers a reset
	// 手錶：長按開啟按鈕面板，按住「返回」會詢問是否重置（單位為毫秒）
	private static final int PANEL_DELAY = 700, PANEL_TIMEOUT = 2500, RESET_DELAY = 3000;
	private final Paint button_paint = new Paint(Paint.ANTI_ALIAS_FLAG);
	private final Paint bitmap_paint = new Paint();
	// swallow_touch ignores the rest of the touch that opened the panel.
	// swallow_touch 用來忽略開啟面板那次觸控的後續動作。
	private boolean panel_open = false, swallow_touch = false;
	private int pressed_button = WatchControls.NONE;
	private final Runnable open_panel = new Runnable() {
		public void run() {
			// Move the pen away first so that this doesn't count as a tap.
			// 先將觸控筆移開，避免被當成一次點按。
			synchronized (PHEMApp.idle_sync) {
				PHEMNativeIF.Pen_Move(bitmap_width - 1, bitmap_height - 1);
				PHEMNativeIF.Pen_Up(bitmap_width - 1, bitmap_height - 1);
			}
			active_touch = false;
			swallow_touch = true;
			panel_open = true;
			postDelayed(close_panel, PANEL_TIMEOUT);
			invalidate();
		}
	};
	private final Runnable close_panel = new Runnable() {
		public void run() {
			panel_open = false;
			invalidate();
		}
	};
	// Release "back" first, or the emulated device would see it held down during the reset.
	// 先放開「返回」鍵，否則模擬裝置會在重置期間視為持續按住。
	private final Runnable offer_reset = new Runnable() {
		public void run() {
			Release_Button();
			MainActivity.instance.Offer_Reset();
		}
	};

	// Only needed to make Eclipse be quiet... so far as I can see, anyway.
	// 僅供版面配置工具使用。
	public PHEMView(Context context, AttributeSet attrs) {
		super(context, attrs);
	}

	public PHEMView(Context context) {
		super(context);
		if (MainActivity.enable_logging) {
			Log.d(LOG_TAG, "Creating new PHEMView.");
		}
		Point window_specs = new Point(PHEMNativeIF.INITIAL_BITMAP_WIDTH,
				PHEMNativeIF.INITIAL_BITMAP_HEIGHT);
		PHEMNativeIF.Get_Window_Size(window_specs);
		bitmap_width = display_bm_w = window_specs.x;
		bitmap_height = display_bm_h = window_specs.y;

		if (PHEMNativeIF.Is_Session_Active()) {
			if (MainActivity.enable_logging) {
				Log.d(LOG_TAG, "Active session, getting bitmap.");
			}
			ByteBuffer buffy = PHEMNativeIF.Get_PHEM_Screen_Buffer();
			// Update our bitmap with the data in the buffer.
			// 以緩衝區內容更新點陣圖。
			buffy.rewind(); // Make sure we start from beginning every time.
			mBitmap = Bitmap.createBitmap(bitmap_width, bitmap_height,
					Bitmap.Config.RGB_565);
			mBitmap.copyPixelsFromBuffer(buffy);
		} else {
			if (MainActivity.enable_logging) {
				Log.d(LOG_TAG, "No active session, setting bitmap.");
			}
			Load_Bitmap(context, R.drawable.phem_no_session);
		}
		if (MainActivity.enable_logging) {
			Log.d(LOG_TAG, "creating bitmap, w: " + bitmap_width + " h: "
					+ bitmap_height);
		}
//		mBitmap = Bitmap.createBitmap(bitmap_width, bitmap_height,
//				Bitmap.Config.RGB_565);

//		ByteBuffer temp_buf = PHEMNativeIF.Get_PHEM_Screen_Buffer();
//		temp_buf.rewind(); // Make sure we start from beginning every time.
//		mBitmap.copyPixelsFromBuffer(temp_buf);
		//invalidate();
	}

	// Show a drawable (for example "loading") instead of the emulator.
	// 顯示指定的圖片（例如「載入中」），取代模擬器畫面。
	public void Load_Bitmap(Context context, int the_drawable) {
		if (MainActivity.enable_logging) {
			Log.d(LOG_TAG, "Load_Bitmap.");
		}
		/* Set the options */
		Options opts = new Options();
		opts.inDither = true;
		opts.inPreferredConfig = Bitmap.Config.RGB_565;
		opts.inScaled = false; /* Flag for no scaling */

		/* Load the bitmap with the options */
		mBitmap = BitmapFactory.decodeResource(context.getResources(),
		                                           the_drawable, opts);
		bitmap_height = mBitmap.getHeight();
		bitmap_width = mBitmap.getWidth();
		session_bitmap = false;
		invalidate();
	}

	@Override
	protected void onSizeChanged(int xNew, int yNew, int xOld, int yOld) {
		super.onSizeChanged(xNew, yNew, xOld, yOld);
		view_width = xNew;
		view_height = yNew;
		if (MainActivity.enable_logging) {
			Log.d(LOG_TAG, "onSizeChanged, w:" + view_width + " h:"
					+ view_height);
		}
	}

	@Override
	protected void onDraw(Canvas canvas) {
		if (MainActivity.enable_logging) { Log.d(LOG_TAG, "onDraw."); }
		// Draw bitmap, maximizing size while maintaining aspect ratio.
		// 在維持長寬比的前提下，盡可能放大並繪製點陣圖。
		destiny.left = destiny.top = 0;

		if (MainActivity.is_round_watch) {
			display_bm_w = WatchControls.roundScreenSize(view_width, view_height);
			display_bm_h = display_bm_w * bitmap_height / bitmap_width;
			destiny.left = (view_width - display_bm_w) / 2;
			destiny.top = (view_height - display_bm_h) / 2;
			destiny.right = destiny.left + display_bm_w;
			destiny.bottom = destiny.top + display_bm_h;
		} else
		if (view_width * bitmap_height > view_height * bitmap_width) {
//			if (MainActivity.enable_logging) {
//				Log.d(LOG_TAG, "Window is wider than bitmap");
//			}
			// Need to center horizontally
			// 需要水平置中
			destiny.top = 0;
			display_bm_h = destiny.bottom = view_height;
			display_bm_w = (bitmap_width * view_height) / bitmap_height;
			int x_off = (view_width - display_bm_w) / 2;
			destiny.left = x_off;
			destiny.right = x_off + display_bm_w;
		} else {
//			if (MainActivity.enable_logging) {
//				Log.d(LOG_TAG, "Bitmap is wider than window");
//			}
			// Need to center vertically
			// 需要垂直置中
			destiny.left = 0;
			display_bm_w = destiny.right = view_width;
			display_bm_h = (view_width * bitmap_height) / bitmap_width;
			int y_off = (view_height - display_bm_h) / 2;
			destiny.top = y_off;
			destiny.bottom = display_bm_h + y_off;
		}

//		if (MainActivity.enable_logging) {
//			Log.d(LOG_TAG, "w:" + display_bm_w + " h:" + display_bm_h);
//		}

		// Smooth the picture unless it is scaled by a whole number.
		// 除非以整數倍縮放，否則對畫面做平滑處理。
		bitmap_paint.setFilterBitmap((MainActivity.is_watch || PHEMNativeIF.Is_Wide_Screen())
				&& display_bm_w % bitmap_width != 0);
		canvas.drawBitmap(mBitmap, null, destiny, bitmap_paint);

		if (MainActivity.is_round_watch) {
			button_paint.setColor(0xff909090);
			WatchControls.drawRing(canvas, button_paint, view_width, view_height, destiny);
		} else if (panel_open) {
			button_paint.setColor(0xffffffff);
			WatchControls.drawPanel(canvas, button_paint, view_width, view_height);
		}
		// if (MainActivity.enable_logging) {Log.d(LOG_TAG, "redrawn at " +
		// System.currentTimeMillis());}
	}

	// Called when a session starts or changes its skin.
	// 工作階段啟動或更換外觀時呼叫。
	void set_Bitmap_Size(int W, int H) {
		if (MainActivity.enable_logging) {
			Log.d(LOG_TAG, "set_Bitmap_Size");
			Log.d(LOG_TAG, "w=" + W + " h=" + H);
		}
		session_bitmap = true;
		bitmap_width = W;
		bitmap_height = H;
		mBitmap = Bitmap.createBitmap(bitmap_width, bitmap_height,
				Bitmap.Config.RGB_565);
	}

	// Fetch the new picture. Called on the idle thread, hence postInvalidate.
	// 取得新畫面。由 idle 執行緒呼叫，因此使用 postInvalidate。
	void set_Bitmap() {
//		if (MainActivity.enable_logging) {
//			Log.d(LOG_TAG, "set_Bitmap.");
//		}
		if (!session_bitmap) {
			Log.e(LOG_TAG, "set_Bitmap but not session bitmap!");
		}
		ByteBuffer buffy = PHEMNativeIF.Get_PHEM_Screen_Buffer();
		// Update our bitmap with the new data in the buffer.
		buffy.rewind(); // Make sure we start from beginning every time.
		mBitmap.copyPixelsFromBuffer(buffy);
		
		this.postInvalidate();
		/*this.post(new Runnable() {
			@Override
			public void run() {

				// force a redraw
				invalidate();

			}
		});*/
		
		
		/*
		ByteBuffer buffy = PHEMNativeIF.Get_PHEM_Screen_Buffer();
		// Update our bitmap with the new data in the buffer.
		buffy.rewind(); // Make sure we start from beginning every time.
		mBitmap.copyPixelsFromBuffer(buffy);
		// force a redraw
		invalidate();
		*/
	}

	// Utility function, figure out how far the new event is from the
	// previous one.
	// 工具函式：計算新事件與前一事件的距離。
	int evt_distance(int old_x, int old_y, int new_x, int new_y) {
		int xdist = new_x - old_x;
		int ydist = new_y - old_y;
		return (int) (Math.sqrt((double) (xdist * xdist + ydist * ydist)) + 0.5);
	}

	// Press a watch button. Holding "back" starts the timer for the reset dialog.
	// 按下手錶按鈕；按住「返回」時會開始重置對話框的計時。
	private void Press_Button(int button) {
		pressed_button = button;
		synchronized (PHEMApp.idle_sync) {
			PHEMNativeIF.Button_Event(button, true);
		}
		if (button == WatchControls.BACK) {
			postDelayed(offer_reset, RESET_DELAY);
		}
	}

	// Release the button that is currently pressed, if any.
	// 放開目前按下的按鈕（若有）。
	private void Release_Button() {
		removeCallbacks(offer_reset);
		if (pressed_button == WatchControls.NONE) {
			return;
		}
		synchronized (PHEMApp.idle_sync) {
			PHEMNativeIF.Button_Event(pressed_button, false);
		}
		pressed_button = WatchControls.NONE;
	}

	// Handles the buttons on watches. Returns true if the touch was for one of them.
	// 處理手錶上的按鈕；若該次觸控屬於按鈕則回傳 true。
	private boolean Watch_Touch(MotionEvent evt) {
		int action = evt.getActionMasked();
		boolean ended = action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL;

		// The touch belongs to a button already. Wait for it to end.
		// 這次觸控已屬於某個按鈕，等待它結束。
		if (swallow_touch || pressed_button != WatchControls.NONE) {
			if (ended) {
				swallow_touch = false;
				Release_Button();
			}
			return true;
		}

		if (action == MotionEvent.ACTION_DOWN) {
			// The panel is open: the touch selects a button and keeps the panel open for a while.
			// 面板已開啟：此次觸控用來選擇按鈕，並延長面板的顯示時間。
			if (panel_open) {
				removeCallbacks(close_panel);
				postDelayed(close_panel, PANEL_TIMEOUT);
				Press_Button(WatchControls.panelButton(evt.getX(), evt.getY(), view_width, view_height));
				return true;
			}
			if (MainActivity.is_round_watch) {
				// Outside the Palm screen, that is, in the ring
				// 位於 Palm 畫面之外，也就是圓環上
				if (!destiny.contains((int) evt.getX(), (int) evt.getY())) {
					Press_Button(WatchControls.ringButton(evt.getX() - view_width / 2f,
							evt.getY() - view_height / 2f));
					return true;
				}
			} else {
				down_x = evt.getX();
				down_y = evt.getY();
				postDelayed(open_panel, PANEL_DELAY);
			}
		// Lifting or moving the finger cancels the long press.
		// 手指放開或移動時，取消長按。
		} else if (ended || Math.hypot(evt.getX() - down_x, evt.getY() - down_y) > 12) {
			removeCallbacks(open_panel);
		}

		return false;
	}

	// Where the current touch started
	// 本次觸控的起點
	private float down_x, down_y;

	@Override
	public boolean onTouchEvent(MotionEvent evt) {
		if (MainActivity.is_watch && Watch_Touch(evt)) {
			return true;
		}
		// Need to smooth and filter the touch event stream, so need
		// to measure the time between events.
		// 需要對觸控事件做平滑與過濾，因此要量測事件之間的時間。
		long cur_evt_time = System.currentTimeMillis();

		// Make sure that the event's actually on the emulator skin. Wouldn't
		// want to send a negative position on to the emulator...
		// 確認事件確實落在模擬器外觀上，避免傳出負的座標。
		if (destiny.contains((int) evt.getX(), (int) evt.getY())) {
			float eventX = evt.getX() - destiny.left;
			float eventY = evt.getY() - destiny.top;
			// Map event coords to emulator coords.
			// 將事件座標換算為模擬器座標。
			int pix_x = (int) (((eventX * bitmap_width) / display_bm_w) + 0.5);
			int pix_y = (int) (((eventY * bitmap_height) / display_bm_h) + 0.5);
			if (MainActivity.enable_logging) {
				Log.d(LOG_TAG, "onTouchEvent, x:" + pix_x + " y:" + pix_y);
			}
			// Figure out what type it is, pass it on to the native code.
			// 判斷事件類型並傳給原生程式。
			switch (evt.getAction()) {
			case MotionEvent.ACTION_DOWN:
				if (MainActivity.enable_logging) {
					Log.d(LOG_TAG, "onTouchEvent, down x:" + pix_x + " y:"
							+ pix_y);
				}
				//MainActivity.Pause_The_Idle_Thread();
				//MainActivity.Send_Pen(IdleHandler.PEN_DOWN, pix_x, pix_y);
				synchronized (PHEMApp.idle_sync) {
					PHEMNativeIF.Pen_Down(pix_x, pix_y);
				}
				//MainActivity.Resume_The_Idle_Thread();
				last_evt_time = cur_evt_time;
				last_pix_x = pix_x;
				last_pix_y = pix_y;
				active_touch = true;
				out_of_rect = false;
				return true;
			case MotionEvent.ACTION_MOVE:
				// In practice, there's a fair amount of 'jitter' in touch
				// events. The emulator was written with mice in mind, not
				// touch screens. So we don't pass on events that come in
				// 'too fast' or are 'too small'.
				// 觸控事件實際上常有抖動，而模擬器是以滑鼠為前提設計的，因此間隔太短或移動太小
				// 的事件不會傳出。
				int diff_pos = evt_distance(last_pix_x, last_pix_y, pix_x,
						pix_y);
				long diff_time = cur_evt_time - last_evt_time;
				if (diff_time > MainActivity.smooth_period
						|| diff_pos > MainActivity.smooth_pixels) {
					if (MainActivity.enable_logging) {
						Log.d(LOG_TAG, "onTouchEvent, passing move x:" + pix_x
								+ " y:" + pix_y);
					}
					last_evt_time = cur_evt_time;
					last_pix_x = pix_x;
					last_pix_y = pix_y;
					//MainActivity.Pause_The_Idle_Thread();
					if (out_of_rect) {
						// We must have moved into the emulator skin from outside.
						// Pretend this was a pen_down.
						// 手指由外部移入模擬器外觀，視為觸控筆按下。
						synchronized (PHEMApp.idle_sync) {
						PHEMNativeIF.Pen_Down(pix_x, pix_y);
						}
						//MainActivity.Send_Pen(IdleHandler.PEN_DOWN, pix_x, pix_y);
						out_of_rect = false;
						active_touch = true; // Start a new touch.
					} else {
						// Just an ordinary move.
						synchronized (PHEMApp.idle_sync) {
						PHEMNativeIF.Pen_Move(pix_x, pix_y);
						}
						//MainActivity.Send_Pen(IdleHandler.PEN_MOVE, pix_x, pix_y);
					}
					//MainActivity.Resume_The_Idle_Thread();
				} else {
					if (MainActivity.enable_logging) {
						Log.d(LOG_TAG, "onTouchEvent, suppressing move x:"
								+ pix_x + " y:" + pix_y);
					}
				}
				return true;
			case MotionEvent.ACTION_UP:
				if (MainActivity.enable_logging) {
					Log.d(LOG_TAG, "onTouchEvent, up x:" + pix_x + " y:"
							+ pix_y);
				}
				//MainActivity.Pause_The_Idle_Thread();
				synchronized (PHEMApp.idle_sync) {
				PHEMNativeIF.Pen_Up(pix_x, pix_y);
				}
				//MainActivity.Send_Pen(IdleHandler.PEN_UP, pix_x, pix_y);
				//MainActivity.Resume_The_Idle_Thread();
				last_evt_time = cur_evt_time;
				last_pix_x = pix_x;
				last_pix_y = pix_y;
				active_touch = false;
				out_of_rect = false;
				return true;
			default:
				break;
			}
		} else {
			if (MainActivity.enable_logging) {
				Log.d(LOG_TAG, "Event not in emulator rect.");
			}
			out_of_rect = true;
			switch (evt.getAction()) {
			case MotionEvent.ACTION_DOWN:
				// This doesn't start a touch.
				break;
			case MotionEvent.ACTION_UP:
				active_touch = false;
				break;
			case MotionEvent.ACTION_MOVE:
				if (active_touch) {
					// We left the emulator skin. Synthesize an ACTION_UP.
					// 手指離開模擬器外觀，補上一個放開事件。
					//MainActivity.Pause_The_Idle_Thread();
					synchronized (PHEMApp.idle_sync) {
						PHEMNativeIF.Pen_Up(last_pix_x, last_pix_y);
					}
					//MainActivity.Send_Pen(IdleHandler.PEN_UP, last_pix_x, last_pix_y);
					//MainActivity.Resume_The_Idle_Thread();
					active_touch = false;
				}
			}
		}
		return false;
	}
}
