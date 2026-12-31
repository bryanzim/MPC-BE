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

#include "stdafx.h"
#include "AllocatorCommon.h"
#include "EVRAllocatorPresenter.h"
#include "OuterEVR.h"

using namespace DSObjects;

COuterEVR::COuterEVR(const LPCWSTR pName, const LPUNKNOWN pUnk, HRESULT& hr, CEVRAllocatorPresenter* const pAllocatorPresenter)
	: CUnknown{pName, pUnk}
{
	hr = m_pEVR.CoCreateInstance(CLSID_EnhancedVideoRenderer, GetOwner());
	const CComQIPtr<IBaseFilter> pEVRBase{m_pEVR};
	m_pEVRBase = pEVRBase; // Don't keep a second reference on the EVR filter
	m_pAllocatorPresenter = pAllocatorPresenter;
}

COuterEVR::~COuterEVR()
{
}

[[nodiscard]] STDMETHODIMP COuterEVR::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	HRESULT hr;

	if (riid == __uuidof(IBaseFilter)) {
		return GetInterface(reinterpret_cast<IBaseFilter*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	}
	if (riid == __uuidof(IMediaFilter)) {
		return GetInterface(reinterpret_cast<IMediaFilter*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	}
	if (riid == __uuidof(IPersist)) {
		return GetInterface(reinterpret_cast<IPersist*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	}

	hr = m_pEVR ? m_pEVR->QueryInterface(riid, ppv) : E_NOINTERFACE;
	if (m_pEVR && FAILED(hr)) {
		hr = m_pAllocatorPresenter ? m_pAllocatorPresenter->QueryInterface(riid, ppv) : E_NOINTERFACE;
	}

	return SUCCEEDED(hr) ? hr : __super::NonDelegatingQueryInterface(riid, ppv);
}

[[nodiscard]] STDMETHODIMP COuterEVR::EnumPins(__out  IEnumPins** const ppEnum){
	if (m_pEVRBase) {
		return m_pEVRBase->EnumPins(ppEnum);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP COuterEVR::FindPin(const LPCWSTR Id, __out  IPin** const ppPin){
	if (m_pEVRBase) {
		return m_pEVRBase->FindPin(Id, ppPin);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP COuterEVR::QueryFilterInfo(__out  FILTER_INFO* const pInfo){
	if (m_pEVRBase) {
		return m_pEVRBase->QueryFilterInfo(pInfo);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP COuterEVR::JoinFilterGraph(__in_opt  IFilterGraph* const pGraph, const __in_opt  LPCWSTR pName){
	if (m_pEVRBase) {
		return m_pEVRBase->JoinFilterGraph(pGraph, pName);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP COuterEVR::QueryVendorInfo(__out  LPWSTR* const pVendorInfo){
	if (m_pEVRBase) {
		return m_pEVRBase->QueryVendorInfo(pVendorInfo);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP COuterEVR::Stop() {
	if (m_pEVRBase) {
		return m_pEVRBase->Stop();
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP COuterEVR::Pause() {
	if (m_pEVRBase) {
		return m_pEVRBase->Pause();
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP COuterEVR::Run(const REFERENCE_TIME tStart) {
	if (m_pEVRBase) {
		return m_pEVRBase->Run(tStart);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP COuterEVR::GetState(const DWORD dwMilliSecsTimeout, __out  FILTER_STATE* const State){
	HRESULT ReturnValue;
	if (m_pAllocatorPresenter->GetState(dwMilliSecsTimeout, State, ReturnValue)) {
		return ReturnValue;
	}
	if (m_pEVRBase) {
		return m_pEVRBase->GetState(dwMilliSecsTimeout, State);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP COuterEVR::SetSyncSource(__in_opt  IReferenceClock* const pClock){
	if (m_pEVRBase) {
		return m_pEVRBase->SetSyncSource(pClock);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP COuterEVR::GetSyncSource(__deref_out_opt  IReferenceClock** const pClock){
	if (m_pEVRBase) {
		return m_pEVRBase->GetSyncSource(pClock);
	}
	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP COuterEVR::GetClassID(__RPC__out CLSID* const pClassID){
	if (m_pEVRBase) {
		return m_pEVRBase->GetClassID(pClassID);
	}
	return E_NOTIMPL;
}
