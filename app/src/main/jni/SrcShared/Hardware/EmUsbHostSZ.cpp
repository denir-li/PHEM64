/*
 * Copyright (c) 2026 Denir Li (developed with AI assistance)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "EmCommon.h"
#include "EmUsbHostSZ.h"

#include <android/log.h>

#include "EmStream.h"
#include "EmUsbPipe.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "libpose", __VA_ARGS__)

namespace {
    constexpr int kStepsPerFrame = EmUsbHostSZ::kStepsPerSecond / 1000;

    // Timings of the USB specification, in steps
    // USB 規格規定的時間，以步驟數表示
    constexpr int kDebounceTime = EmUsbHostSZ::kStepsPerSecond / 10;
    constexpr int kResetTime = EmUsbHostSZ::kStepsPerSecond / 20;
    constexpr int kRecoveryTime = EmUsbHostSZ::kStepsPerSecond / 100;
    constexpr int kTransferTimeout = EmUsbHostSZ::kStepsPerSecond * 5;

    // Standard requests and descriptor types
    // 標準要求與描述子類型
    constexpr uint8 kDeviceToHost = 0x80;
    constexpr uint8 kSetAddress = 5;
    constexpr uint8 kGetDescriptor = 6;
    constexpr uint8 kSetConfiguration = 9;

    // Vendor requests of Palm OS devices
    // Palm OS 裝置的廠商要求
    constexpr uint8 kVendorIn = 0xC2;
    constexpr uint8 kPalmCloseNotification = 2;
    constexpr uint8 kPalmGetExtConnectionInfo = 4;

    // The reply to GetExtConnectionInfo is a header, followed by the ports.
    // GetExtConnectionInfo 的回應由標頭與各連接埠的資料組成。
    constexpr size_t kConnectionInfoSize = 20;
    constexpr size_t kConnectionInfoHeaderSize = 4;
    constexpr size_t kConnectionInfoPortSize = 8;

    constexpr uint8 kDescriptorDevice = 1;
    constexpr uint8 kDescriptorConfiguration = 2;
    constexpr uint8 kDescriptorString = 3;
    constexpr uint8 kDescriptorInterface = 4;
    constexpr uint8 kDescriptorEndpoint = 5;

    constexpr size_t kDeviceDescriptorSize = 18;
    constexpr size_t kConfigurationDescriptorSize = 9;

    constexpr uint8 kDeviceAddress = 1;

    // What a saved session says about the connection
    // 存檔中記錄的連線狀態
    constexpr uint8 kSavedNotConfigured = 0;
    constexpr uint8 kSavedReady = 1;
    constexpr uint8 kSavedInUse = 2;

    uint16 Get16(const std::vector<uint8>& data, size_t offset) {
        return data[offset] | (data[offset + 1] << 8);
    }

    // String descriptors are UTF-16. This is only for the log, so ASCII is good enough.
    // 字串描述子採用 UTF-16；此處僅供記錄檔使用，因此只處理 ASCII。
    std::string DecodeString(const std::vector<uint8>& data) {
        std::string result;

        for (size_t i = 2; i + 1 < data.size(); i += 2) {
            const uint16 character = Get16(data, i);
            result += character >= 0x20 && character < 0x7F ? char(character) : '?';
        }

        return result;
    }
}  // namespace

EmUsbHostSZ::EmUsbHostSZ(EmUsbDeviceSZ& device) : device(device) { memset(setup, 0, sizeof(setup)); }

EmUsbHostSZ::~EmUsbHostSZ() { Reset(); }

void EmUsbHostSZ::Reset() { Enter(State::detached); }

void EmUsbHostSZ::Save(EmStream& s) const {
    uint8 saved = kSavedNotConfigured;
    if (state == State::ready) saved = pipeWasOpen ? kSavedInUse : kSavedReady;
    if (state == State::closing || state == State::closed) saved = kSavedInUse;

    s << saved << inEndpoint << outEndpoint << outPacketSize;
}

// The ROM of the Fossil Wrist PDA stops with a fatal error if the bus is reset while it is sending.
// So if the device was already configured, leave the bus alone. A sync that was in progress can't
// continue, as the sync program is no longer there. This looks like a lost connection to the guest.
// 若在傳送期間重置匯流排，Fossil Wrist PDA 的 ROM 會因嚴重錯誤而停止。因此若裝置先前已完成設定，就不再
// 變動匯流排。同步程式已不存在，進行中的同步無法繼續；對模擬端程式而言等同於連線中斷。
void EmUsbHostSZ::Load(EmStream& s) {
    Reset();

    uint8 saved;
    s >> saved >> inEndpoint >> outEndpoint >> outPacketSize;

    if (!device.IsAttached() || saved == kSavedNotConfigured) return;

    const auto isValid = [](int endpoint) {
        return endpoint > 0 && endpoint < EmUsbDeviceSZ::kEndpointCount;
    };
    if (!isValid(inEndpoint) || !isValid(outEndpoint) || outPacketSize == 0 || outPacketSize > 64)
        return;

    Enter(saved == kSavedReady ? State::ready : State::closed);
}

void EmUsbHostSZ::Enter(State newState) {
    if (state == State::ready) EmUsbPipe::Instance().DeviceDisconnected();

    if (newState == State::ready) {
        pipeWasOpen = false;
        outPacket.clear();
        EmUsbPipe::Instance().DeviceConnected();
    }

    state = newState;
    stepsInState = 0;
}

void EmUsbHostSZ::Step() {
    if (!device.IsAttached()) {
        if (state != State::detached) {
            LOGI("USB: device disconnected");
            Enter(State::detached);
        }

        return;
    }

    steps++;
    stepsInState++;

    // Once the bus is up, the host marks the start of each frame.
    // 匯流排啟用後，主機會標示每個訊框的開始。
    if (state >= State::recovery && steps % kStepsPerFrame == 0)
        device.StartOfFrame(steps / kStepsPerFrame);

    switch (state) {
        case State::detached:
            LOGI("USB: device connected");
            wasReset = false;
            maxPacketSize = 8;
            Enter(State::debounce);
            break;

        case State::debounce:
            if (stepsInState < kDebounceTime) break;

            device.BusReset(true);
            Enter(State::reset);
            break;

        case State::reset:
            if (stepsInState < kResetTime) break;

            device.BusReset(false);
            Enter(State::recovery);
            break;

        case State::recovery:
            if (stepsInState < kRecoveryTime) break;

            Enter(State::enumerate);
            BeginRequest(wasReset ? Request::setAddress : Request::deviceDescriptorStart);
            break;

        case State::enumerate: {
            const Result result = StepControl();
            if (result != Result::busy) FinishRequest(result);
            break;
        }

        case State::ready:
            TransferData();
            break;

        case State::closing:
            // Whether the device liked it doesn't matter.
            // 不論裝置是否接受，結果都相同。
            if (StepControl() != Result::busy) Enter(State::closed);
            break;

        case State::closed:
            // The guest only notices that the connection is gone after it got rid of its data.
            // 模擬端程式要先送完資料，才會發現連線已中斷。
            device.In(inEndpoint, data);
            break;

        case State::failed:
            break;
    }
}

// ---------------------------------------------------------------------------
//		• Control transfers
//		• 控制傳輸
// ---------------------------------------------------------------------------

// Only transfers without data or from device to host. The enumeration needs nothing else.
// 僅支援沒有資料，或由裝置傳向主機的傳輸；列舉過程不需要其他類型。
void EmUsbHostSZ::BeginControl(uint8 requestType, uint8 requestCode, uint16 value, uint16 index,
                               uint16 length) {
    setup[0] = requestType;
    setup[1] = requestCode;
    setup[2] = value & 0xFF;
    setup[3] = value >> 8;
    setup[4] = index & 0xFF;
    setup[5] = index >> 8;
    setup[6] = length & 0xFF;
    setup[7] = length >> 8;

    stage = Stage::setup;
    stepsInTransfer = 0;
    data.clear();
}

EmUsbHostSZ::Result EmUsbHostSZ::StepControl() {
    const size_t length = setup[6] | (setup[7] << 8);
    EmUsbDeviceSZ::Reply reply = EmUsbDeviceSZ::Reply::nak;

    if (++stepsInTransfer > kTransferTimeout) return Result::timeout;

    switch (stage) {
        case Stage::setup:
            device.Setup(setup);
            stage = length > 0 ? Stage::dataIn : Stage::status;
            return Result::busy;

        case Stage::dataIn: {
            std::vector<uint8> packet;
            reply = device.In(0, packet);

            if (reply == EmUsbDeviceSZ::Reply::ack) {
                data.insert(data.end(), packet.begin(), packet.end());

                // A short packet ends the data early.
                // 收到短封包表示資料提前結束。
                if (packet.size() < maxPacketSize || data.size() >= length) stage = Stage::status;
            }
            break;
        }

        case Stage::status: {
            // The status stage goes in the opposite direction of the data.
            // 狀態階段的方向與資料階段相反。
            std::vector<uint8> packet;
            reply = length > 0 ? device.Out(0, nullptr, 0) : device.In(0, packet);

            if (reply == EmUsbDeviceSZ::Reply::ack) return Result::done;
            break;
        }
    }

    return reply == EmUsbDeviceSZ::Reply::stall ? Result::stalled : Result::busy;
}

// ---------------------------------------------------------------------------
//		• Enumeration
//		• 列舉
// ---------------------------------------------------------------------------

void EmUsbHostSZ::BeginRequest(Request newRequest) {
    request = newRequest;

    const auto getDescriptor = [this](uint8 type, uint8 index, uint16 language, uint16 length) {
        BeginControl(kDeviceToHost, kGetDescriptor, (type << 8) | index, language, length);
    };

    switch (request) {
        case Request::deviceDescriptorStart:
            // The first 8 bytes contain the maximum packet size of endpoint 0.
            // 前 8 個位元組中含有端點 0 的最大封包大小。
            getDescriptor(kDescriptorDevice, 0, 0, 8);
            break;

        case Request::setAddress:
            BeginControl(0, kSetAddress, kDeviceAddress, 0, 0);
            break;

        case Request::deviceDescriptor:
            getDescriptor(kDescriptorDevice, 0, 0, kDeviceDescriptorSize);
            break;

        case Request::configurationDescriptorStart:
            // This part contains the size of the whole descriptor.
            // 此部分含有整個描述子的大小。
            getDescriptor(kDescriptorConfiguration, 0, 0, kConfigurationDescriptorSize);
            break;

        case Request::configurationDescriptor:
            getDescriptor(kDescriptorConfiguration, 0, 0, Get16(configurationDescriptor, 2));
            break;

        case Request::languages:
            getDescriptor(kDescriptorString, 0, 0, 255);
            break;

        case Request::manufacturer:
            getDescriptor(kDescriptorString, deviceDescriptor[14], language, 255);
            break;

        case Request::product:
            getDescriptor(kDescriptorString, deviceDescriptor[15], language, 255);
            break;

        case Request::setConfiguration:
            BeginControl(0, kSetConfiguration, configurationDescriptor[5], 0, 0);
            break;

        case Request::connectionInfo:
            BeginControl(kVendorIn, kPalmGetExtConnectionInfo, 0, 0, kConnectionInfoSize);
            break;
    }
}

void EmUsbHostSZ::Fail(const char* reason) {
    LOGI("USB: enumeration failed at step %d: %s", int(request), reason);
    Enter(State::failed);
}

void EmUsbHostSZ::FinishRequest(Result result) {
    if (result == Result::timeout) return Fail("no response");
    if (result == Result::stalled) return Fail("request refused");

    // Never trust the lengths that come from the guest.
    // 不可信任來自模擬端程式的長度值。
    switch (request) {
        case Request::deviceDescriptorStart:
            if (data.size() < 8 || data[1] != kDescriptorDevice) return Fail("bad descriptor");
            maxPacketSize = data[7];
            if (maxPacketSize < 8) return Fail("bad packet size");

            // Like most computers, reset the device again before it gets its address.
            // 與多數電腦相同，指派位址之前再重置一次裝置。
            wasReset = true;
            device.BusReset(true);
            Enter(State::reset);
            break;

        case Request::setAddress:
            BeginRequest(Request::deviceDescriptor);
            break;

        case Request::deviceDescriptor:
            if (data.size() < kDeviceDescriptorSize) return Fail("bad descriptor");
            deviceDescriptor = data;
            BeginRequest(Request::configurationDescriptorStart);
            break;

        case Request::configurationDescriptorStart:
            if (data.size() < kConfigurationDescriptorSize || Get16(data, 2) < data.size())
                return Fail("bad descriptor");
            configurationDescriptor = data;
            BeginRequest(Request::configurationDescriptor);
            break;

        case Request::configurationDescriptor:
            if (data.size() < kConfigurationDescriptorSize) return Fail("bad descriptor");
            configurationDescriptor = data;
            BeginRequest(Request::languages);
            break;

        case Request::languages:
            if (data.size() < 4) return Fail("bad descriptor");
            language = Get16(data, 2);
            BeginRequest(Request::manufacturer);
            break;

        case Request::manufacturer:
            manufacturer = DecodeString(data);
            BeginRequest(Request::product);
            break;

        case Request::product:
            product = DecodeString(data);
            BeginRequest(Request::setConfiguration);
            break;

        case Request::setConfiguration:
            LogDescriptors();
            BeginRequest(Request::connectionInfo);
            break;

        case Request::connectionInfo:
            if (!FindSyncEndpoints()) return Fail("no port for syncing");

            LOGI("USB: ready to sync, endpoints %d in, %d out", inEndpoint, outEndpoint);
            Enter(State::ready);
            break;
    }
}

// ---------------------------------------------------------------------------
//		• Data channel
//		• 資料通道
// ---------------------------------------------------------------------------

bool EmUsbHostSZ::FindSyncEndpoints() {
    if (data.size() < kConnectionInfoHeaderSize) return false;

    const int portCount = data[0];
    const bool endpointNumbersDiffer = data[1] != 0;

    for (int i = 0; i < portCount; i++) {
        const size_t offset = kConnectionInfoHeaderSize + i * kConnectionInfoPortSize;
        if (offset + kConnectionInfoPortSize > data.size()) break;

        // The creator code of the application that uses the port, in little endian: 'sync'.
        // 使用此連接埠之程式的 creator 代碼，以 little endian 表示：'sync'。
        if (memcmp(&data[offset], "cnys", 4) != 0) continue;

        const uint8 port = data[offset + 4];
        const uint8 endpoints = data[offset + 5];

        inEndpoint = endpointNumbersDiffer ? endpoints >> 4 : port;
        outEndpoint = endpointNumbersDiffer ? endpoints & 0x0F : port;
        outPacketSize = MaxPacketSize(outEndpoint);

        return outPacketSize > 0 && MaxPacketSize(0x80 | inEndpoint) > 0;
    }

    return false;
}

// Returns 0 if there is no such endpoint. Bit 7 of the address is set for IN endpoints.
// 若沒有該端點則回傳 0。IN 端點的位址，其位元 7 為 1。
uint32 EmUsbHostSZ::MaxPacketSize(uint8 endpointAddress) const {
    for (size_t i = 0; i + 1 < configurationDescriptor.size();) {
        const size_t length = configurationDescriptor[i];
        if (length < 2 || i + length > configurationDescriptor.size()) break;

        if (configurationDescriptor[i + 1] == kDescriptorEndpoint && length >= 7 &&
            configurationDescriptor[i + 2] == endpointAddress)
            return Get16(configurationDescriptor, i + 4);

        i += length;
    }

    return 0;
}

void EmUsbHostSZ::TransferData() {
    EmUsbPipe& pipe = EmUsbPipe::Instance();

    // Don't ask the device for data before somebody wants it. It waits and eventually gives up.
    // 沒有程式要接收資料時，不向裝置讀取。裝置會等待，最後自行放棄。
    if (!pipe.IsOpen()) {
        if (!pipeWasOpen) return;

        LOGI("USB: sync program disconnected");
        Enter(State::closing);
        BeginControl(kVendorIn, kPalmCloseNotification, 0, inEndpoint | 0x80, 0);
        return;
    }

    if (!pipeWasOpen) LOGI("USB: sync program connected");
    pipeWasOpen = true;

    // Take turns, so that neither direction can block the other.
    // 兩個方向輪流傳輸，避免互相阻塞。
    isInTurn = !isInTurn;

    if (isInTurn) {
        if (pipe.CanReceive() && device.In(inEndpoint, data) == EmUsbDeviceSZ::Reply::ack)
            pipe.Received(data);
        return;
    }

    if (outPacket.empty()) pipe.TakeForDevice(outPacket, outPacketSize);
    if (outPacket.empty()) return;

    // Otherwise, try the same packet again later.
    // 若未被接受，稍後重試同一封包。
    if (device.Out(outEndpoint, outPacket.data(), outPacket.size()) == EmUsbDeviceSZ::Reply::ack)
        outPacket.clear();
}

void EmUsbHostSZ::LogDescriptors() const {
    LOGI("USB: configured %04x:%04x \"%s\" \"%s\"", Get16(deviceDescriptor, 8),
         Get16(deviceDescriptor, 10), manufacturer.c_str(), product.c_str());

    for (size_t i = 0; i + 1 < configurationDescriptor.size();) {
        const size_t length = configurationDescriptor[i];
        if (length < 2 || i + length > configurationDescriptor.size()) break;

        const uint8* descriptor = &configurationDescriptor[i];

        if (descriptor[1] == kDescriptorInterface && length >= 9)
            LOGI("USB:   interface %d, class %02x, %d endpoints", descriptor[2], descriptor[5],
                 descriptor[4]);
        else if (descriptor[1] == kDescriptorEndpoint && length >= 7)
            LOGI("USB:   endpoint %d %s, type %d, %d bytes", descriptor[2] & 0x0F,
                 (descriptor[2] & 0x80) ? "in" : "out", descriptor[3] & 3,
                 descriptor[4] | (descriptor[5] << 8));

        i += length;
    }
}
