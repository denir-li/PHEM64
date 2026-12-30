/*
 * Copyright (c) 2026 Denir Li (developed with AI assistance)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "EmCommon.h"
#include "EmRegsSZFossil.h"

#include "EmRegsSZPrv.h"
#include "EmRegsUC1611.h"
#include "Miscellaneous.h"  // GetHostTime

namespace {
    // The buttons are mapped to the bits that the OS uses for the hard buttons.
    // 將手錶按鍵對應到作業系統的應用程式硬體鍵位元。
    constexpr uint16 KEY_BACK = keyBitHard1;
    constexpr uint16 KEY_ROCKER_UP = keyBitHard2;
    constexpr uint16 KEY_ROCKER_DOWN = keyBitHard3;
    constexpr uint16 KEY_ROCKER_PUSH = keyBitHard4;

    // Each button has its own pin on port D. Bit 4 is the pen, and bit 6 is not used.
    // 每個按鍵在 port D 上都有獨立的接腳。位元 4 為觸控筆，位元 6 未使用。
    constexpr uint16 KEY_MAP[8] = {
        keyBitPageUp,   KEY_ROCKER_UP, KEY_ROCKER_DOWN, keyBitPageDown, 0, KEY_BACK, 0,
        KEY_ROCKER_PUSH};

    // Output pins on port G. The OS sets a "measure" pin to select what the A/D converter
    // is connected to.
    // port G 的輸出接腳。作業系統設定「量測」接腳，選擇類比數位轉換器要量測的對象。
    constexpr uint8 PORT_G_MEASURE_BATTERY = 0x04;
    constexpr uint8 PORT_G_BACKLIGHT = 0x10;
    constexpr uint8 PORT_G_MEASURE_REFERENCE = 0x20;

    // The battery is measured relative to a reference voltage and to ground (0). These values
    // correspond to a full battery.
    // 電池電壓是相對於參考電壓與接地（0）量測的，這兩個值代表電量全滿。
    constexpr uint16 ADC_REFERENCE = 20000;
    constexpr uint16 ADC_BATTERY_FULL = 18555;
}  // namespace

// Revision 1.2 of the chip fixes an erratum in the size of the unprotected RAM; see
// EmRegsSZ::GetDynamicHeapSize.
// 晶片 1.2 版修正了未保護記憶體大小的勘誤，詳見 EmRegsSZ::GetDynamicHeapSize。
EmRegsSZFossil::EmRegsSZFossil(EmRegsUC1611& lcd) : lcd(lcd) { revision = Revision::rev12; }

Bool EmRegsSZFossil::GetLCDScreenOn() { return lcd.IsDisplayOn(); }

Bool EmRegsSZFossil::GetLCDBacklightOn() {
    return (READ_REGISTER(portGData) & PORT_G_BACKLIGHT) != 0;
}

// No border around the picture.
// 畫面周圍沒有邊框。
Bool EmRegsSZFossil::GetLCDHasFrame() { return false; }

void EmRegsSZFossil::GetLCDBeginEnd(emuptr& begin, emuptr& end) { lcd.GetLCDBeginEnd(begin, end); }

void EmRegsSZFossil::GetLCDScanlines(EmScreenUpdateInfo& info) { lcd.GetLCDScanlines(info); }

// The minute interrupt wakes the watch in order to update the time on the display.
// 每分鐘的中斷會喚醒手錶，以更新畫面上的時間。
void EmRegsSZFossil::CycleSlowly(Bool sleeping) {
    EmRegsSZ::CycleSlowly(sleeping);

    if ((READ_REGISTER(rtcIntEnable) & hwrSZ328RTCIntEnableMinute) == 0) return;

    // The host clock drives the watch, so watch for the minute to change there.
    // 手錶時間以主機時鐘為準，因此在此檢查主機的分鐘是否改變。
    int32 hour, minute, second;
    ::GetHostTime(&hour, &minute, &second);

    if (minute == lastMinute) return;
    lastMinute = minute;

    WRITE_REGISTER(rtcIntStatus, READ_REGISTER(rtcIntStatus) | hwrSZ328RTCIntStatusMinute);
    UpdateRTCInterrupts();
}

// There are 8MB of static RAM on chip select B instead of SDRAM on chip select E.
// 8 MB 靜態記憶體接在晶片選擇 B，而非晶片選擇 E 的 SDRAM。
bool EmRegsSZFossil::EnableRAM() { return ChipSelectsConfigured(); }

uint16 EmRegsSZFossil::GetRAMSelect() { return READ_REGISTER(csBSelect); }

// Describe the buttons as a matrix with a single row that is always selected.
// 將按鍵描述成只有一列、且永遠被選取的矩陣。
void EmRegsSZFossil::GetKeyInfo(int* numRows, int* numCols, uint16* keyMap, Bool* rows) {
    *numRows = 1;
    *numCols = 8;

    memcpy(keyMap, KEY_MAP, sizeof(KEY_MAP));

    rows[0] = true;
}

// The four application buttons stand for back, rocker up, rocker down and rocker push.
// 四個應用程式鍵依序代表返回、搖桿上、搖桿下、搖桿按下；電源鍵也對應到搖桿按下。
uint16 EmRegsSZFossil::ButtonToBits(SkinElementType button) {
    return button == kElement_PowerButton ? KEY_ROCKER_PUSH : EmRegsSZ::ButtonToBits(button);
}

// The buttons pull their pins low, and the interrupts are triggered by the falling edge.
// 按下按鍵會將接腳拉低，並由下降邊緣觸發中斷。
uint8 EmRegsSZFossil::GetKeyEdges(uint8 oldBits, uint8 newBits) { return oldBits & ~newBits; }

// Return a voltage for whatever is currently selected on port G. Neither pin set means ground.
// 依 port G 目前選擇的對象回傳電壓值；兩支接腳都未設定時代表接地。
uint16 EmRegsSZFossil::GetADCValueU() {
    const uint8 portG = READ_REGISTER(portGData);

    if (portG & PORT_G_MEASURE_BATTERY) return ADC_BATTERY_FULL;
    if (portG & PORT_G_MEASURE_REFERENCE) return ADC_REFERENCE;

    return 0;
}
