package com.perpendox.phem;

// Palm GPS software predates multi-constellation receivers and only knows the
// "GP" talker ID. Modern phones report position fixes as "GN".
// Palm 的 GPS 軟體早於多星系接收器問世，只認得「GP」識別碼；而現代手機的定位資料會標示為「GN」。
final class Nmea {
	private Nmea() {
	}

	// Returns the sentence to give the Palm, or null to drop it.
	// 回傳要交給 Palm 的語句；若應捨棄則回傳 null。
	static String toGpsSentence(String nmea) {
		if (nmea.startsWith("$GP")) {
			return nmea;
		}
		int star = nmea.lastIndexOf('*');
		if (!nmea.startsWith("$GN") || star < 0 || star + 3 > nmea.length()) {
			return null;
		}
		// GSA and GSV repeat per constellation and would confuse old parsers.
		// GSA 與 GSV 會依各衛星星系重複出現，可能讓舊的解析程式混淆。
		if (nmea.startsWith("$GNGSA") || nmea.startsWith("$GNGSV")) {
			return null;
		}
		String body = "GP" + nmea.substring(3, star);
		// The checksum covers everything between $ and *, so it has to be calculated again.
		// 檢查碼涵蓋 $ 與 * 之間的所有字元，因此必須重新計算。
		int sum = 0;
		for (int i = 0; i < body.length(); ++i) {
			sum ^= body.charAt(i);
		}
		return "$" + body + "*" + String.format(java.util.Locale.US, "%02X", sum & 0xff)
				+ nmea.substring(star + 3);
	}
}
