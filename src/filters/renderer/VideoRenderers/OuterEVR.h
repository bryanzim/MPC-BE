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

/// === Outer EVR
namespace DSObjects
{
	class COuterEVR
		: public CUnknown
		, public IBaseFilter
	{
		CComPtr<IUnknown> m_pEVR;
		IBaseFilter* m_pEVRBase;
		CEVRAllocatorPresenter* m_pAllocatorPresenter;

	public:
		COuterEVR(const LPCWSTR pName, const LPUNKNOWN pUnk, HRESULT& hr, CEVRAllocatorPresenter* const pAllocatorPresenter);
		~COuterEVR();

		DECLARE_IUNKNOWN;
		[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

		// IBaseFilter
		[[nodiscard]] STDMETHODIMP EnumPins(__out IEnumPins ** const ppEnum);
		[[nodiscard]] STDMETHODIMP FindPin(const LPCWSTR Id, __out  IPin ** const ppPin);
		[[nodiscard]] STDMETHODIMP QueryFilterInfo(__out  FILTER_INFO * const pInfo);
		[[nodiscard]] STDMETHODIMP JoinFilterGraph(__in_opt  IFilterGraph * const pGraph, const __in_opt  LPCWSTR pName);
		[[nodiscard]] STDMETHODIMP QueryVendorInfo(__out  LPWSTR * const pVendorInfo);
		[[nodiscard]] STDMETHODIMP Stop();
		[[nodiscard]] STDMETHODIMP Pause();
		[[nodiscard]] STDMETHODIMP Run(const REFERENCE_TIME tStart);
		[[nodiscard]] STDMETHODIMP GetState(const DWORD dwMilliSecsTimeout, __out  FILTER_STATE * const State);
		[[nodiscard]] STDMETHODIMP SetSyncSource(__in_opt IReferenceClock * const pClock);
		[[nodiscard]] STDMETHODIMP GetSyncSource(__deref_out_opt IReferenceClock ** const pClock);
		[[nodiscard]] STDMETHODIMP GetClassID(__RPC__out CLSID * const pClassID);
	};
}
