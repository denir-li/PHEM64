/*
 * Copyright (c) 2026 Denir Li (developed with AI assistance)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef EmUsbPipe_h
#define EmUsbPipe_h

#include <stddef.h>

#include <condition_variable>
#include <deque>
#include <mutex>
#include <vector>

#include "EmCommon.h"

// The bytes that the guest and a sync program exchange over USB. The emulated USB host is on one
// side and runs on the CPU thread. The other side is for whatever talks to the sync program and may
// run on any other thread.
// 模擬端程式與同步程式透過 USB 交換的資料。一側是模擬的 USB 主機，在 CPU 執行緒上執行；另一側供負責與
// 同步程式溝通的程式使用，可在任何其他執行緒上執行。
//
// How to use it from the side of the sync program: wait for the device, call Open, then call Read and
// Write until they report that the connection is closed. Every new sync needs another Open.
// 同步程式端的用法：先等待裝置，呼叫 Open，再反覆呼叫 Read 與 Write，直到回報連線已關閉為止。每次同步都
// 必須重新呼叫 Open。
class EmUsbPipe {
   public:
    // There is only one USB cable.
    // USB 傳輸線只有一條。
    static EmUsbPipe& Instance();

    // --- Sync program ---
    // --- 同步程式 ---

    // Wait until a device is ready to sync. Returns false after timeoutMs.
    // 等待裝置準備好進行同步；超過 timeoutMs 毫秒則回傳 false。
    bool WaitForDevice(int timeoutMs);

    // Returns false if there is no device. The guest isn't asked for any data before this.
    // 若沒有裝置則回傳 false。呼叫此函式之前，不會向模擬端程式讀取任何資料。
    bool Open();
    // Hang up. The guest is told that the connection is gone.
    // 中斷連線；模擬端程式會收到連線已關閉的通知。
    void Close();

    // Wait for data and return at most size bytes. Returns 0 after timeoutMs, and -1 if the
    // connection is closed and there is nothing left to read.
    // 等待資料，最多回傳 size 個位元組。超過 timeoutMs 毫秒則回傳 0；若連線已關閉且沒有剩餘資料則回傳 -1。
    int Read(uint8* buffer, size_t size, int timeoutMs);

    // Wait until there is room, then queue at most size bytes. Return values as for Read.
    // 等待緩衝區有空間後，最多將 size 個位元組排入佇列；回傳值的意義與 Read 相同。
    int Write(const uint8* data, size_t size, int timeoutMs);

    // --- USB host ---
    // --- USB 主機 ---

    void DeviceConnected();
    void DeviceDisconnected();

    bool IsOpen();

    // Whether another packet from the device fits.
    // 是否還能容納裝置傳來的下一個封包。
    bool CanReceive();
    void Received(const std::vector<uint8>& data);

    // Take at most size bytes that are meant for the device.
    // 取出最多 size 個要傳給裝置的位元組。
    void TakeForDevice(std::vector<uint8>& data, size_t size);

   private:
    EmUsbPipe() = default;

    std::mutex mutex;
    std::condition_variable changed;

    bool deviceConnected{false};
    bool open{false};
    std::deque<uint8> fromDevice;
    std::deque<uint8> toDevice;
};

#endif  // EmUsbPipe_h
