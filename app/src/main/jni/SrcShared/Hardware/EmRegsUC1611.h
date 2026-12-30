/*
 * Copyright (c) 2026 Denir Li (developed with AI assistance)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef EmRegsUC1611_h
#define EmRegsUC1611_h

#include "EmRegs.h"

class EmScreenUpdateInfo;

// LCD controller of the Fossil Wrist PDA (compatible with the UltraChip UC1611). It has its own
// display memory. Even addresses take commands, odd addresses take data. Only the commands that
// affect the picture are implemented. The panel is 160x160 with 16 shades, two pixels per byte.
// Fossil Wrist PDA 的 LCD 控制器（與 UltraChip UC1611 相容），內部有自己的顯示記憶體。偶數位址
// 接收命令，奇數位址接收資料；這裡只實作會影響畫面的命令。面板為 160x160、16 階灰階，每個位元
// 組存放兩個像素。
class EmRegsUC1611 : public EmRegs {
   public:
    // baseAddress is the start of the chip select that the controller is wired to
    // (0x04000000 on the Fossil).
    // baseAddress 是控制器所接晶片選擇的起始位址（Fossil 為 0x04000000）。
    explicit EmRegsUC1611(emuptr baseAddress);

    void Reset(Bool hardwareReset) override;
    void Save(SessionFile&) override;
    void Load(SessionFile&) override;

    uint32 GetLong(emuptr address) override;
    uint32 GetWord(emuptr address) override;
    uint32 GetByte(emuptr address) override;
    void SetLong(emuptr address, uint32 value) override;
    void SetWord(emuptr address, uint32 value) override;
    void SetByte(emuptr address, uint32 value) override;
    int ValidAddress(emuptr address, uint32 size) override;

    void SetSubBankHandlers() override;
    uint8* GetRealAddress(emuptr address) override;
    emuptr GetAddressStart() override;
    uint32 GetAddressRange() override;

    // Used by EmRegsSZFossil, which forwards the LCD queries of the emulator core to this class.
    // 供 EmRegsSZFossil 使用；模擬核心對 LCD 的查詢會由它轉交到這裡。
    bool IsDisplayOn() const;
    void GetLCDBeginEnd(emuptr& begin, emuptr& end);
    void GetLCDScanlines(EmScreenUpdateInfo& info);

   private:
    // ResetController restores the power-on state. Command and Data handle one byte written by the
    // guest. MarkAllDirty forces a full redraw.
    // ResetController 還原為通電後的狀態；Command 與 Data 各處理模擬端寫入的一個位元組；
    // MarkAllDirty 強制重繪整個畫面。
    void ResetController();
    void Command(uint8 value);
    void Data(uint8 value);
    void MarkAllDirty();

   private:
    static constexpr uint32 WIDTH = 160;
    static constexpr uint32 HEIGHT = 160;
    static constexpr uint32 BYTES_PER_LINE = WIDTH / 2;

    const emuptr baseAddress;

    // The picture, two pixels per byte, followed by the write position. Writing data advances
    // column, then row.
    // 畫面內容（每位元組兩個像素），以及目前的寫入位置。寫入資料時先遞增 column，再遞增 row。
    uint8 displayRam[BYTES_PER_LINE * HEIGHT]{};
    uint8 row{0};
    uint8 column{0};
    // True if the last command takes an argument, which is the next byte written to the
    // command address.
    // 若上一個命令需要參數則為 true，參數就是下一個寫到命令位址的位元組。
    bool argumentPending{false};
    // Picture modes of the controller: on/off, all pixels dark regardless of the memory, inverted.
    // 控制器的顯示模式：開關、不論記憶體內容一律全黑、反白。
    bool displayOn{false};
    bool allPixelsOn{false};
    bool inverse{false};
};

#endif  // EmRegsUC1611_h
