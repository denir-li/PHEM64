#include "EmCommon.h"
#include "EmRegsESRAM.h"

#include "EmMemory.h"
#include "Byteswapping.h"
#include "Miscellaneous.h"  // StWordSwapper
#include "SessionFile.h"

// Called once when the session is created.
// 建立模擬工作階段時呼叫一次。
void EmRegsESRAM::Initialize() {
    EmRegs::Initialize();

    isActive = false;
    memset(memory, 0, sizeof(memory));
}

// The session file stores memory in big-endian order. StWordSwapper swaps the buffer for the
// duration of this function and swaps it back when it goes out of scope.
// 存檔中的記憶體內容採 big-endian 順序。StWordSwapper 會在此函式執行期間暫時對調位元組，離開作用範
// 圍時自動換回來。
void EmRegsESRAM::Save(SessionFile& f) {
    StWordSwapper swapper(memory, sizeof(memory));
    f.WriteESRAMImage(memory, sizeof(memory));
}

// A session file without this chunk can't be restored for a 68SZ328 device.
// 對 68SZ328 機種來說，存檔若缺少這個區塊就無法還原。
void EmRegsESRAM::Load(SessionFile& f) {
    if (f.ReadESRAMImage(memory))
        ByteswapWords(memory, sizeof(memory));
    else
        f.SetCanReload(false);
}

// A hardware reset disables all chip selects, so the memory disappears from the address space.
// 硬體重置會關閉所有晶片選擇，因此這塊記憶體會從位址空間中消失。
void EmRegsESRAM::Reset(Bool hardwareReset) {
    if (hardwareReset) {
        Disable();
    }
}

void EmRegsESRAM::Enable(emuptr baseAddr) {
    this->baseAddr = baseAddr;
    isActive = true;
}

void EmRegsESRAM::Disable() { isActive = false; }

// Accessors called by EmBankRegs for guest reads and writes. The address has already been checked
// against the range given by GetAddressStart and GetAddressRange.
// 以下為模擬端讀寫時由 EmBankRegs 呼叫的存取函式。位址已事先依 GetAddressStart 與
// GetAddressRange 的範圍檢查過。
uint32 EmRegsESRAM::GetLong(emuptr address) {
    const uint32 offset = address - baseAddr;
    return EmMemDoGet32(memory + offset);
}

uint32 EmRegsESRAM::GetWord(emuptr address) {
    const uint32 offset = address - baseAddr;
    return EmMemDoGet16(memory + offset);
}

uint32 EmRegsESRAM::GetByte(emuptr address) {
    const uint32 offset = address - baseAddr;
    return EmMemDoGet8(memory + offset);
}

void EmRegsESRAM::SetLong(emuptr address, uint32 value) {
    uint32 offset = address - baseAddr;
    EmMemDoPut32(memory + offset, value);
}

void EmRegsESRAM::SetWord(emuptr address, uint32 value) {
    uint32 offset = address - baseAddr;
    EmMemDoPut16(memory + offset, value);
}

void EmRegsESRAM::SetByte(emuptr address, uint32 value) {
    uint32 offset = address - baseAddr;
    EmMemDoPut8(memory + offset, value);
}

int EmRegsESRAM::ValidAddress(emuptr address, uint32 size) { return true; }

// There are no registers with special behaviour, so no handlers are needed.
// 這裡沒有需要特殊處理的暫存器，因此不必安裝處理函式。
void EmRegsESRAM::SetSubBankHandlers() {}

uint8* EmRegsESRAM::GetRealAddress(emuptr address) {
    const uint32 offset = address - baseAddr;

    return memory + offset;
}

// A range of 0 tells EmBankRegs to leave this bank out while it is disabled.
// 停用時回傳長度 0，EmBankRegs 就會略過這個區塊。
emuptr EmRegsESRAM::GetAddressStart() { return isActive ? baseAddr : 0; }

uint32 EmRegsESRAM::GetAddressRange() { return isActive ? sizeof(memory) : 0; }
