/*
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

#include "SubPic/SubPicProviderImpl.h"
#include "CompositionObject.h"

class __declspec(uuid("86551353-62BE-4513-B14D-B5882A73823E"))
	CXSUBSubtitle : public CSubPicProviderImpl, public ISubStream
{
public:
	CXSUBSubtitle(CCritSec* const pLock, const CString& name, const LCID lcid, const SIZE size);
	~CXSUBSubtitle(void);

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

	STDMETHODIMP_(SUBTITLE_TYPE) GetType() { return ST_XSUB; };

	// IPersist
	[[nodiscard]] STDMETHODIMP GetClassID(CLSID* const pClassID);

	// ISubStream
	STDMETHODIMP_(int) GetStreamCount();
	[[nodiscard]] STDMETHODIMP GetStreamInfo(const int i, WCHAR** const ppName, LCID* const pLCID);
	STDMETHODIMP_(int) GetStream();
	[[nodiscard]] STDMETHODIMP SetStream(const int iStream);
	[[nodiscard]] STDMETHODIMP Reload();

	void Reset();
	void CleanOld(const REFERENCE_TIME rt);

	[[nodiscard]] HRESULT ParseSample(BYTE* const pData, const long nLen);
	[[nodiscard]] HRESULT NewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);

private :
	CString			m_name;
	LCID			m_lcid;
	SIZE			m_size;

	CAtlList<CompositionObject*>	m_pObjects;

	CCritSec		m_csCritSec;
};
