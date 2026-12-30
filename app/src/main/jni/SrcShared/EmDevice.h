/* -*- mode: C++; tab-width: 4 -*- */
/* ===================================================================== *\
	Copyright (c) 1999-2001 Palm, Inc. or its subsidiaries.
	All rights reserved.

	This file is part of the Palm OS Emulator.

	This program is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 2 of the License, or
	(at your option) any later version.
\* ===================================================================== */

#ifndef EmDevice_h
#define EmDevice_h

#include <vector>				// vector
#include <utility>				// pair
#include <string>				// string

class EmCPU;
class EmFileRef;
class EmRegs;
class EmSession;
struct DeviceInfo;

class EmROMReader;

class EmDevice;
typedef std::vector<EmDevice>	EmDeviceList;


class EmPoint;

class EmDevice
{
	public:
								EmDevice			(void);
								EmDevice			(const char*);
								EmDevice			(const std::string&);
								EmDevice			(const EmDevice&);
								~EmDevice			(void);

		bool					operator==			(const EmDevice&) const;
		bool					operator!=			(const EmDevice&) const;

		Bool					Supported			(void) const;

		Bool					Supports68328		(void) const;
		Bool					Supports68EZ328		(void) const;
		Bool					Supports68VZ328		(void) const;
		Bool					Supports68SZ328		(void) const;

		// The digitizer driver of the device can't be bypassed by faking calibration
		// data, so we fix the conversion between screen and raw coordinates instead.
		// 此機種的觸控驅動程式無法靠偽造校正資料繞過，因此改為固定螢幕座標與原始座標之間的換算。
		Bool					HasFixedDigitizerTransform	(void) const;

		// There is no Graffiti area below the screen.
		// 螢幕下方沒有 Graffiti 手寫區。
		EmPoint					GetBareLCDSize		(void) const;

		// Whether this is the AlphaSmart Dana, which has a built-in keyboard.
		// 是否為具有內建鍵盤的 AlphaSmart Dana。
		Bool					HasDanaKeyboard		(void) const;
		Bool					SupportsARM			(void) const;

		Bool					PrismPlatinumEdgeHack	(void) const;
		Bool					EdgeHack				(void) const;

		Bool					SupportsROM			(const EmFileRef&) const;
		Bool					SupportsROM			(const EmROMReader&) const;

		EmCPU*					CreateCPU			(EmSession*) const;
		void					CreateRegs			(void) const;

		Bool					HasFlash			(void) const;

		RAMSizeType				MinRAMSize			(void) const;

		long					HardwareID			(void) const;
		long					HardwareSubID		(void) const;

		std::string GetMenuString		(void) const;
		std::string GetIDString			(void) const;
		std::vector<std::string>			GetIDStrings		(void) const;

	public:
		static EmDeviceList		GetDeviceList		(void);

	private:
								EmDevice			(int);
		const DeviceInfo*		GetDeviceInfo		(void) const;
		int						GetDeviceID			(const char*) const;

		int						fDeviceID;
};

#endif	/* EmDevice_h */
