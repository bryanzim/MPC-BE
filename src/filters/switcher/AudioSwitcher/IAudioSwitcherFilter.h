/*
 * (C) 2017-2024 see Authors.txt
 *
 * This file is part of MPC-BE.
 *
 * MPC-BE is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * MPC-BE is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#pragma once

#define SFMT_UINT8  (1<<0) // not used
#define SFMT_INT16  (1<<1)
#define SFMT_INT24  (1<<2)
#define SFMT_INT32  (1<<3)
#define SFMT_FLOAT  (1<<4)
#define SFMT_DOUBLE (1<<4) // not used

#define SFMT_MASK (SFMT_INT16|SFMT_INT24|SFMT_INT32|SFMT_FLOAT)

enum {
	SPK_MONO = 0,
	SPK_STEREO,
	SPK_4_0,
	SPK_5_0,
	SPK_5_1,
	SPK_7_1
};

interface __declspec(uuid("CEDB2890-53AE-4231-91A3-B0AAFCD1DBDE"))
IAudioSwitcherFilter :
public IUnknown {
	STDMETHOD(SetChannelMixer) (const bool bMixer, const int nLayout) PURE;
	STDMETHOD(SetBassRedirect) (const bool bBassRedirect) PURE;
	STDMETHOD(SetLevels) (const double dCenterLevel_dB, const double dSurroundLevel_dB) PURE;
	STDMETHOD(SetAudioGain) (const double dGain_dB) PURE;
	STDMETHOD(SetAutoVolumeControl) (const bool bAutoVolumeControl, const bool bNormBoost, const int iNormLevel, const int iNormRealeaseTime) PURE;
	STDMETHOD(SetOutputFormats) (const int iSampleFormat) PURE;
	STDMETHOD_(REFERENCE_TIME, GetAudioTimeShift) () PURE;
	STDMETHOD(SetAudioTimeShift) (const REFERENCE_TIME rtAudioTimeShift) PURE;
	STDMETHOD(SetAudioFilter1)(const char* str_filter) PURE;
	STDMETHOD_(int, GetAudioFilterState)() PURE;
	STDMETHOD(SetAudioFiltersNotForStereo) (const bool bDisableForStereo) PURE;
};
