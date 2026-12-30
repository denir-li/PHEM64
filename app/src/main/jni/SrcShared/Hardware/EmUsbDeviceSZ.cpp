/*
 * Copyright (c) 2026 Denir Li (developed with AI assistance)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "EmCommon.h"
#include "EmUsbDeviceSZ.h"

#include <algorithm>

#include "EmStream.h"

namespace {
    // Register offsets
    // 暫存器位移
    constexpr uint32 kRegFrame = 0x400;
    constexpr uint32 kRegSpec = 0x404;
    constexpr uint32 kRegStatus = 0x408;
    constexpr uint32 kRegControl = 0x40C;
    constexpr uint32 kRegConfigStatus = 0x410;
    constexpr uint32 kRegDescriptorData = 0x414;
    constexpr uint32 kRegGeneralStatus = 0x418;
    constexpr uint32 kRegGeneralMask = 0x41C;
    constexpr uint32 kRegEnable = 0x424;
    constexpr uint32 kRegInterruptStatus = 0x428;

    constexpr uint32 kFirstEndpointRegister = 0x430;
    constexpr uint32 kEndpointStride = 0x30;

    // Offsets within the registers of an endpoint
    // 各端點暫存器區內的位移
    constexpr uint32 kEpControl = 0x00;
    constexpr uint32 kEpInterruptStatus = 0x04;
    constexpr uint32 kEpInterruptMask = 0x08;
    constexpr uint32 kEpFifoData = 0x0C;
    constexpr uint32 kEpFifoStatus = 0x10;
    constexpr uint32 kEpFifoControl = 0x14;
    constexpr uint32 kEpLastReadFrame = 0x18;
    constexpr uint32 kEpLastWriteFrame = 0x1C;
    constexpr uint32 kEpAlarm = 0x20;
    constexpr uint32 kEpReadPointer = 0x24;
    constexpr uint32 kEpWritePointer = 0x28;

    constexpr uint32 kSpecValue = 0x1010;

    // USB_FRAME
    constexpr uint32 kFrameMask = 0x7FF;
    constexpr uint32 kFrameMatchMask = kFrameMask << 16;

    // USB_STAT
    constexpr uint32 kStatusReset = 1 << 8;
    constexpr uint32 kStatusConfigShift = 5;
    constexpr uint32 kStatusConfigMask = 3 << 5;
    constexpr uint32 kStatusInterfaceShift = 3;
    constexpr uint32 kStatusInterfaceMask = 3 << 3;
    constexpr uint32 kStatusAltSettingMask = 7;

    // USB_CTRL
    constexpr uint32 kControlCommandOver = 1 << 6;
    constexpr uint32 kControlCommandError = 1 << 5;
    constexpr uint32 kControlEnable = 1 << 3;
    constexpr uint32 kControlModuleReset = 1 << 2;
    constexpr uint32 kControlResume = 1 << 0;
    constexpr uint32 kControlMask = 0x7F;
    constexpr uint32 kControlResetValue = 0x10;

    // USB_CFGSTAT
    constexpr uint32 kConfigStatusBusy = 0x80000000;

    // USB_GEN_ISR and USB_MASK
    constexpr uint32 kGeneralConfigChange = 1 << 0;
    constexpr uint32 kGeneralFrameMatch = 1 << 1;
    constexpr uint32 kGeneralResetStart = 1 << 4;
    constexpr uint32 kGeneralResetStop = 1 << 5;
    constexpr uint32 kGeneralStartOfFrame = 1 << 6;
    constexpr uint32 kGeneralMissedFrame = 1 << 7;
    constexpr uint32 kGeneralAll = 0x800000FF;

    // USB_ENAB
    constexpr uint32 kEnableReset = 0x80000000;
    constexpr uint32 kEnableModule = 0x40000000;

    // USB_ISR
    constexpr uint32 kInterruptGeneral = 1 << 5;

    // USB_EPn_STATCR
    constexpr uint32 kEpControlStall = 1 << 0;
    constexpr uint32 kEpControlFlush = 1 << 1;
    constexpr uint32 kEpControlZeroLength = 1 << 2;
    constexpr uint32 kEpControlSettings = 0xF8;

    // USB_EPn_ISR
    constexpr uint32 kEpEndOfFrame = 1 << 0;
    constexpr uint32 kEpDeviceRequest = 1 << 1;
    constexpr uint32 kEpEndOfTransfer = 1 << 2;
    constexpr uint32 kEpMultipleRequests = 1 << 3;
    constexpr uint32 kEpFifoError = 1 << 6;
    constexpr uint32 kEpFifoEmpty = 1 << 7;
    constexpr uint32 kEpFifoFull = 1 << 8;
    constexpr uint32 kEpInterruptAll = 0x1FF;

    // USB_EPn_FSTAT
    constexpr uint32 kFifoFrameFirst = 1 << 27;
    constexpr uint32 kFifoFrameSecond = 1 << 26;
    constexpr uint32 kFifoError = 1 << 22;
    constexpr uint32 kFifoUnderflow = 1 << 21;
    constexpr uint32 kFifoOverflow = 1 << 20;
    constexpr uint32 kFifoErrorMask = kFifoError | kFifoUnderflow | kFifoOverflow;
    constexpr uint32 kFifoFrameReady = 1 << 19;
    constexpr uint32 kFifoIsFull = 1 << 18;
    constexpr uint32 kFifoIsEmpty = 1 << 16;

    // USB_EPn_FCTRL
    constexpr uint32 kFifoWriteFrameEnd = 1 << 29;
    constexpr uint32 kFifoControlMask = 0x3F000000;
    constexpr uint32 kFifoControlResetValue = 0x01000000;

    // Standard USB requests
    // USB 標準要求
    enum StandardRequest : uint8 {
        kGetStatus = 0,
        kClearFeature = 1,
        kSetFeature = 3,
        kSetAddress = 5,
        kGetConfiguration = 8,
        kSetConfiguration = 9,
        kGetInterface = 10,
        kSetInterface = 11
    };

    constexpr uint8 kRequestDirectionIn = 0x80;
    constexpr uint8 kRequestTypeMask = 0x60;
    constexpr uint8 kRequestRecipientMask = 0x1F;
    constexpr uint8 kRecipientEndpoint = 2;

    constexpr int32 kStateVersion = 1;
}  // namespace

// The state after USB_ENAB[RST], which is also the state at power up. The module then waits for
// the guest to download the endpoint buffers.
// USB_ENAB[RST] 之後的狀態，也是通電後的狀態。此時模組等待模擬端程式下載端點設定。
void EmUsbDeviceSZ::Reset() {
    frameMatch = 0;
    frameNumber = 0;
    status = 0;
    control = kControlResetValue;
    generalStatus = 0;
    generalMask = kGeneralAll;
    enable = 0;

    memset(endpointBuffers, 0, sizeof(endpointBuffers));
    endpointBufferBytes = 0;

    memset(endpoints, 0, sizeof(endpoints));
    for (auto& endpoint : endpoints) {
        endpoint.interruptStatus = kEpFifoEmpty;
        endpoint.interruptMask = kEpInterruptAll;
        endpoint.fifoControl = kFifoControlResetValue;
    }

    controlOwner = Control::idle;
    controlIsIn = false;
    controlStalled = false;
    controlLength = 0;
    controlTransferred = 0;
    moduleReply.clear();
}

void EmUsbDeviceSZ::Save(EmStream& s) const {
    s << kStateVersion;

    s << frameMatch << frameNumber << status << control << generalStatus << generalMask << enable;

    for (uint8 value : endpointBuffers) s << value;
    s << endpointBufferBytes;

    for (const Endpoint& ep : endpoints) {
        s << ep.control << ep.interruptStatus << ep.interruptMask << ep.fifoErrors << ep.fifoControl
          << ep.lastReadFrame << ep.lastWriteFrame << ep.alarm;
        s << ep.stall << ep.zeroLengthPacket;
        for (uint8 value : ep.fifo) s << value;
        for (uint8 value : ep.endOfFrame) s << value;
        s << ep.readIndex << ep.count << ep.lastReadFrameBits;
    }

    // A control request in flight isn't saved: the host starts over after a session is loaded.
    // 不儲存進行中的控制要求；載入工作階段後，主機會重新開始。
}

void EmUsbDeviceSZ::Load(EmStream& s) {
    Reset();

    int32 version;
    s >> version;
    if (version != kStateVersion) return;

    s >> frameMatch >> frameNumber >> status >> control >> generalStatus >> generalMask >> enable;

    for (uint8& value : endpointBuffers) s >> value;
    s >> endpointBufferBytes;
    endpointBufferBytes = std::min<uint32>(endpointBufferBytes, sizeof(endpointBuffers));

    for (int i = 0; i < kEndpointCount; i++) {
        Endpoint& ep = endpoints[i];

        s >> ep.control >> ep.interruptStatus >> ep.interruptMask >> ep.fifoErrors >>
            ep.fifoControl >> ep.lastReadFrame >> ep.lastWriteFrame >> ep.alarm;
        s >> ep.stall >> ep.zeroLengthPacket;
        for (uint8& value : ep.fifo) s >> value;
        for (uint8& value : ep.endOfFrame) s >> value;
        s >> ep.readIndex >> ep.count >> ep.lastReadFrameBits;

        // Never trust indices from a file.
        // 檔案中的索引值一律先檢查範圍。
        ep.readIndex %= FifoSize(i);
        ep.count = std::min(ep.count, FifoSize(i));
    }
}

// ---------------------------------------------------------------------------
//		• Guest side
//		• 模擬端程式
// ---------------------------------------------------------------------------

uint32 EmUsbDeviceSZ::Read(uint32 offset, int size) {
    // The guest may access parts of a register, but never more than one at once.
    // 模擬端程式可能只存取暫存器的一部分，但一次不會跨越兩個暫存器。
    if (size == 4 && (offset & 3)) return (Read(offset, 2) << 16) | Read(offset + 2, 2);

    const uint32 reg = offset & ~3;

    if (reg >= kFirstEndpointRegister) {
        const uint32 relative = reg - kFirstEndpointRegister;
        if (relative % kEndpointStride == kEpFifoData)
            return ReadFifo(relative / kEndpointStride, size);
    }

    const uint32 value = ReadRegister(reg) >> (8 * (4 - size - (offset & 3)));
    return size == 4 ? value : value & ((1U << (8 * size)) - 1);
}

void EmUsbDeviceSZ::Write(uint32 offset, int size, uint32 value) {
    if (size == 4 && (offset & 3)) {
        Write(offset, 2, value >> 16);
        Write(offset + 2, 2, value & 0xFFFF);
        return;
    }

    const uint32 reg = offset & ~3;

    if (reg >= kFirstEndpointRegister) {
        const uint32 relative = reg - kFirstEndpointRegister;
        if (relative % kEndpointStride == kEpFifoData) {
            WriteFifo(relative / kEndpointStride, size, value);
            return;
        }
    }

    const uint32 shift = 8 * (4 - size - (offset & 3));
    const uint32 mask = (size == 4 ? 0xFFFFFFFF : (1U << (8 * size)) - 1) << shift;

    WriteRegister(reg, (value << shift) & mask, mask);
}

uint32 EmUsbDeviceSZ::ReadRegister(uint32 offset) const {
    if (offset >= kFirstEndpointRegister) {
        const uint32 relative = offset - kFirstEndpointRegister;
        return ReadEndpointRegister(relative / kEndpointStride, relative % kEndpointStride);
    }

    switch (offset) {
        case kRegFrame:
            return frameMatch | frameNumber;

        case kRegSpec:
            return kSpecValue;

        case kRegStatus:
            return status;

        case kRegControl:
            return control;

        case kRegConfigStatus:
            // Set until all endpoint buffers have arrived. The other bit, BSY, says that a byte is
            // still on its way, which never takes any time here.
            // 收到所有端點設定前保持為 1。另一個位元 BSY 表示位元組仍在傳送，此處不需要時間，
            // 因此永遠為 0。
            return endpointBufferBytes < sizeof(endpointBuffers) ? kConfigStatusBusy : 0;

        case kRegGeneralStatus:
            return generalStatus;

        case kRegGeneralMask:
            return generalMask;

        case kRegEnable:
            return enable;

        case kRegInterruptStatus:
            return InterruptSources();

        default:
            return 0;
    }
}

// value has only bits from mask set. Bits that aren't in mask are not written.
// value 只包含 mask 範圍內的位元；不在 mask 內的位元不會被寫入。
void EmUsbDeviceSZ::WriteRegister(uint32 offset, uint32 value, uint32 mask) {
    if (offset >= kFirstEndpointRegister) {
        const uint32 relative = offset - kFirstEndpointRegister;
        WriteEndpointRegister(relative / kEndpointStride, relative % kEndpointStride, value, mask);
        return;
    }

    switch (offset) {
        case kRegFrame:
            frameMatch = ((frameMatch & ~mask) | value) & kFrameMatchMask;
            break;

        case kRegControl:
            control = ((control & ~mask) | value) & kControlMask;

            if (control & kControlModuleReset) {
                status = 0;
                controlOwner = Control::idle;
            }

            // There is no host to wake up, as ours never suspends the bus.
            // 虛擬主機不會讓匯流排進入暫停狀態，因此無須喚醒。
            control &= ~(kControlModuleReset | kControlResume);
            break;

        case kRegDescriptorData:
            if ((mask & 0xFF) && endpointBufferBytes < sizeof(endpointBuffers))
                endpointBuffers[endpointBufferBytes++] = value & 0xFF;
            break;

        case kRegGeneralStatus:
            generalStatus &= ~value;
            break;

        case kRegGeneralMask:
            generalMask = ((generalMask & ~mask) | value) & kGeneralAll;
            break;

        case kRegEnable:
            if (value & kEnableReset) {
                // The bit clears itself once the reset is complete, which is immediately.
                // 重置完成後此位元會自行清除；此處立即完成。
                Reset();
                break;
            }

            enable = ((enable & ~mask) | value) & kEnableModule;
            break;

        default:
            break;
    }
}

uint32 EmUsbDeviceSZ::ReadEndpointRegister(int endpoint, uint32 offset) const {
    if (endpoint >= kEndpointCount) return 0;
    const Endpoint& ep = endpoints[endpoint];

    switch (offset) {
        case kEpControl:
            return (ep.count << 16) | ep.control | (ep.zeroLengthPacket ? kEpControlZeroLength : 0);

        case kEpInterruptStatus:
            return ep.interruptStatus;

        case kEpInterruptMask:
            return ep.interruptMask;

        case kEpFifoStatus: {
            uint32 result = ep.fifoErrors | ep.lastReadFrameBits;

            if (ep.count == 0) result |= kFifoIsEmpty;
            if (ep.count == FifoSize(endpoint)) result |= kFifoIsFull;

            for (uint32 i = 0; i < ep.count; i++)
                if (ep.endOfFrame[(ep.readIndex + i) % FifoSize(endpoint)])
                    result |= kFifoFrameReady;

            return result;
        }

        case kEpFifoControl:
            return ep.fifoControl;

        case kEpLastReadFrame:
            return ep.lastReadFrame;

        case kEpLastWriteFrame:
            return ep.lastWriteFrame;

        case kEpAlarm:
            return ep.alarm;

        case kEpReadPointer:
            return ep.readIndex;

        case kEpWritePointer:
            return (ep.readIndex + ep.count) % FifoSize(endpoint);

        default:
            return 0;
    }
}

void EmUsbDeviceSZ::WriteEndpointRegister(int endpoint, uint32 offset, uint32 value, uint32 mask) {
    if (endpoint >= kEndpointCount) return;
    Endpoint& ep = endpoints[endpoint];

    switch (offset) {
        case kEpControl:
            ep.control = ((ep.control & ~mask) | value) & kEpControlSettings;

            // These are commands. Writing 0 does nothing.
            // 以下為命令位元，寫入 0 沒有作用。
            if (value & kEpControlFlush) Flush(endpoint);
            if (value & kEpControlZeroLength) ep.zeroLengthPacket = true;
            if (value & kEpControlStall) ep.stall = true;
            break;

        case kEpInterruptStatus:
            ep.interruptStatus &= ~value;
            break;

        case kEpInterruptMask:
            ep.interruptMask = ((ep.interruptMask & ~mask) | value) & kEpInterruptAll;
            break;

        case kEpFifoStatus:
            ep.fifoErrors &= ~value;
            break;

        case kEpFifoControl:
            ep.fifoControl = ((ep.fifoControl & ~mask) | value) & kFifoControlMask;
            break;

        case kEpLastReadFrame:
            ep.lastReadFrame = (ep.lastReadFrame & ~mask) | value;
            break;

        case kEpLastWriteFrame:
            ep.lastWriteFrame = (ep.lastWriteFrame & ~mask) | value;
            break;

        case kEpAlarm:
            ep.alarm = (ep.alarm & ~mask) | value;
            break;

        default:
            break;
    }
}

uint32 EmUsbDeviceSZ::ReadFifo(int endpoint, int size) {
    if (endpoint >= kEndpointCount) return 0;
    Endpoint& ep = endpoints[endpoint];

    uint32 result = 0;
    ep.lastReadFrameBits = 0;

    for (int i = 0; i < size; i++) {
        bool endOfFrame = false;
        result = (result << 8) | Pop(endpoint, endOfFrame);

        if (endOfFrame) ep.lastReadFrameBits |= (i & 1) ? kFifoFrameSecond : kFifoFrameFirst;
    }

    return result;
}

void EmUsbDeviceSZ::WriteFifo(int endpoint, int size, uint32 value) {
    if (endpoint >= kEndpointCount) return;
    Endpoint& ep = endpoints[endpoint];

    // The guest sets this bit right before it writes the last word or byte of a packet.
    // 模擬端程式會在寫入封包的最後一個字組或位元組之前設定此位元。
    const bool endsFrame = (ep.fifoControl & kFifoWriteFrameEnd) != 0;
    ep.fifoControl &= ~kFifoWriteFrameEnd;

    for (int i = size - 1; i >= 0; i--) Push(endpoint, value >> (8 * i), endsFrame && i == 0);
}

// The unmasked interrupt sources, in the format of USB_ISR.
// 未被遮罩的中斷來源，格式與 USB_ISR 相同。
uint32 EmUsbDeviceSZ::InterruptSources() const {
    uint32 result = 0;

    if (generalStatus & ~generalMask) result |= kInterruptGeneral;

    for (int i = 0; i < kEndpointCount; i++)
        if (endpoints[i].interruptStatus & ~endpoints[i].interruptMask) result |= 1 << i;

    return result;
}

// ---------------------------------------------------------------------------
//		• FIFOs
// ---------------------------------------------------------------------------

uint32 EmUsbDeviceSZ::FifoSize(int endpoint) {
    static const uint32 kSize[kEndpointCount] = {32, 16, 16, 128, 128};
    return kSize[endpoint];
}

void EmUsbDeviceSZ::Push(int endpoint, uint8 value, bool endOfFrame) {
    Endpoint& ep = endpoints[endpoint];
    const uint32 size = FifoSize(endpoint);

    if (ep.count == size) {
        ep.fifoErrors |= kFifoError | kFifoOverflow;
        ep.interruptStatus |= kEpFifoError;
        return;
    }

    const uint32 index = (ep.readIndex + ep.count++) % size;
    ep.fifo[index] = value;
    ep.endOfFrame[index] = endOfFrame;
    if (endOfFrame) ep.lastWriteFrame = index;

    if (ep.count == size) ep.interruptStatus |= kEpFifoFull;
}

uint8 EmUsbDeviceSZ::Pop(int endpoint, bool& endOfFrame) {
    Endpoint& ep = endpoints[endpoint];
    endOfFrame = false;

    if (ep.count == 0) {
        ep.fifoErrors |= kFifoError | kFifoUnderflow;
        ep.interruptStatus |= kEpFifoError;
        return 0;
    }

    const uint8 value = ep.fifo[ep.readIndex];
    endOfFrame = ep.endOfFrame[ep.readIndex] != 0;
    if (endOfFrame) ep.lastReadFrame = ep.readIndex;

    ep.readIndex = (ep.readIndex + 1) % FifoSize(endpoint);
    if (--ep.count == 0) ep.interruptStatus |= kEpFifoEmpty;

    return value;
}

void EmUsbDeviceSZ::Flush(int endpoint) {
    Endpoint& ep = endpoints[endpoint];

    ep.readIndex = ep.count = 0;
    ep.sending = false;
    ep.lastReadFrameBits = 0;
    ep.fifoErrors = 0;
    ep.interruptStatus |= kEpFifoEmpty;
}

// A packet is complete at the earliest when the host asks for the second time, so that sending takes
// time as it does on a real bus. The ROM of the Fossil Wrist PDA needs this: on an EOF interrupt it
// first writes the next packet and then clears EOF. If that packet were gone right away, its own EOF
// would be cleared as well, and the transfer would never continue.
// 封包最快要到主機第二次詢問時才算傳送完成，使傳送如同真實匯流排一樣需要時間。Fossil Wrist PDA 的 ROM
// 需要這段時間：收到 EOF 中斷時，它會先寫入下一個封包，之後才清除 EOF。若該封包立即送出，其本身的 EOF 也
// 會一併被清除，傳輸便無法繼續。
bool EmUsbDeviceSZ::SendPacket(int endpoint, std::vector<uint8>& data) {
    Endpoint& ep = endpoints[endpoint];

    const bool hasFrame =
        (ReadEndpointRegister(endpoint, kEpFifoStatus) & kFifoFrameReady) != 0;
    const bool hasEmptyPacket = ep.zeroLengthPacket && ep.count == 0;
    if (!hasFrame && !hasEmptyPacket) return false;

    ep.sending = !ep.sending;
    if (ep.sending) return false;

    data.clear();
    if (hasFrame)
        for (bool endOfFrame = false; !endOfFrame;) data.push_back(Pop(endpoint, endOfFrame));
    else
        ep.zeroLengthPacket = false;

    return true;
}

void EmUsbDeviceSZ::PushFrame(int endpoint, const uint8* data, uint32 size) {
    for (uint32 i = 0; i < size; i++) Push(endpoint, data[i], i == size - 1);
}

// ---------------------------------------------------------------------------
//		• Endpoint buffers
//		• 端點設定
// ---------------------------------------------------------------------------
// Each describes an endpoint with 40 bits, most significant byte first: endpoint (39:36),
// configuration (35:34), interface (33:32), alternate setting (31:29), type (28:27),
// direction (26), maximum packet size (25:16) and FIFO (2:0).
// 每筆以 40 個位元描述一個端點，最高位元組在前：端點編號（39:36）、組態（35:34）、介面（33:32）、
// 替代設定（31:29）、類型（28:27）、方向（26）、最大封包大小（25:16）與 FIFO 編號（2:0）。

uint32 EmUsbDeviceSZ::MaxPacketSize(int endpoint) const {
    const uint8* buffer = endpointBuffers + endpoint * kEndpointBufferSize;
    return ((buffer[1] & 3) << 8) | buffer[2];
}

bool EmUsbDeviceSZ::IsInEndpoint(int endpoint) const {
    return (endpointBuffers[endpoint * kEndpointBufferSize + 1] & 0x04) != 0;
}

bool EmUsbDeviceSZ::HasConfiguration(uint32 configuration) const {
    for (int i = 1; i < kEndpointCount; i++)
        if (uint32(endpointBuffers[i * kEndpointBufferSize] >> 2 & 3) == configuration) return true;

    return false;
}

// ---------------------------------------------------------------------------
//		• Host side
//		• 主機端
// ---------------------------------------------------------------------------

bool EmUsbDeviceSZ::IsAttached() const {
    return (enable & kEnableModule) && (control & kControlEnable) &&
           endpointBufferBytes == sizeof(endpointBuffers);
}

void EmUsbDeviceSZ::BusReset(bool active) {
    if (active) {
        // The FIFOs keep their content. The guest has to flush them.
        // FIFO 內容會保留，須由模擬端程式清除。
        status = kStatusReset;
        generalStatus |= kGeneralResetStart;

        controlOwner = Control::idle;
        controlStalled = false;
        control &= ~(kControlCommandOver | kControlCommandError);
        for (auto& ep : endpoints) ep.stall = ep.zeroLengthPacket = ep.sending = false;
    } else {
        status &= ~kStatusReset;
        generalStatus |= kGeneralResetStop;
    }
}

void EmUsbDeviceSZ::StartOfFrame(uint16 frame) {
    frameNumber = frame & kFrameMask;

    if (generalStatus & kGeneralStartOfFrame) generalStatus |= kGeneralMissedFrame;
    generalStatus |= kGeneralStartOfFrame;

    if (frameNumber == frameMatch >> 16) generalStatus |= kGeneralFrameMatch;
}

EmUsbDeviceSZ::Reply EmUsbDeviceSZ::Setup(const uint8 (&packet)[8]) {
    Endpoint& ep = endpoints[0];

    // A device can never refuse a setup packet. It also ends whatever was going on before.
    // 裝置不得拒絕設定封包；設定封包也會中止先前進行中的要求。
    ep.stall = ep.zeroLengthPacket = false;
    control &= ~(kControlCommandOver | kControlCommandError);

    controlIsIn = (packet[0] & kRequestDirectionIn) != 0;
    controlLength = packet[6] | (packet[7] << 8);
    controlTransferred = 0;
    controlStalled = false;
    moduleReply.clear();

    if (HandleStandardRequest(packet)) {
        controlOwner = Control::module;
        return Reply::ack;
    }

    controlOwner = Control::guest;

    Flush(0);
    PushFrame(0, packet, sizeof(packet));

    if (ep.interruptStatus & kEpDeviceRequest) ep.interruptStatus |= kEpMultipleRequests;
    ep.interruptStatus |= kEpDeviceRequest | kEpEndOfFrame;

    return Reply::ack;
}

// The guest gets vendor and class requests, plus GET_DESCRIPTOR, SET_DESCRIPTOR and SYNCH_FRAME.
// The module handles all other standard requests on its own.
// 廠商要求、類別要求，以及 GET_DESCRIPTOR、SET_DESCRIPTOR 與 SYNCH_FRAME 交由模擬端程式處理；其餘標準
// 要求由此模組自行處理。
bool EmUsbDeviceSZ::HandleStandardRequest(const uint8 (&packet)[8]) {
    if (packet[0] & kRequestTypeMask) return false;

    const uint32 value = packet[2] | (packet[3] << 8);
    const uint32 index = packet[4] | (packet[5] << 8);
    const uint32 configuration = (status & kStatusConfigMask) >> kStatusConfigShift;

    switch (packet[1]) {
        case kGetStatus:
            moduleReply = {0, 0};
            break;

        case kClearFeature:
            // Feature 0 of an endpoint is its halt condition.
            // 端點的特性 0 為停止（halt）狀態。
            if ((packet[0] & kRequestRecipientMask) == kRecipientEndpoint && value == 0 &&
                (index & 0x0F) < kEndpointCount)
                endpoints[index & 0x0F].stall = false;
            break;

        case kSetFeature:
        case kSetAddress:
            // There is only one device on our bus, so the address doesn't matter.
            // 匯流排上只有一個裝置，因此位址沒有影響。
            break;

        case kGetConfiguration:
            moduleReply = {uint8(configuration)};
            break;

        case kSetConfiguration:
            if (value != 0 && !HasConfiguration(value)) {
                controlStalled = true;
                break;
            }

            status = (status & kStatusReset) | (value << kStatusConfigShift);
            generalStatus |= kGeneralConfigChange;
            break;

        case kGetInterface:
            moduleReply = {uint8(status & kStatusAltSettingMask)};
            break;

        case kSetInterface:
            status = (status & ~(kStatusInterfaceMask | kStatusAltSettingMask)) |
                     ((index << kStatusInterfaceShift) & kStatusInterfaceMask) |
                     (value & kStatusAltSettingMask);
            generalStatus |= kGeneralConfigChange;
            break;

        default:
            return false;
    }

    if (moduleReply.size() > controlLength) moduleReply.resize(controlLength);
    return true;
}

// Finish a control transfer. The guest reports success or failure with CMD_OVER and CMD_ERROR. The
// ROM of the Fossil Wrist PDA instead sends a zero length packet for requests without data.
// 結束控制傳輸。模擬端程式以 CMD_OVER 與 CMD_ERROR 回報成功或失敗；對於沒有資料的要求，Fossil Wrist PDA
// 的 ROM 則改為傳送長度為零的封包。
EmUsbDeviceSZ::Reply EmUsbDeviceSZ::ControlStatus() {
    if (controlOwner == Control::guest) {
        if (control & kControlCommandOver) {
            control &= ~(kControlCommandOver | kControlCommandError);
        } else if (!controlIsIn && endpoints[0].zeroLengthPacket) {
            endpoints[0].zeroLengthPacket = false;
            endpoints[0].interruptStatus |= kEpEndOfFrame | kEpEndOfTransfer;
        } else {
            return Reply::nak;
        }
    }

    controlOwner = Control::idle;
    return Reply::ack;
}

EmUsbDeviceSZ::Reply EmUsbDeviceSZ::ControlIn(std::vector<uint8>& data) {
    Endpoint& ep = endpoints[0];

    // An IN packet is the status stage, unless the host is reading data.
    // 除非主機正在讀取資料，否則 IN 封包即為狀態階段。
    if (!controlIsIn || controlLength == 0) return ControlStatus();

    const uint32 maxPacketSize = std::max<uint32>(MaxPacketSize(0), 1);

    if (controlOwner == Control::module) {
        const uint32 size =
            std::min<uint32>(maxPacketSize, moduleReply.size() - controlTransferred);

        data.assign(moduleReply.begin() + controlTransferred,
                    moduleReply.begin() + controlTransferred + size);
        controlTransferred += size;
        return Reply::ack;
    }

    if (!SendPacket(0, data)) return Reply::nak;

    controlTransferred += data.size();
    ep.interruptStatus |= kEpEndOfFrame;
    if (data.size() < maxPacketSize || controlTransferred >= controlLength)
        ep.interruptStatus |= kEpEndOfTransfer;

    return Reply::ack;
}

EmUsbDeviceSZ::Reply EmUsbDeviceSZ::ControlOut(const uint8* data, uint32 size) {
    Endpoint& ep = endpoints[0];

    // Likewise, an OUT packet is the status stage once there is no more data to write.
    // 同理，沒有資料要寫入時，OUT 封包即為狀態階段。
    if (controlIsIn || controlTransferred >= controlLength) return ControlStatus();

    if (controlOwner == Control::module) {
        controlTransferred += size;
        return Reply::ack;
    }

    if (FifoSize(0) - ep.count < size) return Reply::nak;

    PushFrame(0, data, size);
    controlTransferred += size;

    ep.interruptStatus |= kEpEndOfFrame;
    if (size < MaxPacketSize(0) || controlTransferred >= controlLength)
        ep.interruptStatus |= kEpEndOfTransfer;

    return Reply::ack;
}

EmUsbDeviceSZ::Reply EmUsbDeviceSZ::Out(int endpoint, const uint8* data, uint32 size) {
    if (endpoint < 0 || endpoint >= kEndpointCount) return Reply::stall;
    Endpoint& ep = endpoints[endpoint];

    if (endpoint == 0) {
        // The guest has not yet dealt with the request.
        // 模擬端程式尚未處理完該要求。
        if (controlOwner == Control::guest && (ep.interruptStatus & kEpDeviceRequest))
            return Reply::nak;

        if (controlStalled || controlOwner == Control::idle || ep.stall ||
            ((control & kControlCommandOver) && (control & kControlCommandError))) {
            ep.stall = controlStalled = false;
            controlOwner = Control::idle;
            control &= ~(kControlCommandOver | kControlCommandError);
            return Reply::stall;
        }

        return ControlOut(data, size);
    }

    if ((status & kStatusConfigMask) == 0 || IsInEndpoint(endpoint)) return Reply::stall;

    if (ep.stall) {
        ep.stall = false;
        return Reply::stall;
    }

    // The guest has to acknowledge the end of a transfer before the next one can start.
    // 模擬端程式必須先確認前一次傳輸已結束，才能開始下一次傳輸。
    if (ep.interruptStatus & kEpEndOfTransfer) return Reply::nak;
    if (FifoSize(endpoint) - ep.count < size) return Reply::nak;

    PushFrame(endpoint, data, size);
    if (size > 0) ep.interruptStatus |= kEpEndOfFrame;
    if (size < MaxPacketSize(endpoint)) ep.interruptStatus |= kEpEndOfTransfer;

    return Reply::ack;
}

EmUsbDeviceSZ::Reply EmUsbDeviceSZ::In(int endpoint, std::vector<uint8>& data) {
    data.clear();

    if (endpoint < 0 || endpoint >= kEndpointCount) return Reply::stall;
    Endpoint& ep = endpoints[endpoint];

    if (endpoint == 0) {
        if (controlOwner == Control::guest && (ep.interruptStatus & kEpDeviceRequest))
            return Reply::nak;

        if (controlStalled || controlOwner == Control::idle || ep.stall ||
            ((control & kControlCommandOver) && (control & kControlCommandError))) {
            ep.stall = controlStalled = false;
            controlOwner = Control::idle;
            control &= ~(kControlCommandOver | kControlCommandError);
            return Reply::stall;
        }

        return ControlIn(data);
    }

    if ((status & kStatusConfigMask) == 0 || !IsInEndpoint(endpoint)) return Reply::stall;

    if (ep.stall) {
        ep.stall = false;
        return Reply::stall;
    }

    if (!SendPacket(endpoint, data)) return Reply::nak;

    ep.interruptStatus |= kEpEndOfFrame;
    if (data.size() < MaxPacketSize(endpoint)) ep.interruptStatus |= kEpEndOfTransfer;

    return Reply::ack;
}
