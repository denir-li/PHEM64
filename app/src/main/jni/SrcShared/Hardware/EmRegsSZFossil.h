/*
 * Copyright (c) 2026 Denir Li (developed with AI assistance)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef EmRegsSZFossil_h
#define EmRegsSZFossil_h

#include "EmRegsSZ.h"

class EmRegsUC1611;

// The 68SZ328 as it is wired up in the Fossil Wrist PDA. EmRegsSZ emulates the chip; this class
// adds what is specific to the watch: the external LCD controller, static RAM, buttons on port D
// and battery measurement.
// Fossil Wrist PDA 上的 68SZ328。晶片本身由 EmRegsSZ 模擬，此類別補上手錶特有的部分：外接 LCD 控制
// 器、靜態記憶體、接在 port D 的按鍵，以及電池量測。
class EmRegsSZFossil : public EmRegsSZ {
   public:
    // lcd must outlive this object. EmBankRegs owns both.
    // lcd 的存活期間必須涵蓋此物件；兩者都由 EmBankRegs 管理。
    explicit EmRegsSZFossil(EmRegsUC1611& lcd);

    // The LCD controller of the 68SZ328 is not used. These forward to the UC1611.
    // 68SZ328 內建的 LCD 控制器並未使用，以下函式都轉交給 UC1611。
    Bool GetLCDScreenOn() override;
    Bool GetLCDBacklightOn() override;
    Bool GetLCDHasFrame() override;
    void GetLCDBeginEnd(emuptr&, emuptr&) override;
    void GetLCDScanlines(EmScreenUpdateInfo& info) override;

    void CycleSlowly(Bool sleeping) override;

    // RAM configuration: 8 MB of static RAM instead of SDRAM.
    // 記憶體配置：使用 8 MB 靜態記憶體，而非 SDRAM。
    bool EnableRAM() override;
    uint16 GetRAMSelect() override;

    // Button wiring
    // 按鍵接線
    void GetKeyInfo(int* numRows, int* numCols, uint16* keyMap, Bool* rows) override;
    uint16 ButtonToBits(SkinElementType button) override;

   protected:
    uint8 GetKeyEdges(uint8 oldBits, uint8 newBits) override;
    // Result of the A/D converter, used for the battery level.
    // 類比數位轉換器的結果，用於判斷電池電量。
    uint16 GetADCValueU() override;

   private:
    EmRegsUC1611& lcd;
    // The last minute for which an interrupt was raised; -1 for none.
    // 上一次觸發中斷的分鐘數；-1 表示尚未觸發過。
    int32 lastMinute{-1};
};

#endif  // EmRegsSZFossil_h
