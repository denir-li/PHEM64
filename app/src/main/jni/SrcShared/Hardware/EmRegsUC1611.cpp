/*
 * Copyright (c) 2026 Denir Li (developed with AI assistance)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "EmCommon.h"
#include "EmRegsUC1611.h"

#include "ChunkFile.h"
#include "EmScreen.h"
#include "EmStreamFile.h"
#include "EmStructs.h"
#include "Miscellaneous.h"  // StWordSwapper
#include "SessionFile.h"

#include <string.h>  // memcpy

namespace {
    // Increase this if the data written by Save changes.
    // 若 Save 寫入的資料格式有變，請遞增此版本號。
    const int32 kStateVersion = 1;

    // Gray level of an unlit pixel (0 is black, 255 is white). A bit below white,
    // like the real panel.
    // 未點亮像素的灰階值（0 為黑，255 為白），刻意比純白暗一些，較接近實機面板。
    const uint8 kBrightnessBackground = 0xd2;
}  // namespace

EmRegsUC1611::EmRegsUC1611(emuptr baseAddress) : baseAddress(baseAddress) {}

// A soft reset leaves the picture alone, as the controller has no idea that the CPU was reset.
// 軟重置不會動到畫面，因為控制器並不知道 CPU 被重置了。
void EmRegsUC1611::Reset(Bool hardwareReset) {
    EmRegs::Reset(hardwareReset);

    if (hardwareReset) ResetController();
}

// Write the registers and the display memory to the session file. Load must read the same fields
// in the same order.
// 將暫存器與顯示記憶體寫入存檔。Load 必須以相同順序讀回相同欄位。
void EmRegsUC1611::Save(SessionFile& f) {
    Chunk chunk;
    EmStreamChunk s(chunk);

    s << kStateVersion;
    s << row;
    s << column;
    s << argumentPending;
    s << displayOn;
    s << allPixelsOn;
    s << inverse;
    for (uint32 i = 0; i < sizeof(displayRam); i++) s << displayRam[i];

    f.WriteUC1611State(chunk);
}

void EmRegsUC1611::Load(SessionFile& f) {
    Chunk chunk;
    if (!f.ReadUC1611State(chunk)) {
        f.SetCanReload(false);
        return;
    }

    int32 version;
    EmStreamChunk s(chunk);

    s >> version;
    s >> row;
    s >> column;
    s >> argumentPending;
    s >> displayOn;
    s >> allPixelsOn;
    s >> inverse;
    for (uint32 i = 0; i < sizeof(displayRam); i++) s >> displayRam[i];

    MarkAllDirty();
}

// The OS never reads from the controller, so reads just return 0.
// 作業系統從不讀取這個控制器，因此讀取一律回傳 0。
uint32 EmRegsUC1611::GetLong(emuptr) { return 0; }

uint32 EmRegsUC1611::GetWord(emuptr) { return 0; }

uint32 EmRegsUC1611::GetByte(emuptr) { return 0; }

// Wider writes reach the chip as a sequence of bytes, high byte first.
// 較寬的寫入會拆成一連串位元組送到晶片，高位元組在前。
void EmRegsUC1611::SetLong(emuptr address, uint32 value) {
    SetWord(address, value >> 16);
    SetWord(address + 2, value & 0xffff);
}

void EmRegsUC1611::SetWord(emuptr address, uint32 value) {
    SetByte(address, (value >> 8) & 0xff);
    SetByte(address + 1, value & 0xff);
}

// Address line A0 selects between command (0) and data (1).
// 位址線 A0 用來選擇命令（0）或資料（1）。
void EmRegsUC1611::SetByte(emuptr address, uint32 value) {
    if (address & 1)
        Data(value);
    else
        Command(value);
}

int EmRegsUC1611::ValidAddress(emuptr, uint32) { return true; }

void EmRegsUC1611::SetSubBankHandlers() {}

uint8* EmRegsUC1611::GetRealAddress(emuptr) { return displayRam; }

emuptr EmRegsUC1611::GetAddressStart() { return baseAddress; }

// 64 KB is the granularity of the memory bank table.
// 64 KB 是記憶體區塊表的最小單位。
uint32 EmRegsUC1611::GetAddressRange() { return 0x10000; }

bool EmRegsUC1611::IsDisplayOn() const { return displayOn; }

void EmRegsUC1611::ResetController() {
    row = 0;
    column = 0;
    argumentPending = false;
    displayOn = false;
    allPixelsOn = false;
    inverse = false;

    MarkAllDirty();
}

// Handle a command byte. The upper four bits select the group of commands that set the write
// position; the remaining commands are matched as a whole. Unknown commands are ignored.
// 處理一個命令位元組。設定寫入位置的命令以高四位元分組判斷，其餘命令則比對整個位元組；不認得的
// 命令會直接忽略。
void EmRegsUC1611::Command(uint8 value) {
    if (argumentPending) {
        // This byte is the argument of the previous command. None of those affect the picture.
        // 這個位元組是上一個命令的參數；這類命令都不影響畫面。
        argumentPending = false;
        return;
    }

    switch (value & 0xf0) {
        // Set column address, low and high half.
        // 設定行（column）位址的低、高四位元。
        case 0x00:
            column = (column & 0xf0) | (value & 0x0f);
            return;

        case 0x10:
            column = (column & 0x0f) | ((value & 0x0f) << 4);
            return;

        // Set row address, low and high half.
        // 設定列（row）位址的低、高四位元。
        case 0x60:
            row = (row & 0xf0) | (value & 0x0f);
            return;

        case 0x70:
            row = (row & 0x0f) | ((value & 0x0f) << 4);
            return;
    }

    switch (value) {
        case 0x30:
        case 0x31:
        case 0x32:
        case 0x33:  // advanced program control
        case 0x81:  // contrast
            argumentPending = true;
            return;

        // Show the display memory (0) or turn on all pixels (1).
        // 顯示記憶體內容（0），或點亮全部像素（1）。
        case 0xa4:
        case 0xa5:
            allPixelsOn = value & 1;
            break;

        // Normal (0) or inverted (1) picture.
        // 正常（0）或反白（1）顯示。
        case 0xa6:
        case 0xa7:
            inverse = value & 1;
            break;

        // Display enable. Bit 0 switches the display on and off; bits 1 and 2 select the gray
        // scale mode, which we ignore as the OS always uses 16 shades.
        // 顯示開關。位元 0 控制開或關；位元 1、2 選擇灰階模式，因作業系統固定使用 16 階灰
        // 階，這裡予以忽略。
        case 0xa8:
        case 0xa9:
        case 0xaa:
        case 0xab:
        case 0xac:
        case 0xad:
        case 0xae:
        case 0xaf:
            displayOn = value & 1;
            break;

        // System reset
        // 系統重置
        case 0xe2:
            ResetController();
            return;

        default:
            return;
    }

    MarkAllDirty();
}

// Store two pixels at the current position and advance. Positions outside the panel are skipped
// but still counted, so that the wrap-around stays correct.
// 在目前位置寫入兩個像素並前進。超出面板的位置不會寫入，但仍會計數，以維持正確的換行。
void EmRegsUC1611::Data(uint8 value) {
    if (row < HEIGHT && column < BYTES_PER_LINE) {
        const uint32 offset = row * BYTES_PER_LINE + column;

        displayRam[offset] = value;
        EmScreen::MarkDirty(baseAddress + offset, 1);
    }

    if (++column >= BYTES_PER_LINE) {
        column = 0;
        if (++row >= HEIGHT) row = 0;
    }
}

void EmRegsUC1611::MarkAllDirty() { EmScreen::MarkDirty(baseAddress, sizeof(displayRam)); }

// The display memory is not visible on the bus. The LCD window of the controller stands in for it
// so that the screen code can track changes by address.
// 匯流排上看不到顯示記憶體，因此借用控制器的 LCD 位址範圍來代表它，讓螢幕程式能依位址追蹤變更。
void EmRegsUC1611::GetLCDBeginEnd(emuptr& begin, emuptr& end) {
    begin = baseAddress;
    end = baseAddress + sizeof(displayRam);
}

// Hand the changed lines to the screen code as a 4 bits per pixel image. The picture modes are
// applied through the color table, so the display memory itself can be copied as it is.
// 將有變更的掃描線以每像素 4 位元的影像交給螢幕程式。顯示模式透過色彩表套用，因此顯示記憶體可以
// 原封不動地複製。
void EmRegsUC1611::GetLCDScanlines(EmScreenUpdateInfo& info) {
    RGBList colors;
    for (int i = 0; i < 16; i++) {
        // Shade 0 is the background and 15 is the darkest.
        // 色階 0 為背景，15 為最深。
        const int shade = allPixelsOn ? 0x0f : i;
        const uint8 brightness = kBrightnessBackground -
                                 (kBrightnessBackground * (inverse ? 0x0f - shade : shade)) / 0x0f;

        colors.push_back(RGBType(brightness, brightness, brightness));
    }

    info.fLeftMargin = 0;
    info.fImage.SetSize(EmPoint(WIDTH, HEIGHT));
    info.fImage.SetFormat(kPixMapFormat4);
    info.fImage.SetRowBytes(BYTES_PER_LINE);
    info.fImage.SetColorTable(colors);

    // Convert the dirty address range to a range of lines. fScreenHigh is exclusive.
    // 將變更的位址範圍換算成掃描線範圍；fScreenHigh 不含在範圍內。
    info.fFirstLine = (info.fScreenLow - baseAddress) / BYTES_PER_LINE;
    info.fLastLine = (info.fScreenHigh - baseAddress - 1) / BYTES_PER_LINE + 1;

    const int32 offset = info.fFirstLine * BYTES_PER_LINE;
    memcpy((uint8*)info.fImage.GetBits() + offset, displayRam + offset,
           info.fLastLine * BYTES_PER_LINE - offset);
}
