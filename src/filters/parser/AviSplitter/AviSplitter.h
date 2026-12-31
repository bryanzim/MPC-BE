/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2023 see Authors.txt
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

#include "AviSplitterSettingsWnd.h"
#include "../BaseSplitter/BaseSplitter.h"

#define AviSplitterName L"MPC AVI Splitter"
#define AviSourceName   L"MPC AVI Source"

class CAviSplitterOutputPin : public CBaseSplitterOutputPin
{
public:
	CAviSplitterOutputPin(std::vector<CMediaType>& mts, LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);

	[[nodiscard]] HRESULT CheckConnect(IPin* const pPin);
};

class CAviFile;

class __declspec(uuid("9736D831-9D6C-4E72-B6E7-560EF9181001"))
	CAviSplitterFilter
	: public CBaseSplitterFilter
	, public ISpecifyPropertyPages2
	, public IAviSplitterFilter
{
	std::vector<DWORD> m_tFrame;

private:
	bool m_bBadInterleavedSuport, m_bSetReindex;

protected:
	CCritSec m_csProps;
	std::unique_ptr<CAviFile> m_pFile;
	[[nodiscard]] HRESULT CreateOutputs(IAsyncReader* const pAsyncReader);

	[[nodiscard]] bool DemuxInit();
	void DemuxSeek(const REFERENCE_TIME rt);
	[[nodiscard]] bool DemuxLoop();

	[[nodiscard]] HRESULT ReIndex(const __int64 end, UINT64& Size, const DWORD TrackNumber);

	REFERENCE_TIME m_maxTimeStamp;

public:
	CAviSplitterFilter(const LPUNKNOWN pUnk, HRESULT* const phr);

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// CBaseFilter

	[[nodiscard]] STDMETHODIMP QueryFilterInfo(FILTER_INFO* const pInfo);

	// IKeyFrameInfo

	[[nodiscard]] STDMETHODIMP GetKeyFrameCount(UINT& nKFs);
	[[nodiscard]] STDMETHODIMP GetKeyFrames(const GUID* const pFormat, REFERENCE_TIME* const pKFs, UINT& nKFs);

	// ISpecifyPropertyPages2

	[[nodiscard]] STDMETHODIMP GetPages(CAUUID* const pPages);
	[[nodiscard]] STDMETHODIMP CreatePage(const GUID& guid, IPropertyPage** const ppPage);

	// IAviSplitterFilter

	[[nodiscard]] STDMETHODIMP Apply();
	[[nodiscard]] STDMETHODIMP SetBadInterleavedSuport(const BOOL nValue);
	STDMETHODIMP_(BOOL) GetBadInterleavedSuport();
	[[nodiscard]] STDMETHODIMP SetReindex(const BOOL nValue);
	STDMETHODIMP_(BOOL) GetReindex();
};

class __declspec(uuid("CEA8DEFF-0AF7-4DB9-9A38-FB3C3AEFC0DE"))
	CAviSourceFilter : public CAviSplitterFilter
{
public:
	CAviSourceFilter(const LPUNKNOWN pUnk, HRESULT* const phr);
};
