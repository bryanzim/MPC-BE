/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2015 see Authors.txt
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

class CSubPicProviderImpl : public CUnknown, public ISubPicProvider
{
protected:
	CCritSec* m_pLock;

public:
	explicit CSubPicProviderImpl(CCritSec* const pLock);
	virtual ~CSubPicProviderImpl();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// ISubPicProvider

	[[nodiscard]] STDMETHODIMP Lock();
	[[nodiscard]] STDMETHODIMP Unlock();

	STDMETHODIMP_(POSITION) GetStartPosition(const REFERENCE_TIME rt, const double fps, const bool CleanOld = false) PURE;
	STDMETHODIMP_(POSITION) GetNext(const POSITION pos) PURE;

	STDMETHODIMP_(REFERENCE_TIME) GetStart(const POSITION pos, const double fps) PURE;
	STDMETHODIMP_(REFERENCE_TIME) GetStop(const POSITION pos, const double fps) PURE;

	STDMETHODIMP Render(SubPicDesc& spd, const REFERENCE_TIME rt, const double fps, RECT& bbox) PURE;
	[[nodiscard]] STDMETHODIMP GetTextureSize([[maybe_unused]] const POSITION pos, [[maybe_unused]] SIZE& MaxTextureSize, [[maybe_unused]] SIZE& VirtualSize, [[maybe_unused]] POINT& VirtualTopLeft) { return E_NOTIMPL; };
};
