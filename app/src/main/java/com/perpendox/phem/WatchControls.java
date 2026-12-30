package com.perpendox.phem;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Rect;

// On-screen stand-ins for the buttons of the Fossil Wrist PDA. On round watches they
// sit in the ring around the Palm screen, roughly where they are on the original. On
// square watches the Palm screen covers everything, so a long press brings them up.
// 以螢幕上的按鈕代替 Fossil Wrist PDA 的實體按鍵。圓形手錶將按鈕排在 Palm 畫面外圍的圓環，位置大致
// 與實機相同；方形手錶的 Palm 畫面占滿螢幕，因此以長按叫出按鈕。
// This class only knows about geometry and drawing. PHEMView handles the touches.
// 此類別只負責位置計算與繪圖，觸控由 PHEMView 處理。
final class WatchControls {
	// Button IDs of the native code
	// 原生程式使用的按鍵編號，參見 PHEMNativeIF.cpp 的 ButtonEvent
	static final int NONE = -1;
	static final int BACK = 0;
	static final int ROCKER_UP = 1;
	static final int PAGE_UP = 2;
	static final int PAGE_DOWN = 3;
	static final int ROCKER_DOWN = 4;
	static final int ROCKER_PUSH = 5;

	// Layout of the panel on square watches: rows, then columns
	// 方形手錶的面板配置：先列、後欄
	private static final int[][] PANEL = {
			{ BACK, ROCKER_UP, PAGE_UP },
			{ ROCKER_PUSH, ROCKER_DOWN, PAGE_DOWN } };

	private WatchControls() {
	}

	// The Palm screen must fit into the circle. Use a multiple of half its size to keep
	// text legible.
	// Palm 畫面必須能放進圓形內；大小取 80 的倍數（畫面邊長 160 的一半），文字才容易閱讀。
	static int roundScreenSize(int width, int height) {
		// Side of the largest square that fits into the circle
		// 圓內最大正方形的邊長
		int inscribed = (int) (Math.min(width, height) * Math.sqrt(0.5));
		return Math.max(80, inscribed / 80 * 80);
	}

	// Coordinates are relative to the center of the watch.
	// 依觸控位置的角度判斷按鈕；座標以手錶中心為原點。
	static int ringButton(float dx, float dy) {
		double angle = Math.toDegrees(Math.atan2(dy, dx)); // 0 = right, 90 = bottom

		// Right: push. Left third: back. The rest is split at 60 degrees above and below.
		// 右側為搖桿按下，左側三分之一為返回，其餘以上下 60 度為界劃分。
		if (Math.abs(angle) <= 16) return ROCKER_PUSH;
		if (Math.abs(angle) >= 125) return BACK;
		if (angle < -60) return ROCKER_UP;
		if (angle < 0) return PAGE_UP;
		if (angle < 60) return PAGE_DOWN;
		return ROCKER_DOWN;
	}

	// The panel divides the screen into 3 columns and 2 rows. Touches outside are
	// clamped to the edge.
	// 面板將螢幕分成 3 欄 2 列；超出範圍的觸控會歸到邊緣的按鈕。
	static int panelButton(float x, float y, int width, int height) {
		int col = Math.min(2, Math.max(0, (int) (x * 3 / width)));
		int row = Math.min(1, Math.max(0, (int) (y * 2 / height)));
		return PANEL[row][col];
	}

	// Draw the buttons around the Palm screen. The angles must match ringButton.
	// 在 Palm 畫面周圍繪製按鈕；角度必須與 ringButton 一致。
	static void drawRing(Canvas canvas, Paint paint, int width, int height, Rect screen) {
		float cx = width / 2f, cy = height / 2f;
		float outer = Math.min(width, height) / 2f, half = screen.width() / 2f;
		int[] buttons = { ROCKER_PUSH, PAGE_UP, ROCKER_UP, BACK, ROCKER_DOWN, PAGE_DOWN };
		int[] angles = { 0, -32, -90, 180, 90, 32 };

		for (int i = 0; i < buttons.length; ++i) {
			double a = Math.toRadians(angles[i]);
			float cos = (float) Math.cos(a), sin = (float) Math.sin(a);
			// Halfway between the edge of the screen and the edge of the watch
			float radius = (outer + half / Math.max(Math.abs(cos), Math.abs(sin))) / 2;
			drawButton(canvas, paint, buttons[i], cx + radius * cos, cy + radius * sin,
					(outer - half) * 0.2f);
		}
	}

	// Darken the Palm screen and draw the buttons over it.
	// 將 Palm 畫面調暗，並在上面繪製按鈕。
	static void drawPanel(Canvas canvas, Paint paint, int width, int height) {
		canvas.drawColor(0xb0000000);
		for (int row = 0; row < 2; ++row) {
			for (int col = 0; col < 3; ++col) {
				drawButton(canvas, paint, PANEL[row][col], width * (2 * col + 1) / 6f,
						height * (2 * row + 1) / 4f, height * 0.08f);
			}
		}
	}

	// (x, y) is the center and s the size. Push is a dot, back and the rocker are triangles, the
	// page buttons are double triangles.
	// (x, y) 為中心，s 為大小。搖桿按下為圓點，返回與搖桿方向為三角形，翻頁鍵為雙三角形。
	private static void drawButton(Canvas canvas, Paint paint, int button, float x, float y, float s) {
		switch (button) {
			case ROCKER_PUSH:
				canvas.drawCircle(x, y, s, paint);
				break;
			case BACK:
				triangle(canvas, paint, x, y, s, -1, 0);
				break;
			case ROCKER_UP:
				triangle(canvas, paint, x, y, s, 0, -1);
				break;
			case ROCKER_DOWN:
				triangle(canvas, paint, x, y, s, 0, 1);
				break;
			case PAGE_UP:
				triangle(canvas, paint, x, y - s * 0.6f, s * 0.8f, 0, -1);
				triangle(canvas, paint, x, y + s * 0.6f, s * 0.8f, 0, -1);
				break;
			case PAGE_DOWN:
				triangle(canvas, paint, x, y - s * 0.6f, s * 0.8f, 0, 1);
				triangle(canvas, paint, x, y + s * 0.6f, s * 0.8f, 0, 1);
				break;
		}
	}

	// (dx, dy) is the direction in which the triangle points.
	// (dx, dy) 為三角形所指的方向。
	private static void triangle(Canvas canvas, Paint paint, float x, float y, float s, int dx, int dy) {
		Path path = new Path();
		path.moveTo(x + dx * s, y + dy * s);
		path.lineTo(x - dx * s * 0.6f + dy * s, y - dy * s * 0.6f + dx * s);
		path.lineTo(x - dx * s * 0.6f - dy * s, y - dy * s * 0.6f - dx * s);
		path.close();
		canvas.drawPath(path, paint);
	}
}
