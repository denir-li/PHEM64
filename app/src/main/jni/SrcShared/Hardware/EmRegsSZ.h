/* -*- mode: C++; tab-width: 4 -*- */
/* ===================================================================== *\
        Copyright (c) 2000-2001 Palm, Inc. or its subsidiaries.
        All rights reserved.

        This file is part of the Palm OS Emulator.

        This program is free software; you can redistribute it and/or modify
        it under the terms of the GNU General Public License as published by
        the Free Software Foundation; either version 2 of the License, or
        (at your option) any later version.
\* ===================================================================== */

#ifndef _EM_REGS_SZ_H_
#define _EM_REGS_SZ_H_

#include "EmHAL.h"   // EmHALHandler
#include "EmRegs.h"  // EmRegs
#include "EmRegsESRAM.h"
#include "EmStructs.h"         // RGBList
#include "EmUARTDragonball.h"  // EmUARTDragonball::State
#include "EmUsbDeviceSZ.h"
#include "EmUsbHostSZ.h"

class EmScreenUpdateInfo;
class EmSPISlave;

// Emulates the registers of the Motorola 68SZ328 (DragonBall Super VZ). Ported from CloudpilotEmu;
// the original POSE 3.5 only had a stub. As an EmRegs it receives guest accesses to the register
// block, and as an EmHALHandler it answers questions from the emulator core (interrupts, clock
// rate, LCD, memory layout). Devices derive from it and supply the board-specific parts.
// 模擬 Motorola 68SZ328（DragonBall Super VZ）的暫存器，移植自 CloudpilotEmu；原始 POSE 3.5 只有空
// 殼。它以 EmRegs 的身分接收模擬端對暫存器區的存取，以 EmHALHandler 的身分回應模擬核心的查詢（中斷、
// 時脈、LCD、記憶體配置）。各機種由此衍生，並補上電路板相關的部分。
class EmRegsSZ : public EmRegs, public EmHALHandler {
   public:
    static constexpr uint32 ESRAM_REGION_SIZE = 104 * 1024;

   public:
    EmRegsSZ(void);
    virtual ~EmRegsSZ(void);

    // EmRegs overrides
    virtual void Initialize(void);
    virtual void Reset(Bool hardwareReset);
    virtual void Dispose(void);

    EmRegsESRAM* GetESRAM();

    virtual void Save(SessionFile&);
    virtual void Load(SessionFile&);

    virtual void SetSubBankHandlers(void);
    virtual uint8* GetRealAddress(emuptr address);
    virtual emuptr GetAddressStart(void);
    virtual uint32 GetAddressRange(void);

    // EmHALHandler overrides
    // Cycle runs after every instruction and must be cheap. CycleSlowly runs much less often and
    // handles buttons, serial ports and the clock.
    // Cycle 在每個指令之後執行，必須非常快。CycleSlowly 的頻率低得多，負責按鍵、序列埠與時鐘。
    virtual void Cycle(Bool sleeping, int cycles);
    virtual void CycleSlowly(Bool sleeping);

    virtual void ButtonEvent(SkinElementType, Bool buttonIsDown);
    virtual void HotSyncEvent(Bool buttonIsDown);
    virtual void TurnSoundOff(void);
    virtual void ResetTimer(void);
    virtual void ResetRTC(void);

    virtual int32 GetInterruptLevel(void);
    virtual int32 GetInterruptBase(void);

    // To be implemented by devices, as they differ in how the LCD is connected.
    // 各機種連接 LCD 的方式不同，由衍生類別實作。
    virtual Bool GetLCDScreenOn(void) = 0;
    virtual Bool GetLCDBacklightOn(void) = 0;
    virtual Bool GetLCDHasFrame(void);
    virtual void GetLCDBeginEnd(emuptr&, emuptr&) = 0;
    virtual void GetLCDScanlines(EmScreenUpdateInfo& info) = 0;

    virtual int32 GetDynamicHeapSize(void);
    virtual int32 GetROMSize(void);
    virtual emuptr GetROMBaseAddress(void);
    virtual Bool ChipSelectsConfigured(void);
    virtual int32 GetSystemClockFrequency(void);
    virtual Bool GetCanStop(void);
    virtual Bool GetAsleep(void);

    // Interface of the cycle-accurate timers from pose64. They tell the CPU how far it may advance
    // while it is stopped.
    // 來自 pose64 的週期精確計時器介面，用來告訴 CPU 在停止狀態下最多可以前進多少週期。
    virtual void SetAccurateTimers(bool accurate);
    virtual int GetSleepCyclesPerTick(void);
    virtual int32 GetCyclesUntilNextInterrupt(void);

    virtual uint8 GetPortInputValue(int);
    virtual uint8 GetPortInternalValue(int);
    virtual void PortDataChanged(int, uint8, uint8);
    virtual void GetKeyInfo(int* numRows, int* numCols, uint16* keyMap, Bool* rows) = 0;

    // Whether the guest has configured the RAM yet. Until then, the OS is still setting
    // up the hardware.
    // 模擬端是否已設定好記憶體；在此之前，作業系統仍在初始化硬體。
    virtual bool EnableRAM();

    // The chip select register that controls size and protection of the RAM.
    // 控制記憶體大小與寫入保護的晶片選擇暫存器。
    virtual uint16 GetRAMSelect();

   protected:
    virtual uint8 GetKeyBits(void);

    // The port D bits for which a button event triggers an edge interrupt.
    // 按鍵事件會在哪些 port D 位元上觸發邊緣中斷。
    virtual uint8 GetKeyEdges(uint8 oldBits, uint8 newBits);
    virtual uint16 ButtonToBits(SkinElementType button);
    virtual EmSPISlave* GetSPISlave(void);

    void UpdateInterrupts(void);
    virtual void UpdatePortXInterrupts(char);
    void UpdateRTCInterrupts(void);

    void UARTStateChanged(Bool sendTxData, int uartNum);
    void UpdateUARTState(Bool refreshRxData, int uartNum);
    void UpdateUARTInterrupts(const EmUARTDragonball::State& state, int uartNum);
    void MarshalUARTState(EmUARTDragonball::State& state, int uartNum);
    void UnmarshalUARTState(const EmUARTDragonball::State& state, int uartNum);

    int GetPortFromAddress(emuptr address);
    emuptr GetAddressFromPort(int port);

    // Voltage seen by the A/D converter. Returns 0 unless a device overrides it.
    // 類比數位轉換器量到的電壓；除非機種覆寫，否則回傳 0。
    virtual uint16 GetADCValueU();

   private:
    // Handlers for registers that do more than store a value. SetSubBankHandlers installs them.
    // address is the guest address, size the number of bytes accessed.
    // 以下是「不只存放數值」的暫存器所用的處理函式，由 SetSubBankHandlers 安裝。address 為模擬端位
    // 址，size 為存取的位元組數。
    uint32 portXDataRead(emuptr address, int size);
    uint32 tmr1StatusRead(emuptr address, int size);
    uint32 tmr2StatusRead(emuptr address, int size);
    uint32 tmrRegisterRead(emuptr address, int size);
    uint32 uart1Read(emuptr address, int size);
    uint32 uart2Read(emuptr address, int size);
    uint32 rtcHourMinSecRead(emuptr address, int size);
    uint32 rtcDayRead(emuptr address, int size);
    uint32 penSampleFifoRead(emuptr address, int size);

    void portDIntReqEnWrite(emuptr address, int size, uint32 value);
    void csControl1Write(emuptr address, int size, uint32 value);
    void csASelectWrite(emuptr address, int size, uint32 value);
    void csESelectWrite(emuptr address, int size, uint32 value);
    void intMaskHiWrite(emuptr address, int size, uint32 value);
    void intMaskLoWrite(emuptr address, int size, uint32 value);
    void intStatusHiWrite(emuptr address, int size, uint32 value);
    void portXDataWrite(emuptr address, int size, uint32 value);
    void portXIntMaskWrite(emuptr address, int size, uint32 value);
    void portXIntStatusWrite(emuptr address, int size, uint32 value);
    void tmr1StatusWrite(emuptr address, int size, uint32 value);
    void tmr2StatusWrite(emuptr address, int size, uint32 value);
    void spiCont1Write(emuptr address, int size, uint32 value);
    void spiMasterControlWrite(emuptr address, int size, uint32 value);
    void tmrRegisterWrite(emuptr address, int size, uint32 value);
    void uart1Write(emuptr address, int size, uint32 value);
    void uart2Write(emuptr address, int size, uint32 value);
    void rtcControlWrite(emuptr address, int size, uint32 value);
    void rtcIntStatusWrite(emuptr address, int size, uint32 value);
    void rtcIntEnableWrite(emuptr address, int size, uint32 value);
    void pllRegisterWrite(emuptr address, int size, uint32 value);
    void clockSrcCtlWrite(emuptr address, int size, uint32 value);
    void sdramControlEWrite(emuptr address, int size, uint32 value);
    void csgRegWrite(emuptr address, int size, uint32 value);
    void lcdRegisterWrite(emuptr address, int size, uint32 value);
    void adcControlWrite(emuptr address, int size, uint32 value);

    // Apply the settings of chip select G to the embedded SRAM.
    // 將晶片選擇 G 的設定套用到內建 SRAM。
    void UpdateEsramLocation();

    // Bring both timers up to date with the elapsed cycles, raise their interrupts and work out
    // when the next one is due.
    // 依經過的週期更新兩個計時器、觸發中斷，並算出下一次中斷的時間。
    void UpdateTimers();
    // Raise the midnight interrupt.
    // 觸發跨日（午夜）中斷。
    void HandleDayRollover();
    // Clock that feeds the timers, which is not the CPU clock.
    // 驅動計時器的時脈，與 CPU 時脈不同。
    int32 GetSysClk();

    void UpdateUsb();
    void UsbStateChanged();
    uint32 usbRead(emuptr address, int size);
    void usbWrite(emuptr address, int size, uint32 value);

   protected:
    enum class Revision { rev10, rev12 };

   protected:
    Revision revision{Revision::rev10};

    // The register block as the guest sees it. Use READ_REGISTER and WRITE_REGISTER to access it.
    // 模擬端看到的暫存器區；請用 READ_REGISTER 與 WRITE_REGISTER 存取。
    HwrM68SZ328Type f68SZ328Regs;
    bool fHotSyncButtonDown;
    // The buttons that are currently pressed, as Palm OS key bits.
    // 目前按下的按鍵，以 Palm OS 的按鍵位元表示。
    uint16 fKeyBits;
    // Status bits that the guest has seen. A status bit can only be cleared after it was read.
    // 模擬端已讀過的狀態位元；狀態位元必須先被讀取才能清除。
    uint16 fLastTmr1Status;
    uint16 fLastTmr2Status;
    // Pending edge interrupts for ports D to R.
    // port D 到 R 尚未處理的邊緣中斷。
    uint8 fPortXEdge['R' - 'D' + 1];
    // Number of reads from port D since reset. After a while the OS has seen the keys that are
    // held during boot, and we can release them.
    // 重置後讀取 port D 的次數。讀取一定次數後，表示作業系統已偵測到開機時按住的按鍵，即可放開。
    uint32 fPortDDataCount;

    // Read position in the sample FIFO of the pen A/D converter.
    // 觸控筆類比數位轉換器取樣佇列（FIFO）的讀取位置。
    uint8 padcFifoReadIndex;

    // The time up to which each timer has been processed. These are fractional so that rounding
    // errors don't add up.
    // 各計時器已處理到的時間點；使用浮點數，避免捨入誤差累積。
    double tmr1LastProcessedSystemCycles;
    double tmr2LastProcessedSystemCycles;
    // The value of systemCycles at which UpdateTimers has work to do again.
    // systemCycles 到達此值時，UpdateTimers 才需要再次處理。
    uint64 nextTimerEventAfterCycle;
    // CPU cycles since the session was created. Doesn't count while the PLL is off.
    // 工作階段建立以來的 CPU 週期數；PLL 關閉時不計算。
    uint64 systemCycles;

    // The USB module and what is connected to it.
    // USB 模組，以及與其連接的主機。
    EmUsbDeviceSZ usbDevice;
    EmUsbHostSZ usbHost{usbDevice};
    // The value of systemCycles at which the host does its next step. Only used if usbActive.
    // systemCycles 到達此值時，主機執行下一步；僅在 usbActive 為 true 時有效。
    uint64 nextUsbStepAfterCycle{0};
    bool usbActive{false};

    // Both in seconds since midnight, or -1.
    // 兩者皆為自午夜起算的秒數，或 -1。
    int32 lastRtcAlarmCheck{-1};
    int32 lastRtcSeconds{-1};

    // Copy of GetAsleep(), because Cycle needs it very often.
    // GetAsleep() 的快取，因為 Cycle 會非常頻繁地用到。
    bool powerOffCached{false};

    EmUARTDragonball* fUART[2];

    // This shouldn't be a pointer, but EmBankRegs explicitly assumes that register
    // banks are heap allocated and takes ownership, so we have no choice.
    // 這裡原本不該用指標，但 EmBankRegs 預設暫存器區塊都配置在堆積（heap）上，並會接管所有
    // 權，因此別無選擇。
    EmRegsESRAM* esram;
};

#endif  // _EM_REGS_SZ_H_
