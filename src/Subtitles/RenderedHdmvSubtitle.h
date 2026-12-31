/*
 * (C) 2006-2024 see Authors.txt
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

#include "SubPic/SubPicProviderImpl.h"
#include "HdmvSub.h"
#include "BaseSub.h"

class __declspec(uuid("FCA68599-C83E-4ea5-94A3-C2E1B0E326B9"))
	CRenderedHdmvSubtitle : public CSubPicProviderImpl, public ISubStream
{
public:
	CRenderedHdmvSubtitle(CCritSec* const pLock, const SUBTITLE_TYPE nType, const CString& name, const LCID lcid);
	explicit CRenderedHdmvSubtitle(CCritSec* const pLock);
	~CRenderedHdmvSubtitle(void);

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// ISubPicProvider
	STDMETHODIMP_(POSITION) GetStartPosition(const REFERENCE_TIME rt, const double fps, const bool CleanOld = false);
	STDMETHODIMP_(POSITION) GetNext(const POSITION pos);
	STDMETHODIMP_(REFERENCE_TIME) GetStart(const POSITION pos, const double fps);
	STDMETHODIMP_(REFERENCE_TIME) GetStop(const POSITION pos, const double fps);
	STDMETHODIMP_(bool) IsAnimated(const POSITION pos);
	[[nodiscard]] STDMETHODIMP Render(SubPicDesc& spd, const REFERENCE_TIME rt, const double fps, RECT& bbox);
	[[nodiscard]] STDMETHODIMP GetTextureSize(const POSITION pos, SIZE& MaxTextureSize, SIZE& VirtualSize, POINT& VirtualTopLeft);

	STDMETHODIMP_(SUBTITLE_TYPE) GetType() { return m_nType; };

	// IPersist
	[[nodiscard]] STDMETHODIMP GetClassID(CLSID* const pClassID);

	// ISubStream
	STDMETHODIMP_(int) GetStreamCount();
	[[nodiscard]] STDMETHODIMP GetStreamInfo(const int i, WCHAR** const ppName, LCID* const pLCID);
	STDMETHODIMP_(int) GetStream();
	[[nodiscard]] STDMETHODIMP SetStream(const int iStream);
	[[nodiscard]] STDMETHODIMP Reload();
	[[nodiscard]] STDMETHODIMP SetSourceTargetInfo(const LPCWSTR yuvMatrix, const LPCWSTR inputRange, const LPCWSTR outpuRange);

	[[nodiscard]] HRESULT ParseSample(BYTE* const pData, const long nLen, const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop);
	[[nodiscard]] HRESULT NewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);
	[[nodiscard]] HRESULT EndOfStream();

	[[nodiscard]] bool Open(const CString& fn, const CString& name, const CString& videoName);

private :
	CString			m_name;
	LCID			m_lcid;

	CBaseSub*		m_pSub;
	CCritSec		m_csCritSec;

	SUBTITLE_TYPE	m_nType;

	static const WORD PGS_SYNC_CODE { 'PG' };

	bool m_bStopParsing{ false };
	std::thread m_parsingThread;

	bool m_bLoadFromFile{ false };

	void ParseFile(const CString& fn);
};
