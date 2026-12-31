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

#include "stdafx.h"
#include "MacrovisionKicker.h"


//
// CMacrovisionKicker
//

CMacrovisionKicker::CMacrovisionKicker(const LPCWSTR pName, const LPUNKNOWN pUnk)
	: CUnknown{pName, pUnk}
{
}

CMacrovisionKicker::~CMacrovisionKicker()
{
}

void CMacrovisionKicker::SetInner(IUnknown* const pUnk) {
	m_pInner = pUnk;
}

[[nodiscard]] STDMETHODIMP CMacrovisionKicker::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	if (riid == __uuidof(IUnknown)) {
		return __super::NonDelegatingQueryInterface(riid, ppv);
	}
	if ((riid == __uuidof(IKsPropertySet)) && (CComQIPtr<IKsPropertySet>(m_pInner))) {
		return GetInterface(reinterpret_cast<IKsPropertySet*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	}

	const HRESULT hr{ static_cast<HRESULT>(m_pInner ? m_pInner->QueryInterface(riid, ppv) : E_NOINTERFACE) };

	return SUCCEEDED(hr) ? hr : __super::NonDelegatingQueryInterface(riid, ppv);
}

// IKsPropertySet

[[nodiscard]] STDMETHODIMP CMacrovisionKicker::Set(REFGUID PropSet, const ULONG Id, const LPVOID pInstanceData, const ULONG InstanceLength, const LPVOID pPropertyData, const ULONG DataLength) {
	if (CComQIPtr<IKsPropertySet> pKsPS{ m_pInner.p }) {
		if ((PropSet == AM_KSPROPSETID_CopyProt) && ((Id == AM_PROPERTY_COPY_MACROVISION))
				/*&& DataLength == 4 && *(DWORD*)pPropertyData*/) {
			DLog(L"Oops, no-no-no, no macrovision please");
			return S_OK;
		}

		return pKsPS->Set(PropSet, Id, pInstanceData, InstanceLength, pPropertyData, DataLength);
	}

	return E_UNEXPECTED;
}

[[nodiscard]] STDMETHODIMP CMacrovisionKicker::Get(REFGUID PropSet, const ULONG Id, const LPVOID pInstanceData, const ULONG InstanceLength, const LPVOID pPropertyData, const ULONG DataLength, ULONG* const pBytesReturned){
	if (CComQIPtr<IKsPropertySet> pKsPS{ m_pInner.p }) {
		return pKsPS->Get(PropSet, Id, pInstanceData, InstanceLength, pPropertyData, DataLength, pBytesReturned);
	}

	return E_UNEXPECTED;
}

[[nodiscard]] STDMETHODIMP CMacrovisionKicker::QuerySupported(REFGUID PropSet, const ULONG Id, ULONG* const pTypeSupport){
	if (CComQIPtr<IKsPropertySet> pKsPS{ m_pInner.p }) {
		return pKsPS->QuerySupported(PropSet, Id, pTypeSupport);
	}

	return E_UNEXPECTED;
}
