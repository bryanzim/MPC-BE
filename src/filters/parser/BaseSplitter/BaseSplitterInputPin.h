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

#include "AsyncReader.h"

class CBaseSplitterFilter;

class CBaseSplitterInputPin
	: public CBasePin
{
protected:
	CComQIPtr<IAsyncReader> m_pAsyncReader;

public:
	CBaseSplitterInputPin(const LPCWSTR pName, CBaseSplitterFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
	virtual ~CBaseSplitterInputPin();

	[[nodiscard]] HRESULT GetAsyncReader(IAsyncReader** const ppAsyncReader) const;

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);

	[[nodiscard]] HRESULT CheckConnect(IPin* const pPin);
	[[nodiscard]] HRESULT BreakConnect();
	[[nodiscard]] HRESULT CompleteConnect(IPin* const pPin);

	[[nodiscard]] STDMETHODIMP BeginFlush();
	[[nodiscard]] STDMETHODIMP EndFlush();
};
