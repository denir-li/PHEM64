/*
 * Copyright (c) 2026 Denir Li (developed with AI assistance)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "EmCommon.h"
#include "EmUsbPipe.h"

#include <algorithm>
#include <chrono>

namespace {
    // Once this much is waiting, the sender has to wait. The guest does so on its own if its packets
    // are not accepted.
    // 等待中的資料達到此數量時，傳送端必須等候；若封包未被接收，模擬端程式會自行等候。
    constexpr size_t kMaxQueued = 32 * 1024;
    constexpr size_t kMaxPacketSize = 64;

    size_t Take(std::deque<uint8>& queue, uint8* buffer, size_t size) {
        const size_t count = std::min(size, queue.size());

        std::copy(queue.begin(), queue.begin() + count, buffer);
        queue.erase(queue.begin(), queue.begin() + count);

        return count;
    }
}  // namespace

EmUsbPipe& EmUsbPipe::Instance() {
    // Never destroyed, as other threads may still be waiting when the process exits.
    // 永不解構，因為處理程序結束時可能仍有其他執行緒在等待。
    static EmUsbPipe* const instance = new EmUsbPipe;
    return *instance;
}

bool EmUsbPipe::WaitForDevice(int timeoutMs) {
    std::unique_lock<std::mutex> lock(mutex);

    return changed.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                            [this] { return deviceConnected; });
}

bool EmUsbPipe::Open() {
    std::lock_guard<std::mutex> lock(mutex);
    if (!deviceConnected) return false;

    open = true;
    fromDevice.clear();
    toDevice.clear();

    return true;
}

void EmUsbPipe::Close() {
    std::lock_guard<std::mutex> lock(mutex);
    if (!open) return;

    // The host needs a moment to notice. Until then, the device must not be used for another sync.
    // 主機需要一點時間才會發現；在此之前，不可再以同一裝置進行另一次同步。
    deviceConnected = false;
    open = false;
    fromDevice.clear();
    toDevice.clear();
    changed.notify_all();
}

int EmUsbPipe::Read(uint8* buffer, size_t size, int timeoutMs) {
    std::unique_lock<std::mutex> lock(mutex);

    changed.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                     [this] { return !fromDevice.empty() || !open; });

    // What the device sent before it disconnected can still be read.
    // 裝置中斷連線之前送出的資料仍可讀取。
    if (fromDevice.empty()) return open ? 0 : -1;

    return int(Take(fromDevice, buffer, size));
}

int EmUsbPipe::Write(const uint8* data, size_t size, int timeoutMs) {
    std::unique_lock<std::mutex> lock(mutex);

    changed.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                     [this] { return toDevice.size() < kMaxQueued || !open; });

    if (!open) return -1;

    const size_t count = std::min(size, kMaxQueued - toDevice.size());
    toDevice.insert(toDevice.end(), data, data + count);

    return int(count);
}

void EmUsbPipe::DeviceConnected() {
    std::lock_guard<std::mutex> lock(mutex);

    deviceConnected = true;
    changed.notify_all();
}

void EmUsbPipe::DeviceDisconnected() {
    std::lock_guard<std::mutex> lock(mutex);

    deviceConnected = false;
    open = false;
    toDevice.clear();
    changed.notify_all();
}

bool EmUsbPipe::IsOpen() {
    std::lock_guard<std::mutex> lock(mutex);
    return open;
}

bool EmUsbPipe::CanReceive() {
    std::lock_guard<std::mutex> lock(mutex);
    return open && fromDevice.size() + kMaxPacketSize <= kMaxQueued;
}

void EmUsbPipe::Received(const std::vector<uint8>& data) {
    std::lock_guard<std::mutex> lock(mutex);
    if (!open) return;

    fromDevice.insert(fromDevice.end(), data.begin(), data.end());
    changed.notify_all();
}

void EmUsbPipe::TakeForDevice(std::vector<uint8>& data, size_t size) {
    std::lock_guard<std::mutex> lock(mutex);

    data.resize(std::min(size, toDevice.size()));
    if (data.empty()) return;

    Take(toDevice, data.data(), data.size());
    changed.notify_all();
}
