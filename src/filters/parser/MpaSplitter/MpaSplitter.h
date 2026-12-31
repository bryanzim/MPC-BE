/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2021 see Authors.txt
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

#include "../BaseSplitter/BaseSplitter.h"
#include "MpaSplitterFile.h"

#define MpaSplitterName L"MPC Mpa Splitter"
#define MpaSourceName   L"MPC Mpa Source"

class __declspec(uuid("0E9D4BF7-CBCB-46C7-BD80-4EF223A3DC2B"))
	CMpaSplitterFilter : public CBaseSplitterFilter
{
	REFERENCE_TIME m_rtime{ 0 };

protected:
	std::unique_ptr<CMpaSplitterFile> m_pFile;
	[[nodiscard]] HRESULT CreateOutputs(IAsyncReader* const pAsyncReader);

	[[nodiscard]] STDMETHODIMP GetDuration(LONGLONG* const pDuration);

	[[nodiscard]] bool DemuxInit();
	void DemuxSeek(const REFERENCE_TIME rt);
	[[nodiscard]] bool DemuxLoop();

public:
	CMpaSplitterFilter(const LPUNKNOWN pUnk, HRESULT* const phr);

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// CBaseFilter

	[[nodiscard]] STDMETHODIMP QueryFilterInfo(FILTER_INFO* const pInfo);

};

class __declspec(uuid("59A0DB73-0287-4C9A-9D3C-8CFF39F8E5DB"))
	CMpaSourceFilter : public CMpaSplitterFilter
{
public:
	CMpaSourceFilter(const LPUNKNOWN pUnk, HRESULT* const phr);
};
