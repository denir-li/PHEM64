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

#ifndef EmTypes_h
#define EmTypes_h

// 64-BIT FIX: Use C++ header for C++, C header for C (UAE m68k emulator)
// 64 位元修正：C++ 使用 C++ 標頭檔，C（UAE 的 m68k 模擬器）使用 C 標頭檔。
#ifdef __cplusplus
#include <cstdint>
#else
#include <stdint.h>
#endif

// =====================================
// ========== SIMPLE TYPEDEFS ==========
// =====================================

// Standard integral types
// **CRITICAL 64-BIT FIX**: Changed from 'long' to 'int'
// On LP64 systems (64-bit Linux), sizeof(long)==8 but sizeof(int)==4
// The emulator assumes ILP32 semantics where int32/uint32 are exactly 4 bytes
// 重要的 64 位元修正：由 long 改為固定寬度型別。在 LP64 系統上 long 為 8 位元組、int 為 4 位元組，
// 而模擬器要求 int32／uint32 剛好是 4 位元組。

	typedef	int8_t				int8;
	typedef	uint8_t				uint8;

	typedef int16_t				int16;
	typedef uint16_t			uint16;

	// FIXED: was 'signed long' - breaks on 64-bit where long==8 bytes
	typedef int32_t				int32;
	typedef uint32_t			uint32;

	typedef int64_t				int64;
	typedef uint64_t			uint64;

// An address inside the emulated device. Never store a host pointer in it: that would lose the
// upper half on a 64-bit host.
// 模擬裝置內部的位址。切勿用來存放主機指標，否則在 64 位元主機上會遺失高 32 位元。
typedef uint32				emuptr;
static_assert(sizeof(emuptr) == 4, "emuptr must be 4 bytes");

// Changed from typedef to avoid conflict with X Window 'Bool' type
// Caused problem with EmDlgFltkFactory.fl compile
#define Bool int

typedef int32				ErrCode;
typedef int32				StrCode;

typedef uint8				ScaleType;
typedef int32				RAMSizeType;
typedef int32				EmCoord;

#define EmMemNULL	((emuptr) 0)
#define EmMemEOM	((emuptr) 0xFFFFFFFF)


// Enumerated types

enum CloseActionType
{
	kSaveAlways,
	kSaveAsk,
	kSaveNever
};


enum LoggingType
{
	kNormalLogging	= 0x01,
	kGremlinLogging	= 0x02,
	kAllLogging		= kNormalLogging | kGremlinLogging
};


enum EmResetType
{
	kResetSys,			// Triggered by calling SysReset
	kResetSoft,			// Same as sticking pin in Reset hole
	kResetHard,			// Same as Soft Reset with Power key down
	kResetDebug,		// Same as Soft Reset with Page Down key down

	kResetTypeMask		= 0x07,
	kResetExtMask		= 0x08,
	kResetNoExt			= 0x08,

	kResetSysNoExt		= kResetNoExt | kResetSys,	// Same as kResetSys with Page Up key down.
	kResetSoftNoExt		= kResetNoExt | kResetSoft,	// Same as kResetSoft with Page Up key down.
	kResetHardNoExt		= kResetNoExt | kResetHard,	// Same as kResetHard with Page Up key down.
	kResetDebugNoExt	= kResetNoExt | kResetDebug	// Same as kResetDebug with Page Up key down.
};


enum EmErrorHandlingOption
{
	kShow,
	kContinue,
	kQuit,
	kSwitch
};


#endif	// EmTypes_h
