/*
 * Copyright (c) 2026 Denir Li (developed with AI assistance)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

package com.perpendox.phem;

import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.net.SocketTimeoutException;

// Connects the emulated USB port to a sync program on a computer. When a HotSync starts on the Palm,
// this opens a TCP connection to the computer and passes on the bytes unchanged in both directions.
// The network mode of pilot-link ("pilot-xfer -p net:any") uses the same protocol as USB does.
// 將模擬的 USB 連接埠連接到電腦上的同步程式。Palm 開始 HotSync 時，會與電腦建立 TCP 連線，並將資料
// 原封不動地雙向轉送。pilot-link 的網路模式（pilot-xfer -p net:any）與 USB 使用相同的協定。
// This class doesn't use anything from Android, so that it can be tested on a PC.
// 此類別不使用任何 Android 功能，因此可在電腦上測試。
class HotSyncBridge implements Runnable {
	static final int DEFAULT_PORT = 14238;

	private static final int CONNECT_TIMEOUT_MS = 3000;
	private static final int RETRY_DELAY_MS = 1000;
	private static final int POLL_MS = 500;
	// How long the Palm may take to finish after the sync program hung up
	// 同步程式中斷連線後，等待 Palm 結束的時間
	private static final int FINISH_TIMEOUT_MS = 3000;

	// All methods are called on the thread of the bridge.
	// 所有方法都在橋接執行緒上呼叫。
	interface Listener {
		// A HotSync has started, but there is no address to connect to.
		// HotSync 已開始，但尚未設定連線位址。
		void onAddressNeeded();

		// The computer can't be reached. Called once per HotSync, while the bridge keeps trying.
		// 無法連線到電腦。每次 HotSync 只會呼叫一次，橋接會持續重試。
		void onCannotConnect(Address address);

		void onConnected(Address address);

		// The connection broke before the Palm was done.
		// Palm 完成之前連線就已中斷。
		void onConnectionLost(Address address);

		// Whether a HotSync is in progress, from the point where it looks for the computer.
		// HotSync 是否進行中；從開始尋找電腦時起算。
		void onActiveChanged(boolean active);
	}

	static final class Address {
		final String host;
		final int port;

		private Address(String host, int port) {
			this.host = host;
			this.port = port;
		}

		// Accepts "host", "host:port", "[IPv6]:port" and a plain IPv6 address. Returns null if the
		// text is none of these.
		// 接受「主機」、「主機:連接埠」、「[IPv6]:連接埠」以及單獨的 IPv6 位址；若都不符合則回傳 null。
		static Address parse(String text) {
			String host = text.trim();
			String port = null;

			if (host.startsWith("[")) {
				final int end = host.indexOf(']');
				if (end < 0) return null;

				final String rest = host.substring(end + 1);
				if (rest.startsWith(":")) {
					port = rest.substring(1);
				} else if (!rest.isEmpty()) {
					return null;
				}
				host = host.substring(1, end);
			} else if (host.indexOf(':') >= 0 && host.indexOf(':') == host.lastIndexOf(':')) {
				port = host.substring(host.indexOf(':') + 1);
				host = host.substring(0, host.indexOf(':'));
			}

			if (host.isEmpty() || !host.matches("[A-Za-z0-9._:%-]+")) return null;
			if (port == null) return new Address(host, DEFAULT_PORT);
			if (!port.matches("[0-9]{1,5}")) return null;

			final int number = Integer.parseInt(port);
			return number >= 1 && number <= 65535 ? new Address(host, number) : null;
		}

		@Override
		public String toString() {
			final String name = host.indexOf(':') >= 0 ? "[" + host + "]" : host;
			return port == DEFAULT_PORT ? host : name + ":" + port;
		}
	}

	private final Listener listener;
	private volatile Address address;

	HotSyncBridge(Listener listener) {
		this.listener = listener;
	}

	void start() {
		final Thread thread = new Thread(this, "HotSyncBridge");
		thread.setDaemon(true);
		thread.start();
	}

	// May be null. Takes effect immediately if the Palm is still waiting for a connection.
	// 可為 null。若 Palm 仍在等待連線，會立即生效。
	void setAddress(Address new_address) {
		address = new_address;
	}

	Address getAddress() {
		return address;
	}

	private static boolean isDevicePresent() {
		return PHEMNativeIF.UsbWaitForDevice(0);
	}

	@Override
	public void run() {
		while (true) {
			if (!PHEMNativeIF.UsbWaitForDevice(60000)) continue;

			listener.onActiveChanged(true);
			try {
				sync();
			} catch (InterruptedException e) {
				return;
			} finally {
				listener.onActiveChanged(false);
			}
		}
	}

	private void sync() throws InterruptedException {
		boolean asked = false;
		boolean complained = false;

		// The Palm gives up on its own after about a minute.
		// Palm 約一分鐘後會自行放棄。
		while (isDevicePresent()) {
			final Address target = address;

			if (target == null) {
				if (!asked) listener.onAddressNeeded();
				asked = true;
				Thread.sleep(POLL_MS);
				continue;
			}

			try (Socket socket = new Socket()) {
				socket.connect(new InetSocketAddress(target.host, target.port), CONNECT_TIMEOUT_MS);
				socket.setTcpNoDelay(true);
				socket.setKeepAlive(true);

				if (!PHEMNativeIF.UsbOpen()) return;

				listener.onConnected(target);
				if (!transfer(socket)) listener.onConnectionLost(target);
				return;
			} catch (IOException e) {
				if (!complained) listener.onCannotConnect(target);
				complained = true;
			}

			Thread.sleep(RETRY_DELAY_MS);
		}
	}

	// Pass on data until one side hangs up. Returns whether the Palm ended the connection.
	// 轉送資料，直到其中一方中斷連線。回傳是否由 Palm 結束連線。
	private boolean transfer(final Socket socket) throws InterruptedException {
		final Thread from_computer = new Thread(new Runnable() {
			@Override
			public void run() {
				copyToDevice(socket);
			}
		}, "HotSyncBridge receive");
		from_computer.setDaemon(true);
		from_computer.start();

		boolean ended_by_device = false;
		try {
			ended_by_device = copyFromDevice(socket, from_computer);
		} finally {
			PHEMNativeIF.UsbClose();
			closeQuietly(socket);
			from_computer.join();
		}

		return ended_by_device;
	}

	private boolean copyFromDevice(Socket socket, Thread from_computer) {
		final byte[] buffer = new byte[4096];
		boolean can_send = true;
		long hung_up_at = 0;

		while (true) {
			final int count = PHEMNativeIF.UsbRead(buffer, POLL_MS);
			if (count < 0) return true;

			if (can_send && count > 0) {
				try {
					final OutputStream stream = socket.getOutputStream();
					stream.write(buffer, 0, count);
				} catch (IOException e) {
					can_send = false;
				}
			}

			// At the end of a HotSync, the sync program may hang up first. Let the Palm finish then,
			// as it would report an error otherwise.
			// HotSync 結束時，同步程式可能先中斷連線。此時讓 Palm 自行結束，否則它會回報錯誤。
			if (!can_send || !from_computer.isAlive()) {
				final long now = System.nanoTime() / 1000000;
				if (hung_up_at == 0) hung_up_at = now;
				if (now - hung_up_at > FINISH_TIMEOUT_MS) return false;
			}
		}
	}

	private void copyToDevice(Socket socket) {
		final byte[] buffer = new byte[4096];

		try {
			// Wake up regularly to see if the Palm is still there. Closing the socket then also ends
			// a write that is stuck.
			// 定期檢查 Palm 是否仍在連線；若已離線，關閉 socket 也能結束卡住的寫入動作。
			socket.setSoTimeout(POLL_MS);
			final InputStream stream = socket.getInputStream();

			while (true) {
				final int count;
				try {
					count = stream.read(buffer);
				} catch (SocketTimeoutException e) {
					if (!isDevicePresent()) break;
					continue;
				}
				if (count < 0) return;

				boolean closed = false;
				for (int offset = 0; offset < count && !closed;) {
					final int written =
							PHEMNativeIF.UsbWrite(buffer, offset, count - offset, POLL_MS);
					if (written < 0) closed = true;
					else offset += written;
				}
				if (closed) break;
			}
		} catch (IOException e) {
			return;
		}

		closeQuietly(socket);
	}

	private static void closeQuietly(Socket socket) {
		try {
			socket.close();
		} catch (IOException e) {
			// It's gone either way.
			// 無論如何連線都已結束。
		}
	}
}
