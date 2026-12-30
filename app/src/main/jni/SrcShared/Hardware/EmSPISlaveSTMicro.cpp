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

#include "EmCommon.h"
#include "EmSPISlaveSTMicro.h"
#include "EmSession.h"
#include "Chars.h"
#include "Platform.h"			// GetMilliseconds

#include <string.h>				// memcpy, strchr

enum { kShiftCol = 0x09, kShiftMask = 0x41 };	// both shift keys

// Whether any key other than Shift, Alt, Control and Command is down.
// 除了 Shift、Alt、Control 與 Command 之外，是否有按鍵按下。

static bool PrvHasOrdinaryKey (const uint8* map)
{
	for (uint8 col = 0; col < EmSPISlaveSTMicro::kNumCols; ++col)
	{
		uint8	modifiers	= col == kShiftCol ? kShiftMask : col == 0x06 ? 0x10 :
							  col == 0x0b ? 0x80 : col == 0x03 ? 0x02 : 0;
		if ((map[col] & ~modifiers) != 0)
			return true;
	}
	return false;
}

// The ROM sees keys, not characters, so characters above others on the keyboard need shift.
// ROM 看到的是按鍵而非字元，因此位於按鍵上排的字元必須搭配 Shift。

static bool PrvNeedsShift (uint16 key)
{
	return key < 0x80 && ((key >= 'A' && key <= 'Z') ||
		(key != 0 && strchr ("~!@#$%^&*()_+{}|:\"<>?", key) != NULL));
}

// ---------------------------------------------------------------------------
//		• EmSPISlaveSTMicro::EmSPISlaveSTMicro
// ---------------------------------------------------------------------------

EmSPISlaveSTMicro::EmSPISlaveSTMicro (void)
	: fQueueIn ()
	, fQueueOut ()
	, fQueue ()
	, fPendingExchange ()
	, fNewKeyMap ()
	, fOldKeyMap ()
	, fReported ()
	, fSendNone ()
	, fNextRepeat ()
	, fShiftHeld ()
	, fGetVerIn ()
	, fGetVerOut ()
	, fInGetVer ()
	, fOutputEnabled ()
	, fEventState (Ready)
{
}

// ---------------------------------------------------------------------------
//		• EmSPISlaveSTMicro::~EmSPISlaveSTMicro
// ---------------------------------------------------------------------------

EmSPISlaveSTMicro::~EmSPISlaveSTMicro (void)
{
}

// ---------------------------------------------------------------------------
//		• EmSPISlaveSTMicro::DoExchange
// ---------------------------------------------------------------------------

uint16 EmSPISlaveSTMicro::DoExchange (uint16, uint16 data)
{
	uint16 out;
	if (fOutputEnabled)
	{
		fQueueIn = fQueueOut = 0;
		fOutputEnabled = false;
		out = 0xaa;
	}
	else if (data || fInGetVer)
	{
		out = ProcessVersionCommand (data);
		fQueueOut = fQueueIn = 0;
	}
	else
	{
		if (fQueueIn)
		{
			out = fQueue[fQueueOut++];
			if (fQueueOut == fQueueIn)
				fQueueOut = fQueueIn = 0;
		}
		else if (fSendNone)
		{
			out = 0;
			fSendNone = fPendingExchange = false;
		}
		else
		{
			if (fEventState == Busy)
				fEventState = Reset;
			else if (fEventState == Reset)
				fEventState = Ready;

			// Reply with 0x40 plus the number of keys that are down, or 0 if there is nothing
			// to report.
			// 回覆 0x40 加上按下的按鍵數；若沒有需要回報的內容則回覆 0。

			bool	held	= NeedsRepeat ();
			uint8	before[kNumCols];
			memcpy (before, fReported, sizeof (before));
			ProcessEventCommand ();
			fQueueOut = 0;

			if (memcmp (before, fReported, sizeof (before)) != 0 || held)
			{
				out = fQueueIn | 0x40;

				// If only modifiers such as Shift are left, the ROM would ignore the last key
				// if it comes down again. A 0 makes it forget that key. Don't do this while
				// other keys are down, as the ROM would type those again.
				// 若只剩 Shift 等修飾鍵按住，ROM 會忽略再次按下的上一個鍵；回覆一次 0 可讓它
				// 忘記該鍵。其他按鍵仍按住時不可這麼做，否則 ROM 會重複輸入那些鍵。

				fSendNone = fQueueIn > 0 && PrvHasOrdinaryKey (before) &&
					!PrvHasOrdinaryKey (fReported);

				fNextRepeat = Platform::GetMilliseconds () + (held ? 30 : 400);
			}
			else
				out = fQueueIn = 0;
			fPendingExchange = false;
			if (fEventState == Reset)
				fEventState = Ready;
		}
	}

	return out;
}

// ---------------------------------------------------------------------------
//		• EmSPISlaveSTMicro::NeedsExchange
// ---------------------------------------------------------------------------

uint8 EmSPISlaveSTMicro::NeedsExchange (void)
{
	if (fPendingExchange)
		return hwrVZ328IntHiIRQ1;

	bool hasKeyEvent;
	if (gSession->HasKeyEvent ())
	{
		EmKeyEvent event = gSession->PeekKeyEvent ();
		hasKeyEvent = !event.fControlDown;
	}
	else
		hasKeyEvent = false;

	// Also report the release of keys that were typed as characters.
	// 以字元輸入的按鍵，也要回報其放開。
	fPendingExchange = (fSendNone || gSession->HasMatrixKey () || hasKeyEvent ||
		memcmp (fReported, fNewKeyMap, sizeof (fReported)) != 0 || NeedsRepeat ());
	return fPendingExchange ? hwrVZ328IntHiIRQ1 : 0;
}

// ---------------------------------------------------------------------------
//		• EmSPISlaveSTMicro::NeedsRepeat
// ---------------------------------------------------------------------------
// The ROM decides when to repeat a key, but it only does so when it hears from the keyboard. So
// speak up regularly while a key other than a modifier is down. Wait a bit before the first time,
// as the ROM can miss a letter that is typed twice quickly otherwise.
// 是否重複輸入由 ROM 決定，但它只在收到鍵盤通知時才會檢查。因此在修飾鍵以外的按鍵按住期間，
// 需定時發出通知。第一次通知前先稍候，否則快速連打同一字母時，ROM 可能漏掉一次。

bool EmSPISlaveSTMicro::NeedsRepeat (void)
{
	return PrvHasOrdinaryKey (fOldKeyMap) && (int32) (Platform::GetMilliseconds () - fNextRepeat) >= 0;
}

// ---------------------------------------------------------------------------
//		• EmSPISlaveSTMicro::PortKOutputEnable
// ---------------------------------------------------------------------------

void EmSPISlaveSTMicro::PortKOutputEnable (void)
{
	fOutputEnabled = true;
}

// ---------------------------------------------------------------------------
//		• EmSPISlaveSTMicro::ProcessEventCommand
// ---------------------------------------------------------------------------

void EmSPISlaveSTMicro::ProcessEventCommand (void)
{
	if (gSession->HasMatrixKey ())
		MatrixEvent ();
	else if (gSession->HasKeyEvent ())
	{
		EmKeyEvent event = gSession->PeekKeyEvent ();
		if (!event.fControlDown)
			KeyEvent ();
	}

	memcpy (fReported, fNewKeyMap, sizeof (fReported));

	for (uint8 col = 0; col < kNumCols; ++col)
	{
		uint8 row = fNewKeyMap[col];
		for (uint8 bit = 0; row != 0; ++bit)
		{
			uint8 mask = 1 << bit;
			if ((row & mask) != 0 && fQueueIn < kMaxKeys)
			{
				fQueue[fQueueIn++] = bit << 4 | col;
				if ((fOldKeyMap[col] & mask) == 0)
					fNewKeyMap[col] &= ~mask;
			}
			row &= ~mask;
		}
	}
}

// ---------------------------------------------------------------------------
//		• EmSPISlaveSTMicro::ButtonToCode
// ---------------------------------------------------------------------------

int EmSPISlaveSTMicro::ButtonToCode (SkinElementType button)
{
	switch (button)
	{
		case kElement_PowerButton: return 0x0f;
		case kElement_UpButton:    return 0x70;
		case kElement_DownButton:  return 0x12;
		case kElement_App1Button:  return 0x4e;
		case kElement_App2Button:  return 0x5e;
		case kElement_App3Button:  return 0x60;
		case kElement_App4Button:  return 0x53;
		default:                   return -1;
	}
}

#define DO_BIT_OP(col, op) do {		\
	fNewKeyMap[(col)] op; 			\
	fOldKeyMap[(col)] op;			\
} while (0)

// ---------------------------------------------------------------------------
//		• EmSPISlaveSTMicro::MatrixEvent
// ---------------------------------------------------------------------------
// Handle one press or release of a physical key, posted with EmSession::PostMatrixKey. One event
// per exchange, so that the ROM gets to see both the press and the release of a quick tap.
// 處理一次實體按鍵的按下或放開（由 EmSession::PostMatrixKey 送入）。每次交換只處理一個事件，
// 讓 ROM 能同時看到快速點按的按下與放開。

void EmSPISlaveSTMicro::MatrixEvent (void)
{
	uint16	event	= gSession->GetMatrixKey ();
	uint8	col		= event & 0x0f;
	uint8	mask	= 1 << ((event >> 4) & 0x07);

	if ((event & EmSession::kMatrixKeyUp) == 0)
		DO_BIT_OP (col, |= mask);
	else
		DO_BIT_OP (col, &= ~mask);

	fShiftHeld = (fOldKeyMap[kShiftCol] & kShiftMask) != 0;
}

// ---------------------------------------------------------------------------
//		• EmSPISlaveSTMicro::KeyEvent
// ---------------------------------------------------------------------------

void EmSPISlaveSTMicro::KeyEvent (void)
{
	if (fEventState != Ready)
		return;

	uint8 code;
	EmKeyEvent event = gSession->PeekKeyEvent ();
	switch (event.fKey)
	{
		// Escape key and CR were missing in original implementation, possibly
		// because the Windows backend was written to send CR as LF and ESC as
		// an kElement_EscapeKey button?
		case chrEscape:               code = 0x73; break;
		case chrBackspace:            code = 0x0e; break;
		case chrHorizontalTabulation: code = 0x0b; break;
		case chrCarriageReturn:
		case chrLineFeed:             code = 0x6e; break;
		case chrFileSeparator:        code = 0x72; break;
		case chrGroupSeparator:       code = 0x71; break;
		case chrRecordSeparator:      code = 0x70; break;
		case chrUnitSeparator:        code = 0x12; break;
		case chrSpace:                code = 0x7e; break;
		case chrExclamationMark:
		case chrDigitOne:             code = 0x5b; break;
		case chrQuotationMark:
		case chrApostrophe:           code = 0x14; break;
		case chrNumberSign:
		case chrDigitThree:           code = 0x5d; break;
		case chrDollarSign:
		case chrDigitFour:            code = 0x5a; break;
		case chrPercentSign:
		case chrDigitFive:            code = 0x4a; break;
		case chrAmpersand:
		case chrDigitSeven:           code = 0x58; break;
		case chrLeftParenthesis:
		case chrDigitNine:            code = 0x55; break;
		case chrRightParenthesis:
		case chrDigitZero:            code = 0x54; break;
		case chrAsterisk:
		case chrDigitEight:           code = 0x57; break;
		case chrPlusSign:
		case chrEqualsSign:           code = 0x47; break;
		case chrComma:
		case chrLessThanSign:         code = 0x67; break;
		case chrHyphenMinus:
		case chrLowLine:              code = 0x44; break;
		case chrFullStop:
		case chrGreaterThanSign:      code = 0x65; break;
		case chrSolidus:
		case chrQuestionMark:         code = 0x74; break;
		case chrDigitTwo:
		case chrCommercialAt:         code = 0x5c; break;
		case chrDigitSix:
		case chrCircumflexAccent:     code = 0x48; break;
		case chrColon:
		case chrSemicolon:            code = 0x24; break;
		case chrCapital_A:
		case chrSmall_A:              code = 0x2b; break;
		case chrCapital_B:
		case chrSmall_B:              code = 0x7a; break;
		case chrCapital_C:
		case chrSmall_C:              code = 0x6d; break;
		case chrCapital_D:
		case chrSmall_D:              code = 0x2d; break;
		case chrCapital_E:
		case chrSmall_E:              code = 0x3d; break;
		case chrCapital_F:
		case chrSmall_F:              code = 0x2a; break;
		case chrCapital_G:
		case chrSmall_G:              code = 0x1a; break;
		case chrCapital_H:
		case chrSmall_H:              code = 0x18; break;
		case chrCapital_I:
		case chrSmall_I:              code = 0x37; break;
		case chrCapital_J:
		case chrSmall_J:              code = 0x28; break;
		case chrCapital_K:
		case chrSmall_K:              code = 0x27; break;
		case chrCapital_L:
		case chrSmall_L:              code = 0x25; break;
		case chrCapital_M:
		case chrSmall_M:              code = 0x68; break;
		case chrCapital_N:
		case chrSmall_N:              code = 0x78; break;
		case chrCapital_O:
		case chrSmall_O:              code = 0x35; break;
		case chrCapital_P:
		case chrSmall_P:              code = 0x34; break;
		case chrCapital_Q:
		case chrSmall_Q:              code = 0x3b; break;
		case chrCapital_R:
		case chrSmall_R:              code = 0x3a; break;
		case chrCapital_S:
		case chrSmall_S:              code = 0x2c; break;
		case chrCapital_T:
		case chrSmall_T:              code = 0x0a; break;
		case chrCapital_U:
		case chrSmall_U:              code = 0x38; break;
		case chrCapital_V:
		case chrSmall_V:              code = 0x6a; break;
		case chrCapital_W:
		case chrSmall_W:              code = 0x3c; break;
		case chrCapital_X:
		case chrSmall_X:              code = 0x6c; break;
		case chrCapital_Y:
		case chrSmall_Y:              code = 0x08; break;
		case chrCapital_Z:
		case chrSmall_Z:              code = 0x6b; break;
		case chrLeftSquareBracket:
		case chrLeftCurlyBracket:     code = 0x04; break;
		case 0x5c /* chrReverseSolidus */:
		case chrVerticalLine:         code = 0x2e; break;
		case chrRightSquareBracket:
		case chrRightCurlyBracket:    code = 0x07; break;
		case chrGraveAccent:
		case chrTilde:                code = 0x4b; break;
		// The original code returned early in the default case, but doing
		// that causes the IRQ handler to get stuck in an infinite loop.
		default:                      code = 0x00; break;
	}

	uint8 col = code & 0xf;
	uint8 mask = (1 << (code >> 4));

	if ((fNewKeyMap[col] & mask) != 0)
		return;

	event = gSession->GetKeyEvent ();
	fNewKeyMap[col] |= mask;
	fOldKeyMap[col] &= ~mask;

	if (!fShiftHeld)
	{
		// DO_BIT_OP sets both sets of bitmaps; this only sets one and always
		// clears the other one
		if (event.fShiftDown || PrvNeedsShift (event.fKey))
			fNewKeyMap[0x09] |= 0x01;
		else
			fNewKeyMap[0x09] &= ~0x01;

		fOldKeyMap[0x09] &= ~0x01;
	}

	fEventState = Busy;
}

#undef DO_BIT_OP

// ---------------------------------------------------------------------------
//		• EmSPISlaveSTMicro::ProcessVersionCommand
// ---------------------------------------------------------------------------

uint8 EmSPISlaveSTMicro::ProcessVersionCommand (uint8 command)
{
	uint8 out = 0;
	if (fInGetVer)
	{
		static const char VERSION[] = "06.8";
		out = VERSION[fGetVerOut++];
		if (fGetVerOut == sizeof (VERSION) - 1)
		{
			fGetVerIn = fGetVerOut = 0;
			fInGetVer = false;
		}
	}
	else
	{
		static const char COMMAND[] = "Get Ver!";
		if (COMMAND[fGetVerIn] == command)
		{
			if ((++fGetVerIn) == sizeof (COMMAND) - 1)
			{
				fInGetVer = true;
				fGetVerOut = 0;
			}
		}
		else
			fGetVerIn = 0;
	}
	return out;
}
