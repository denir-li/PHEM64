// The 100 KB of static RAM built into the 68SZ328. It behaves like an ordinary block of memory,
// but the guest decides where it appears (or whether it appears at all) through chip select G.
// EmRegsSZ owns this object and tells it when that mapping changes.
// 68SZ328 晶片內建的 100 KB 靜態記憶體（eSRAM）。它的行為與一般記憶體相同，但由模擬的 Palm 端透過
// 晶片選擇 G（chip select G）決定它出現在哪個位址，或是否出現。此物件由 EmRegsSZ 建立，對應關係改
// 變時也由它通知。
#ifndef _EM_REGS_ESRAM_
#define _EM_REGS_ESRAM_

#include "EmRegs.h"

class EmRegsESRAM : public EmRegs {
   public:
    EmRegsESRAM() = default;

    void Initialize() override;
    void Reset(Bool hardwareReset) override;
    void Save(SessionFile&) override;
    void Load(SessionFile&) override;

    // Make the memory visible at baseAddr, or hide it. The contents survive being hidden. The
    // caller must have the memory banks rebuilt afterwards (EmSession::ScheduleResetBanks).
    // 讓記憶體出現在 baseAddr，或將它隱藏；隱藏時內容仍會保留。呼叫端之後必須要求重建記憶體區塊對
    // 應（EmSession::ScheduleResetBanks）。
    void Enable(emuptr baseAddr);
    void Disable();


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

   private:
    // Guest address of the first byte. Only meaningful while isActive is true.
    // 第一個位元組在模擬端的位址，只有 isActive 為 true 時才有意義。
    emuptr baseAddr{0};
    // Kept in the byte order of the emulated CPU's memory accessors (EmMemDoGet/Put), not in plain
    // big-endian order; see Save and Load.
    // 以模擬 CPU 記憶體存取函式（EmMemDoGet／Put）所用的位元組順序存放，並非單純的 big-endian，詳
    // 見 Save 與 Load。
    uint8 memory[100 * 1024]{};
    bool isActive{false};
};

#endif  // _EM_REGS_ESRAM_
