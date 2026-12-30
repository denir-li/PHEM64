/*
 * Copyright (c) 2026 Denir Li (developed with AI assistance)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef EmUsbHostSZ_h
#define EmUsbHostSZ_h

#include <string>
#include <vector>

#include "EmCommon.h"
#include "EmUsbDeviceSZ.h"

class EmStream;

// The computer at the other end of the USB cable. Whenever the guest enables its USB module, this
// resets the bus, reads the descriptors and selects the first configuration, like the USB stack of
// a real computer does. It then does what the driver for a Palm OS device does: ask which endpoints
// are for syncing, and move data between these and EmUsbPipe.
// USB 傳輸線另一端的電腦。每當模擬端程式啟用 USB 模組，此類別就會像真實電腦的 USB 堆疊一樣，重置匯流
// 排、讀取描述子，並選擇第一組組態。接著執行 Palm OS 裝置驅動程式的工作：查詢哪些端點用於同步，並在這
// 些端點與 EmUsbPipe 之間傳遞資料。
class EmUsbHostSZ {
   public:
    // The bus advances in steps, each of which has room for one transaction. The time it takes to
    // send 64 bytes at full speed is close to that.
    // 匯流排以固定步驟推進，每一步最多進行一次交易，約等於全速模式下傳送 64 位元組所需的時間。
    static constexpr int kStepsPerSecond = 20000;

    explicit EmUsbHostSZ(EmUsbDeviceSZ& device);
    ~EmUsbHostSZ();

    // Unplug the cable.
    // 拔除傳輸線。
    void Reset();

    // Only whether the device was in use is saved. The device must be loaded before this.
    // 只儲存裝置是否使用中。必須先載入裝置，才能載入此物件。
    void Save(EmStream&) const;
    void Load(EmStream&);

    void Step();

    // True if Step has nothing to do until the guest enables the device.
    // 若在模擬端程式啟用裝置之前，Step 都無事可做，則為 true。
    bool IsIdle() const { return state == State::detached; }

   private:
    enum class State : uint8 {
        // No device
        // 沒有裝置
        detached,
        // Wait for the connection to become stable
        // 等待連線穩定
        debounce,
        // Reset signalling
        // 發出重置訊號
        reset,
        // Give the device time to recover from the reset
        // 重置後等待裝置恢復
        recovery,
        // Run the control transfers that make up the enumeration
        // 進行列舉所需的各個控制傳輸
        enumerate,
        // The device can sync
        // 裝置可進行同步
        ready,
        // Tell the device that the sync program is gone
        // 通知裝置同步程式已離線
        closing,
        // The sync program is gone. Until the device is enabled again, discard what it sends.
        // 同步程式已離線；重新啟用裝置之前，捨棄其送出的資料。
        closed,
        // Enumeration failed. Nothing more happens until the device is enabled again.
        // 列舉失敗；重新啟用裝置之前不再動作。
        failed
    };

    // The steps of the enumeration, in order.
    // 列舉的各個步驟，依序執行。
    enum class Request : uint8 {
        deviceDescriptorStart,
        setAddress,
        deviceDescriptor,
        configurationDescriptorStart,
        configurationDescriptor,
        languages,
        manufacturer,
        product,
        setConfiguration,
        connectionInfo
    };

    enum class Stage : uint8 { setup, dataIn, status };

    enum class Result : uint8 { busy, done, stalled, timeout };

    void Enter(State newState);

    void BeginControl(uint8 requestType, uint8 request, uint16 value, uint16 index, uint16 length);
    Result StepControl();

    void BeginRequest(Request request);
    void FinishRequest(Result result);
    void Fail(const char* reason);

    // Find the endpoints for syncing in the reply to GetExtConnectionInfo.
    // 從 GetExtConnectionInfo 的回應中找出用於同步的端點。
    bool FindSyncEndpoints();
    uint32 MaxPacketSize(uint8 endpointAddress) const;

    void TransferData();

    void LogDescriptors() const;

    EmUsbDeviceSZ& device;

    State state{State::detached};
    int stepsInState{0};
    uint32 steps{0};
    bool wasReset{false};

    // The control transfer in progress
    // 進行中的控制傳輸
    uint8 setup[8];
    Stage stage{Stage::setup};
    int stepsInTransfer{0};
    std::vector<uint8> data;
    uint8 maxPacketSize{8};

    // What we learned about the device
    // 目前得知的裝置資訊
    Request request{Request::deviceDescriptorStart};
    std::vector<uint8> deviceDescriptor;
    std::vector<uint8> configurationDescriptor;
    uint16 language{0};
    std::string manufacturer;
    std::string product;

    // The data channel
    // 資料通道
    int inEndpoint{0};
    int outEndpoint{0};
    uint32 outPacketSize{0};
    bool pipeWasOpen{false};
    bool isInTurn{false};
    // The packet that the device has not accepted yet
    // 裝置尚未接受的封包
    std::vector<uint8> outPacket;
};

#endif  // EmUsbHostSZ_h
