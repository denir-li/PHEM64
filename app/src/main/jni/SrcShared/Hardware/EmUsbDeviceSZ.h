/*
 * Copyright (c) 2026 Denir Li (developed with AI assistance)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef EmUsbDeviceSZ_h
#define EmUsbDeviceSZ_h

#include <string.h>

#include <vector>

#include "EmCommon.h"

class EmStream;

// The USB device module of the 68SZ328 (chapter 21 of the MC68SZ328 reference manual): registers,
// FIFOs and interrupt flags. The guest is on one side (Read and Write), a USB host on the other
// (BusReset, Setup, Out and In).
// 68SZ328 的 USB 裝置模組（參考手冊第 21 章）：暫存器、FIFO 與中斷旗標。一側是模擬端程式（Read 與
// Write），另一側是 USB 主機（BusReset、Setup、Out 與 In）。
class EmUsbDeviceSZ {
   public:
    // How the device answers a transaction. A NAK means "not ready, try again".
    // 裝置對一次交易的回應；nak 表示尚未就緒，請稍後重試。
    enum class Reply : uint8 { ack, nak, stall };

    static constexpr int kEndpointCount = 5;

    // The registers are at 0xFFFE0400 to 0xFFFE051B.
    // 暫存器位於 0xFFFE0400 至 0xFFFE051B。
    static constexpr uint32 kFirstRegister = 0x400;
    static constexpr uint32 kEndOfRegisters = 0x51C;

    EmUsbDeviceSZ() { Reset(); }

    void Reset();

    void Save(EmStream&) const;
    void Load(EmStream&);

    // Guest side. offset is relative to 0xFFFE0000. All registers can be accessed in any size.
    // 模擬端程式使用。offset 為相對於 0xFFFE0000 的位移；所有暫存器都可用任意大小存取。
    uint32 Read(uint32 offset, int size);
    void Write(uint32 offset, int size, uint32 value);

    // Whether the module requests an interrupt.
    // 此模組是否正在要求中斷。
    bool IsInterruptAsserted() const { return InterruptSources() != 0; }

    // Host side. The device shows up on the bus once the guest has set it up and enabled it.
    // 主機端使用。模擬端程式完成設定並啟用後，裝置才會出現在匯流排上。
    bool IsAttached() const;
    // Begin or end reset signalling.
    // 開始或結束匯流排重置訊號。
    void BusReset(bool active);
    void StartOfFrame(uint16 frame);
    Reply Setup(const uint8 (&packet)[8]);
    Reply Out(int endpoint, const uint8* data, uint32 size);
    Reply In(int endpoint, std::vector<uint8>& data);

   private:
    static constexpr uint32 kFifoCapacity = 128;
    // The size of one endpoint buffer, which describes an endpoint.
    // 一筆端點設定（endpoint buffer）的大小。
    static constexpr uint32 kEndpointBufferSize = 5;

    struct Endpoint {
        uint32 control;
        uint32 interruptStatus;
        uint32 interruptMask;
        uint32 fifoErrors;
        uint32 fifoControl;
        uint32 lastReadFrame;
        uint32 lastWriteFrame;
        uint32 alarm;

        // Set by the guest, cleared once the host has seen it.
        // 由模擬端程式設定，主機取得該回應後清除。
        bool stall;
        bool zeroLengthPacket;
        // The packet at the front of the FIFO is on its way to the host.
        // FIFO 最前端的封包正在傳送給主機。
        bool sending;

        // The FIFO, a ring buffer. Each byte has a flag that says whether it ends a packet.
        // FIFO 環狀緩衝區；每個位元組另有旗標，標示是否為封包的最後一個位元組。
        uint8 fifo[kFifoCapacity];
        uint8 endOfFrame[kFifoCapacity];
        uint32 readIndex;
        uint32 count;
        // Which bytes of the last read ended a packet, as in the FRAME bits.
        // 最近一次讀取中，哪些位元組為封包結尾；格式與 FRAME 位元相同。
        uint32 lastReadFrameBits;
    };

    // Who handles the current control request.
    // 目前的控制要求由誰處理。
    enum class Control : uint8 { idle, module, guest };

    static uint32 FifoSize(int endpoint);

    uint32 ReadRegister(uint32 offset) const;
    void WriteRegister(uint32 offset, uint32 value, uint32 mask);
    uint32 ReadEndpointRegister(int endpoint, uint32 offset) const;
    void WriteEndpointRegister(int endpoint, uint32 offset, uint32 value, uint32 mask);
    uint32 ReadFifo(int endpoint, int size);
    void WriteFifo(int endpoint, int size, uint32 value);

    uint32 InterruptSources() const;

    void Push(int endpoint, uint8 value, bool endOfFrame);
    uint8 Pop(int endpoint, bool& endOfFrame);
    void Flush(int endpoint);
    // Get the next packet for the host. Returns false if there is none, or if it is not done yet.
    // 取得要傳給主機的下一個封包；若沒有封包或尚未傳送完成則回傳 false。
    bool SendPacket(int endpoint, std::vector<uint8>& data);
    void PushFrame(int endpoint, const uint8* data, uint32 size);

    // Fields of the endpoint buffers.
    // 端點設定中的欄位。
    uint32 MaxPacketSize(int endpoint) const;
    bool IsInEndpoint(int endpoint) const;
    bool HasConfiguration(uint32 configuration) const;

    // Handle the standard requests that never reach the guest. Returns false if the guest has to
    // handle the request.
    // 處理不會送到模擬端程式的標準要求；若須由模擬端程式處理則回傳 false。
    bool HandleStandardRequest(const uint8 (&packet)[8]);

    Reply ControlIn(std::vector<uint8>& data);
    Reply ControlOut(const uint8* data, uint32 size);
    Reply ControlStatus();

    uint32 frameMatch;
    uint32 frameNumber;
    uint32 status;
    uint32 control;
    uint32 generalStatus;
    uint32 generalMask;
    uint32 enable;

    uint8 endpointBuffers[kEndpointCount * kEndpointBufferSize];
    uint32 endpointBufferBytes;

    Endpoint endpoints[kEndpointCount];

    Control controlOwner;
    bool controlIsIn;
    bool controlStalled;
    uint32 controlLength;
    uint32 controlTransferred;
    std::vector<uint8> moduleReply;
};

#endif  // EmUsbDeviceSZ_h
