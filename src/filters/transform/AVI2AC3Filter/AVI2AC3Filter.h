/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2014 see Authors.txt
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

#define AVI2AC3FilterName L"MPC AVI<->AC3/DTS"

/*  AC3 audio

    wFormatTag          WAVE_FORMAT_DOLBY_AC3
    nChannels           1 -6 channels valid
    nSamplesPerSec      48000, 44100, 32000
    nAvgByesPerSec      4000 to 80000
    nBlockAlign         128 - 3840
    wBitsPerSample      Up to 24 bits - (in the original)

*/

//
// CAVI2AC3Filter
//

class __declspec(uuid("93230DD0-7B3C-4efb-AFBB-DC380FEC9E6B"))
	CAVI2AC3Filter : public CTransformFilter
{
	[[nodiscard]] bool CheckAC3(const CMediaType* const pmt);
	[[nodiscard]] bool CheckDTS(const CMediaType* const pmt);
	[[nodiscard]] bool CheckWAVEAC3(const CMediaType* const pmt);
	[[nodiscard]] bool CheckWAVEDTS(const CMediaType* const pmt);

public:
	CAVI2AC3Filter(const LPUNKNOWN lpunk, HRESULT* const phr);
	virtual ~CAVI2AC3Filter();

	[[nodiscard]] HRESULT Transform(IMediaSample* const pIn, IMediaSample* const pOut);
	[[nodiscard]] HRESULT CheckInputType(const CMediaType* const mtIn);
	[[nodiscard]] HRESULT CheckTransform(const CMediaType* const mtIn, const CMediaType* const mtOut);
	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties);
	[[nodiscard]] HRESULT GetMediaType(const int iPosition, CMediaType* const pMediaType);
};
