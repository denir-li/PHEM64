/* -*- mode: C++; tab-width: 4 -*- */
/* ===================================================================== *\
	Copyright (c) Retro68 contributors.

	Ported to PHEM64 from the Palm OS Emulator in Retro68
	(https://github.com/csnover/Retro68, branch palmos, commit d917b67).
	移植自 Retro68 內的 Palm OS Emulator。

	This file is part of the Palm OS Emulator.

	This program is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 2 of the License, or
	(at your option) any later version.
\* ===================================================================== */

#ifndef EmSPISlaveSTMicro_h
#define EmSPISlaveSTMicro_h

#include "EmCommon.h"
#include "EmSPISlave.h"			// EmSPISlave
#include "Skins.h"				// SkinElementType

class EmSPISlaveSTMicro : public EmSPISlave
{
	public:
		enum { kNumRows = 8, kNumCols = 16, kAltCode = 0x46 };

								EmSPISlaveSTMicro		(void);
		virtual					~EmSPISlaveSTMicro		(void);

		virtual uint16			DoExchange				(uint16 control, uint16 data);

		uint8					NeedsExchange			(void);
		void					PortKOutputEnable		(void);

		// Return the matrix code of a hard button, or -1.
		// 傳回硬體按鍵的矩陣碼；若無對應則為 -1。
		static int				ButtonToCode			(SkinElementType);

	protected:
		void					ProcessEventCommand		(void);
		void					MatrixEvent				(void);
		bool					NeedsRepeat				(void);
		void					KeyEvent				(void);

		uint8					ProcessVersionCommand	(uint8);

	private:
		enum KeyEventState { Ready, Busy, Reset };

		// In the queue of pressed key codes, the low nibble is the byte index
		// of the key in the key maps, and the high nibble is the bit index.

		uint16					fQueueIn;  //< count of keys in the queue
		uint16					fQueueOut; //< count of keys read from the queue
		enum { kMaxKeys = 8 };		// the ROM has room for no more
		uint8					fQueue[kMaxKeys];

		bool					fPendingExchange;
		uint8					fNewKeyMap[kNumCols];
		uint8					fOldKeyMap[kNumCols];
		uint8					fReported[kNumCols]; //< keys in the last report

		bool					fSendNone;		//< if true, the next report is a 0
		uint32					fNextRepeat;	//< time in milliseconds
		bool					fShiftHeld;	//< if true, a physical shift key is down

		uint8					fGetVerIn;  //< count of incoming version query bytes
		uint8					fGetVerOut; //< count of outgoing version query bytes
		bool					fInGetVer;  //< if true, sending/receiving version

		bool					fOutputEnabled;
		KeyEventState			fEventState;
};

#endif	// EmSPISlaveSTMicro_h
