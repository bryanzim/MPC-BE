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

class CMacrovisionKicker
	: public CUnknown
	, public IKsPropertySet
{
	CComPtr<IUnknown> m_pInner;

public:
	CMacrovisionKicker(const LPCWSTR pName, const LPUNKNOWN pUnk);
	virtual ~CMacrovisionKicker();

	void SetInner(IUnknown* const pUnk);

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// IKsPropertySet
	[[nodiscard]] STDMETHODIMP Set(REFGUID PropSet, const ULONG Id, const LPVOID pInstanceData, const ULONG InstanceLength, const LPVOID pPropertyData, const ULONG DataLength);
	[[nodiscard]] STDMETHODIMP Get(REFGUID PropSet, const ULONG Id, const LPVOID pInstanceData, const ULONG InstanceLength, const LPVOID pPropertyData, const ULONG DataLength, ULONG* const pBytesReturned);
	[[nodiscard]] STDMETHODIMP QuerySupported(REFGUID PropSet, const ULONG Id, ULONG* const pTypeSupport);
};
