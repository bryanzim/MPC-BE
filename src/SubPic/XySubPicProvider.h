/*
 * (C) 2015-2017 see Authors.txt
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

#include "ISubPic.h"
#include <SubRenderIntf.h>


interface __declspec(uuid("63679E0A-93AB-4656-AF40-589E4E985991"))
IXyCompatProvider :
public IUnknown {
	STDMETHOD(RequestFrame)(const REFERENCE_TIME start, const REFERENCE_TIME stop, const DWORD timeout) PURE;
	STDMETHOD(DeliverFrame)(const REFERENCE_TIME start, const REFERENCE_TIME stop, const LPVOID context, ISubRenderFrame * subtitleFrame) PURE;
	STDMETHOD(GetID)(ULONGLONG * id) PURE;
};

class CXySubPicProvider
	: public CUnknown
	, public ISubPicProvider
	, public IXyCompatProvider
{
	CComPtr<ISubRenderProvider> m_pSubRenderProvider;
	CComPtr<ISubRenderFrame> m_pSubFrame;
	CCritSec m_csSubRenderProvider;

	REFERENCE_TIME  m_rtStart;
	REFERENCE_TIME  m_rtStop;

	HANDLE m_hEvtDelivered;
public:
	explicit CXySubPicProvider(ISubRenderProvider* const provider);
	virtual ~CXySubPicProvider();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// IXyCompatProvider

	[[nodiscard]] STDMETHODIMP DeliverFrame(const REFERENCE_TIME start, const REFERENCE_TIME stop, const LPVOID context, ISubRenderFrame* const subtitleFrame);
	[[nodiscard]] STDMETHODIMP RequestFrame(const REFERENCE_TIME start, const REFERENCE_TIME stop, const DWORD timeout);
	[[nodiscard]] STDMETHODIMP GetID(ULONGLONG* const id);

	// ISubPicProvider

	[[nodiscard]] STDMETHODIMP Lock();
	[[nodiscard]] STDMETHODIMP Unlock();

	STDMETHODIMP_(POSITION) GetStartPosition([[maybe_unused]] const REFERENCE_TIME rt, [[maybe_unused]] const double fps, [[maybe_unused]] const bool CleanOld = false) { return nullptr; }
	STDMETHODIMP_(POSITION) GetNext([[maybe_unused]] const POSITION pos) { return nullptr; }

	STDMETHODIMP_(REFERENCE_TIME) GetStart([[maybe_unused]] const POSITION pos, [[maybe_unused]] const double fps) { return 0; }
	STDMETHODIMP_(REFERENCE_TIME) GetStop([[maybe_unused]] const POSITION pos, [[maybe_unused]] const double fps) { return 0; }

	STDMETHODIMP_(bool) IsAnimated([[maybe_unused]] const POSITION pos) { return true; }

	[[nodiscard]] STDMETHODIMP Render(SubPicDesc& spd, const REFERENCE_TIME rt, const double fps, RECT& bbox);
	[[nodiscard]] STDMETHODIMP GetTextureSize(const POSITION pos, SIZE& MaxTextureSize, SIZE& VirtualSize, POINT& VirtualTopLeft);

	STDMETHODIMP_(SUBTITLE_TYPE) GetType() { return ST_XYSUBPIC; };
};

