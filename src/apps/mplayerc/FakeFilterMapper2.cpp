/*
 * (C) 2003-2006 Gabest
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

#include "stdafx.h"
#include "FakeFilterMapper2.h"
#include <filters/renderer/VideoRenderers/MacrovisionKicker.h>
#include <ExtLib/Detours/src/detours.h>

HRESULT (__stdcall * Real_CoCreateInstance)(CONST IID& a0,
		LPUNKNOWN a1,
		DWORD a2,
		CONST IID& a3,
		LPVOID* a4)
	= CoCreateInstance;

LONG (WINAPI * Real_RegCreateKeyExA)(HKEY a0,
									 LPCSTR a1,
									 DWORD a2,
									 LPSTR a3,
									 DWORD a4,
									 REGSAM a5,
									 LPSECURITY_ATTRIBUTES a6,
									 PHKEY a7,
									 LPDWORD a8)
	= RegCreateKeyExA;

LONG (WINAPI * Real_RegCreateKeyExW)(HKEY a0,
									 LPCWSTR a1,
									 DWORD a2,
									 LPWSTR a3,
									 DWORD a4,
									 REGSAM a5,
									 LPSECURITY_ATTRIBUTES a6,
									 PHKEY a7,
									 LPDWORD a8)
	= RegCreateKeyExW;

LONG (WINAPI * Real_RegDeleteKeyA)(HKEY a0,
								   LPCSTR a1)
	= RegDeleteKeyA;

LONG (WINAPI * Real_RegDeleteKeyW)(HKEY a0,
								   LPCWSTR a1)
	= RegDeleteKeyW;

LONG (WINAPI * Real_RegDeleteValueA)(HKEY a0,
									 LPCSTR a1)
	= RegDeleteValueA;


LONG (WINAPI * Real_RegDeleteValueW)(HKEY a0,
									 LPCWSTR a1)
	= RegDeleteValueW;

LONG (WINAPI * Real_RegEnumKeyExA)(HKEY a0,
								   DWORD a1,
								   LPSTR a2,
								   LPDWORD a3,
								   LPDWORD a4,
								   LPSTR a5,
								   LPDWORD a6,
								   struct _FILETIME* a7)
	= RegEnumKeyExA;

LONG (WINAPI * Real_RegEnumKeyExW)(HKEY a0,
								   DWORD a1,
								   LPWSTR a2,
								   LPDWORD a3,
								   LPDWORD a4,
								   LPWSTR a5,
								   LPDWORD a6,
								   struct _FILETIME* a7)
	= RegEnumKeyExW;

LONG (WINAPI * Real_RegEnumValueA)(HKEY a0,
								   DWORD a1,
								   LPSTR a2,
								   LPDWORD a3,
								   LPDWORD a4,
								   LPDWORD a5,
								   LPBYTE a6,
								   LPDWORD a7)
	= RegEnumValueA;

LONG (WINAPI * Real_RegEnumValueW)(HKEY a0,
								   DWORD a1,
								   LPWSTR a2,
								   LPDWORD a3,
								   LPDWORD a4,
								   LPDWORD a5,
								   LPBYTE a6,
								   LPDWORD a7)
	= RegEnumValueW;

LONG (WINAPI * Real_RegOpenKeyExA)(HKEY a0,
								   LPCSTR a1,
								   DWORD a2,
								   REGSAM a3,
								   PHKEY a4)
	= RegOpenKeyExA;

LONG (WINAPI * Real_RegOpenKeyExW)(HKEY a0,
								   LPCWSTR a1,
								   DWORD a2,
								   REGSAM a3,
								   PHKEY a4)
	= RegOpenKeyExW;

LONG (WINAPI * Real_RegQueryInfoKeyA)(HKEY a0,
									  LPSTR a1,
									  LPDWORD a2,
									  LPDWORD a3,
									  LPDWORD a4,
									  LPDWORD a5,
									  LPDWORD a6,
									  LPDWORD a7,
									  LPDWORD a8,
									  LPDWORD a9,
									  LPDWORD a10,
									  struct _FILETIME* a11)
	= RegQueryInfoKeyA;

LONG (WINAPI * Real_RegQueryInfoKeyW)(HKEY a0,
									  LPWSTR a1,
									  LPDWORD a2,
									  LPDWORD a3,
									  LPDWORD a4,
									  LPDWORD a5,
									  LPDWORD a6,
									  LPDWORD a7,
									  LPDWORD a8,
									  LPDWORD a9,
									  LPDWORD a10,
									  struct _FILETIME* a11)
	= RegQueryInfoKeyW;

LONG (WINAPI * Real_RegQueryValueExA)(HKEY a0,
									  LPCSTR a1,
									  LPDWORD a2,
									  LPDWORD a3,
									  LPBYTE a4,
									  LPDWORD a5)
	= RegQueryValueExA;

LONG (WINAPI * Real_RegQueryValueExW)(HKEY a0,
									  LPCWSTR a1,
									  LPDWORD a2,
									  LPDWORD a3,
									  LPBYTE a4,
									  LPDWORD a5)
	= RegQueryValueExW;

LONG (WINAPI * Real_RegSetValueExA)(HKEY a0,
									LPCSTR a1,
									DWORD a2,
									DWORD a3,
									const BYTE* a4,
									DWORD a5)
	= RegSetValueExA;

LONG (WINAPI * Real_RegSetValueExW)(HKEY a0,
									LPCWSTR a1,
									DWORD a2,
									DWORD a3,
									const BYTE* a4,
									DWORD a5)
	= RegSetValueExW;

LONG (WINAPI * Real_RegCloseKey)(HKEY a0)
	= RegCloseKey;

LONG (WINAPI * Real_RegFlushKey)(HKEY a0)
	= RegFlushKey;

LONG (WINAPI * Real_RegCreateKeyA)(HKEY a0, LPCSTR a1, PHKEY a2)
	= RegCreateKeyA;

LONG (WINAPI * Real_RegCreateKeyW)(HKEY a0, LPCWSTR a1, PHKEY a2)
	= RegCreateKeyW;

LONG (WINAPI * Real_RegOpenKeyA)(HKEY a0, LPCSTR a1, PHKEY a2)
	= RegOpenKeyA;

LONG (WINAPI * Real_RegOpenKeyW)(HKEY a0, LPCWSTR a1, PHKEY a2)
	= RegOpenKeyW;

LONG (WINAPI * Real_RegQueryValueA)(HKEY a0, LPCSTR a1, LPSTR a2, PLONG a3)
	= RegQueryValueA;

LONG (WINAPI * Real_RegQueryValueW)(HKEY a0, LPCWSTR a1, LPWSTR a2, PLONG a3)
	= RegQueryValueW;

LONG (WINAPI * Real_RegSetValueW)(HKEY a0, LPCWSTR a1, DWORD a2, LPCWSTR a3, DWORD a4)
	= RegSetValueW;

LONG (WINAPI * Real_RegSetValueA)(HKEY a0, LPCSTR a1, DWORD a2, LPCSTR a3, DWORD a4)
	= RegSetValueA;

HRESULT WINAPI Mine_CoCreateInstance(IN REFCLSID rclsid, IN LPUNKNOWN pUnkOuter,
									 IN const DWORD dwClsContext, IN REFIID riid, OUT LPVOID FAR* const ppv)
{
	if (CFilterMapper2::m_pFilterMapper2) {
		CheckPointer(ppv, E_POINTER);

		if (rclsid == CLSID_FilterMapper) {
			ASSERT(0);
			return REGDB_E_CLASSNOTREG; // sorry...
		}

		if (rclsid == CLSID_FilterMapper2) {
			if (pUnkOuter) {
				return CLASS_E_NOAGGREGATION;
			}

			if (riid == __uuidof(IUnknown)) {
				CFilterMapper2::m_pFilterMapper2->AddRef();
				*ppv = reinterpret_cast<IUnknown*>(CFilterMapper2::m_pFilterMapper2);
				return S_OK;
			} else if (riid == __uuidof(IFilterMapper2)) {
				CFilterMapper2::m_pFilterMapper2->AddRef();
				*ppv = reinterpret_cast<IFilterMapper2*>(CFilterMapper2::m_pFilterMapper2);
				return S_OK;
			} else {
				return E_NOINTERFACE;
			}
		}
	}
	/*	else
		{
			if (rclsid == CLSID_FilterMapper2)
			{
				CFilterMapper2* pFM2 = DNew CFilterMapper2(true, false, pUnkOuter);
				CComPtr<IUnknown> pUnk = (IUnknown*)pFM2;
				return pUnk->QueryInterface(riid, ppv);
			}
		}
	*/
	if (!pUnkOuter)
		{ if ((rclsid == CLSID_VideoMixingRenderer) || (rclsid == CLSID_VideoMixingRenderer9)
				|| (rclsid == CLSID_VideoRenderer) || (rclsid == CLSID_VideoRendererDefault)
				|| (rclsid == CLSID_OverlayMixer)) { // || rclsid == CLSID_OverlayMixer2 - where is this declared?)
			CMacrovisionKicker* const pMK{ DNew CMacrovisionKicker(L"CMacrovisionKicker", nullptr) };
			const CComPtr<IUnknown> pUnk{ reinterpret_cast<IUnknown*>(const_cast<void*>(static_cast<const void*>(reinterpret_cast<INonDelegatingUnknown*>(const_cast<void*>(static_cast<const void*>(pMK)))))) };
			CComPtr<IUnknown> pInner;
			HRESULT hr;
			if (SUCCEEDED(hr = Real_CoCreateInstance(rclsid, pUnk, dwClsContext, IID_PPV_ARGS(&pInner)))) {
				pMK->SetInner(pInner);
				return pUnk->QueryInterface(riid, ppv);
			}
		} }

	return Real_CoCreateInstance(rclsid, pUnkOuter, dwClsContext, riid, ppv);
}

#define FAKEHKEY reinterpret_cast<HKEY>(static_cast<std::uintptr_t>(0x12345678U))

LONG WINAPI Mine_RegCloseKey(const HKEY a0)
{
	if (CFilterMapper2::m_pFilterMapper2 && (a0 == FAKEHKEY)) {
		return ERROR_SUCCESS;
	}
	return Real_RegCloseKey(a0);
}

LONG WINAPI Mine_RegFlushKey(const HKEY a0)
{
	if (CFilterMapper2::m_pFilterMapper2 && (a0 == FAKEHKEY)) {
		return ERROR_SUCCESS;
	}
	return Real_RegFlushKey(a0);
}

LONG WINAPI Mine_RegCreateKeyA(const HKEY a0, const LPCSTR a1, PHKEY a2)
{
	if (CFilterMapper2::m_pFilterMapper2) {
		*a2 = FAKEHKEY;
		return ERROR_SUCCESS;
	}
	return Real_RegCreateKeyA(a0, a1, a2);
}

LONG WINAPI Mine_RegCreateKeyW(const HKEY a0, const LPCWSTR a1, PHKEY a2)
{
	if (CFilterMapper2::m_pFilterMapper2) {
		*a2 = FAKEHKEY;
		return ERROR_SUCCESS;
	}
	return Real_RegCreateKeyW(a0, a1, a2);
}

LONG WINAPI Mine_RegCreateKeyExA(const HKEY a0, const LPCSTR a1, const DWORD a2, const LPSTR a3, const DWORD a4, const REGSAM a5, const LPSECURITY_ATTRIBUTES a6, PHKEY a7, const LPDWORD a8)
{
	if (CFilterMapper2::m_pFilterMapper2) {
		*a7 = FAKEHKEY;
		return ERROR_SUCCESS;
	}
	return Real_RegCreateKeyExA(a0, a1, a2, a3, a4, a5, a6, a7, a8);
}

LONG WINAPI Mine_RegCreateKeyExW(const HKEY a0, const LPCWSTR a1, const DWORD a2, const LPWSTR a3, const DWORD a4, const REGSAM a5, const LPSECURITY_ATTRIBUTES a6, PHKEY a7, const LPDWORD a8)
{
	if (CFilterMapper2::m_pFilterMapper2) {
		*a7 = FAKEHKEY;
		return ERROR_SUCCESS;
	}
	return Real_RegCreateKeyExW(a0, a1, a2, a3, a4, a5, a6, a7, a8);
}

LONG WINAPI Mine_RegDeleteKeyA(const HKEY a0, const LPCSTR a1)
{
	// (ULONG_PTR)a0 >= 0x80000000 will catch all attempts to use a predefined HKEY directly
	if (CFilterMapper2::m_pFilterMapper2 && ((a0 == FAKEHKEY) || (reinterpret_cast<ULONG_PTR>(a0) >= 0x80000000))) {
		return ERROR_SUCCESS;
	}
	return Real_RegDeleteKeyA(a0, a1);
}

LONG WINAPI Mine_RegDeleteKeyW(const HKEY a0, const LPCWSTR a1)
{
	// (ULONG_PTR)a0 >= 0x80000000 will catch all attempts to use a predefined HKEY directly
	if (CFilterMapper2::m_pFilterMapper2 && ((a0 == FAKEHKEY) || (reinterpret_cast<ULONG_PTR>(a0) >= 0x80000000))) {
		return ERROR_SUCCESS;
	}
	return Real_RegDeleteKeyW(a0, a1);
}

LONG WINAPI Mine_RegDeleteValueA(const HKEY a0, const LPCSTR a1)
{
	// (ULONG_PTR)a0 >= 0x80000000 will catch all attempts to use a predefined HKEY directly
	if (CFilterMapper2::m_pFilterMapper2 && ((a0 == FAKEHKEY) || (reinterpret_cast<ULONG_PTR>(a0) >= 0x80000000))) {
		return ERROR_SUCCESS;
	}
	return Real_RegDeleteValueA(a0, a1);
}

LONG WINAPI Mine_RegDeleteValueW(const HKEY a0, const LPCWSTR a1)
{
	// (ULONG_PTR)a0 >= 0x80000000 will catch all attempts to use a predefined HKEY directly
	if (CFilterMapper2::m_pFilterMapper2 && ((a0 == FAKEHKEY) || (reinterpret_cast<ULONG_PTR>(a0) >= 0x80000000))) {
		return ERROR_SUCCESS;
	}
	return Real_RegDeleteValueW(a0, a1);
}

LONG WINAPI Mine_RegEnumKeyExA(const HKEY a0, const DWORD a1, const LPSTR a2, const LPDWORD a3, const LPDWORD a4, const LPSTR a5, const LPDWORD a6, struct _FILETIME* const a7)
{
	if (CFilterMapper2::m_pFilterMapper2 && (a0 == FAKEHKEY)) {
		return ERROR_NO_MORE_ITEMS;
	}
	return Real_RegEnumKeyExA(a0, a1, a2, a3, a4, a5, a6, a7);
}

LONG WINAPI Mine_RegEnumKeyExW(const HKEY a0, const DWORD a1, const LPWSTR a2, const LPDWORD a3, const LPDWORD a4, const LPWSTR a5, const LPDWORD a6, struct _FILETIME* const a7)
{
	if (CFilterMapper2::m_pFilterMapper2 && (a0 == FAKEHKEY)) {
		return ERROR_NO_MORE_ITEMS;
	}
	return Real_RegEnumKeyExW(a0, a1, a2, a3, a4, a5, a6, a7);
}

LONG WINAPI Mine_RegEnumValueA(const HKEY a0, const DWORD a1, const LPSTR a2, const LPDWORD a3, const LPDWORD a4, const LPDWORD a5, const LPBYTE a6, const LPDWORD a7)
{
	if (CFilterMapper2::m_pFilterMapper2 && (a0 == FAKEHKEY)) {
		return ERROR_NO_MORE_ITEMS;
	}
	return Real_RegEnumValueA(a0, a1, a2, a3, a4, a5, a6, a7);
}

LONG WINAPI Mine_RegEnumValueW(const HKEY a0, const DWORD a1, const LPWSTR a2, const LPDWORD a3, const LPDWORD a4, const LPDWORD a5, const LPBYTE a6, const LPDWORD a7)
{
	if (CFilterMapper2::m_pFilterMapper2 && (a0 == FAKEHKEY)) {
		return ERROR_NO_MORE_ITEMS;
	}
	return Real_RegEnumValueW(a0, a1, a2, a3, a4, a5, a6, a7);
}

LONG WINAPI Mine_RegOpenKeyA(const HKEY a0, const LPCSTR a1, PHKEY a2)
{
	if (CFilterMapper2::m_pFilterMapper2) {
		*a2 = FAKEHKEY;
		return ERROR_SUCCESS;
	}
	return Real_RegOpenKeyA(a0, a1, a2);
}

LONG WINAPI Mine_RegOpenKeyW(const HKEY a0, const LPCWSTR a1, PHKEY a2)
{
	if (CFilterMapper2::m_pFilterMapper2) {
		*a2 = FAKEHKEY;
		return ERROR_SUCCESS;
	}
	return Real_RegOpenKeyW(a0, a1, a2);
}

LONG WINAPI Mine_RegOpenKeyExA(const HKEY a0, const LPCSTR a1, const DWORD a2, const REGSAM a3, PHKEY a4)
{
	if (CFilterMapper2::m_pFilterMapper2 && (a3&(KEY_SET_VALUE|KEY_CREATE_SUB_KEY))) {
		*a4 = FAKEHKEY;
		return ERROR_SUCCESS;
	}
	return Real_RegOpenKeyExA(a0, a1, a2, a3, a4);
}

LONG WINAPI Mine_RegOpenKeyExW(const HKEY a0, const LPCWSTR a1, const DWORD a2, const REGSAM a3, PHKEY a4)
{
	if (CFilterMapper2::m_pFilterMapper2 && (a3&(KEY_SET_VALUE|KEY_CREATE_SUB_KEY))) {
		*a4 = FAKEHKEY;
		return ERROR_SUCCESS;
	}
	return Real_RegOpenKeyExW(a0, a1, a2, a3, a4);
}

LONG WINAPI Mine_RegQueryInfoKeyA(const HKEY a0, const LPSTR a1, const LPDWORD a2, const LPDWORD a3, const LPDWORD a4, const LPDWORD a5, const LPDWORD a6, const LPDWORD a7, const LPDWORD a8, const LPDWORD a9, const LPDWORD a10, struct _FILETIME* const a11)
{
	if (CFilterMapper2::m_pFilterMapper2 && (a0 == FAKEHKEY)) {
		return ERROR_INVALID_HANDLE;
	}
	return Real_RegQueryInfoKeyA(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11);
}

LONG WINAPI Mine_RegQueryInfoKeyW(const HKEY a0, const LPWSTR a1, const LPDWORD a2, const LPDWORD a3, const LPDWORD a4, const LPDWORD a5, const LPDWORD a6, const LPDWORD a7, const LPDWORD a8, const LPDWORD a9, const LPDWORD a10, struct _FILETIME* const a11)
{
	if (CFilterMapper2::m_pFilterMapper2 && (a0 == FAKEHKEY)) {
		return ERROR_INVALID_HANDLE;
	}
	return Real_RegQueryInfoKeyW(a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11);
}

LONG WINAPI Mine_RegQueryValueA(const HKEY a0, const LPCSTR a1, const LPSTR a2, PLONG a3)
{
	if (CFilterMapper2::m_pFilterMapper2 && (a0 == FAKEHKEY)) {
		*a3 = 0;
		return ERROR_SUCCESS;
	}
	return Real_RegQueryValueA(a0, a1, a2, a3);
}

LONG WINAPI Mine_RegQueryValueW(const HKEY a0, const LPCWSTR a1, const LPWSTR a2, PLONG a3)
{
	if (CFilterMapper2::m_pFilterMapper2 && (a0 == FAKEHKEY)) {
		*a3 = 0;
		return ERROR_SUCCESS;
	}
	return Real_RegQueryValueW(a0, a1, a2, a3);
}

LONG WINAPI Mine_RegQueryValueExA(const HKEY a0, const LPCSTR a1, const LPDWORD a2, const LPDWORD a3, const LPBYTE a4, LPDWORD a5)
{
	if (CFilterMapper2::m_pFilterMapper2 && (a0 == FAKEHKEY)) {
		*a5 = 0;
		return ERROR_SUCCESS;
	}
	return Real_RegQueryValueExA(a0, a1, a2, a3, a4, a5);
}

LONG WINAPI Mine_RegQueryValueExW(const HKEY a0, const LPCWSTR a1, const LPDWORD a2, const LPDWORD a3, const LPBYTE a4, LPDWORD a5)
{
	if (CFilterMapper2::m_pFilterMapper2 && (a0 == FAKEHKEY)) {
		*a5 = 0;
		return ERROR_SUCCESS;
	}
	return Real_RegQueryValueExW(a0, a1, a2, a3, a4, a5);
}

LONG WINAPI Mine_RegSetValueA(const HKEY a0, const LPCSTR a1, const DWORD a2, const LPCSTR a3, const DWORD a4)
{
	// (ULONG_PTR)a0 >= 0x80000000 will catch all attempts to use a predefined HKEY directly
	if (CFilterMapper2::m_pFilterMapper2 && ((a0 == FAKEHKEY) || (reinterpret_cast<ULONG_PTR>(a0) >= 0x80000000))) {
		return ERROR_SUCCESS;
	}
	return Real_RegSetValueA(a0, a1, a2, a3, a4);
}

LONG WINAPI Mine_RegSetValueW(const HKEY a0, const LPCWSTR a1, const DWORD a2, const LPCWSTR a3, const DWORD a4)
{
	// (ULONG_PTR)a0 >= 0x80000000 will catch all attempts to use a predefined HKEY directly
	if (CFilterMapper2::m_pFilterMapper2 && ((a0 == FAKEHKEY) || (reinterpret_cast<ULONG_PTR>(a0) >= 0x80000000))) {
		return ERROR_SUCCESS;
	}
	return Real_RegSetValueW(a0, a1, a2, a3, a4);
}

LONG WINAPI Mine_RegSetValueExA(const HKEY a0, const LPCSTR a1, const DWORD a2, const DWORD a3, const BYTE* const a4, const DWORD a5)
{
	// (ULONG_PTR)a0 >= 0x80000000 will catch all attempts to use a predefined HKEY directly
	if (CFilterMapper2::m_pFilterMapper2 && ((a0 == FAKEHKEY) || (reinterpret_cast<ULONG_PTR>(a0) >= 0x80000000))) {
		return ERROR_SUCCESS;
	}
	return Real_RegSetValueExA(a0, a1, a2, a3, a4, a5);
}

LONG WINAPI Mine_RegSetValueExW(const HKEY a0, const LPCWSTR a1, const DWORD a2, const DWORD a3, const BYTE* const a4, const DWORD a5)
{
	// (ULONG_PTR)a0 >= 0x80000000 will catch all attempts to use a predefined HKEY directly
	if (CFilterMapper2::m_pFilterMapper2 && ((a0 == FAKEHKEY) || (reinterpret_cast<ULONG_PTR>(a0) >= 0x80000000))) {
		return ERROR_SUCCESS;
	}
	return Real_RegSetValueExW(a0, a1, a2, a3, a4, a5);
}

//
// CFilterMapper2
//

IFilterMapper2* CFilterMapper2::m_pFilterMapper2 = nullptr;

bool CFilterMapper2::fInitialized = false;

void CFilterMapper2::Init() {
	if (!fInitialized) {
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_CoCreateInstance)), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_CoCreateInstance))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegCloseKey)),      reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegCloseKey))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegFlushKey)),      reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegFlushKey))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegCreateKeyA)),    reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegCreateKeyA))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegCreateKeyW)),    reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegCreateKeyW))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegCreateKeyExA)),  reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegCreateKeyExA))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegCreateKeyExW)),  reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegCreateKeyExW))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegDeleteKeyA)),    reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegDeleteKeyA))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegDeleteKeyW)),    reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegDeleteKeyW))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegDeleteValueA)),  reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegDeleteValueA))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegDeleteValueW)),  reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegDeleteValueW))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegEnumKeyExA)),    reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegEnumKeyExA))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegEnumKeyExW)),    reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegEnumKeyExW))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegEnumValueA)),    reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegEnumValueA))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegEnumValueW)),    reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegEnumValueW))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegOpenKeyA)),      reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegOpenKeyA))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegOpenKeyW)),      reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegOpenKeyW))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegOpenKeyExA)),    reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegOpenKeyExA))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegOpenKeyExW)),    reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegOpenKeyExW))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegQueryInfoKeyA)), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegQueryInfoKeyA))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegQueryInfoKeyW)), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegQueryInfoKeyW))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegQueryValueA)),   reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegQueryValueA))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegQueryValueW)),   reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegQueryValueW))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegQueryValueExA)), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegQueryValueExA))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegQueryValueExW)), reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegQueryValueExW))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegSetValueA)),     reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegSetValueA))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegSetValueW)),     reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegSetValueW))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegSetValueExA)),   reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegSetValueExA))));
		DetourAttach(&const_cast<PVOID&>(reinterpret_cast<const PVOID&>(Real_RegSetValueExW)),   reinterpret_cast<PVOID>(const_cast<void*>(static_cast<const void*>(Mine_RegSetValueExW))));

		fInitialized = true;
	}
}

CFilterMapper2::CFilterMapper2(const bool fRefCounted, const bool fAllowUnreg, const LPUNKNOWN pUnkOuter)
	: CUnknown{L"CFilterMapper2", pUnkOuter}
	, m_fRefCounted{fRefCounted}
	, m_fAllowUnreg{fAllowUnreg}
{
	m_cRef = fRefCounted ? 0 : 1;

	Init();

	HRESULT hr{ static_cast<HRESULT>(Real_CoCreateInstance(CLSID_FilterMapper2, reinterpret_cast<IUnknown*>(const_cast<void*>(static_cast<const void*>(reinterpret_cast<INonDelegatingUnknown*>(const_cast<void*>(static_cast<const void*>(this)))))), CLSCTX_ALL, IID_PPV_ARGS(&m_pFM2))) };
	if (FAILED(hr) || !m_pFM2) {
		ASSERT(0);
		return;
	}
}

[[nodiscard]] STDMETHODIMP CFilterMapper2::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	if (riid == __uuidof(IFilterMapper2)) {
		return GetInterface(reinterpret_cast<IFilterMapper2*>(const_cast<void*>(static_cast<const void*>(this))), ppv);
	}

	const HRESULT hr{ static_cast<HRESULT>(m_pFM2 ? m_pFM2->QueryInterface(riid, ppv) : E_NOINTERFACE) };

	return
		SUCCEEDED(hr) ? hr :
		__super::NonDelegatingQueryInterface(riid, ppv);
}

void CFilterMapper2::Register(const CString& path) {
	// Load filter
	if (HMODULE h{ LoadLibraryExW(path, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH) }) {
		using PDllRegisterServer = HRESULT (__stdcall *)();
		if (PDllRegisterServer p{ reinterpret_cast<PDllRegisterServer>(::GetProcAddress(h, "DllRegisterServer")) }) {
			ASSERT(CFilterMapper2::m_pFilterMapper2 == nullptr);

			CFilterMapper2::m_pFilterMapper2 = this;
			m_path = path;
			p();
			m_path.Empty();
			CFilterMapper2::m_pFilterMapper2 = nullptr;
		}

		::FreeLibrary(h);
	}
}

// IFilterMapper2

[[nodiscard]] STDMETHODIMP CFilterMapper2::CreateCategory(REFCLSID clsidCategory, const DWORD dwCategoryMerit, const LPCWSTR Description) {
	if (!m_path.IsEmpty()) {
		return S_OK;
	} else if (CComQIPtr<IFilterMapper2> pFM2{ m_pFM2.p }) {
		return pFM2->CreateCategory(clsidCategory, dwCategoryMerit, Description);
	}

	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CFilterMapper2::UnregisterFilter(const CLSID* const pclsidCategory, const OLECHAR* const szInstance, REFCLSID Filter){
	if (!m_path.IsEmpty()) {
		return S_OK;
	} else if (CComQIPtr<IFilterMapper2> pFM2{ m_pFM2.p }) {
		return m_fAllowUnreg
			   ? pFM2->UnregisterFilter(pclsidCategory, szInstance, Filter)
			   : S_OK;
	}

	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CFilterMapper2::RegisterFilter(REFCLSID clsidFilter, const LPCWSTR Name, IMoniker** const ppMoniker, const CLSID* const pclsidCategory, const OLECHAR* const szInstance, const REGFILTER2* const prf2){
	if (!m_path.IsEmpty()) {
		auto& f{ m_filters.emplace_back(DNew FilterOverride) };
		f->type      = FilterOverride::EXTERNAL;
		f->path      = m_path;
		f->name      = Name;
		f->clsid     = clsidFilter;
		f->dwMerit   = prf2->dwMerit;
		f->iLoadType = FilterOverride::MERIT;

		if (prf2->dwVersion == 1) {
			for (ULONG i{ 0U }; i < prf2->cPins; ++i) {
				const REGFILTERPINS& rgPin{ prf2->rgPins[i] };
				if (rgPin.bOutput) {
					continue;
				}

				for (UINT j{ 0U }; j < rgPin.nMediaTypes; ++j) {
					if (!rgPin.lpMediaType[j].clsMajorType || !rgPin.lpMediaType[j].clsMinorType) {
						break;
					}
					f->guids.emplace_back(*rgPin.lpMediaType[j].clsMajorType);
					f->guids.emplace_back(*rgPin.lpMediaType[j].clsMinorType);
				}
			}
		} else if (prf2->dwVersion == 2) {
			for (ULONG i{ 0U }; i < prf2->cPins2; ++i) {
				const REGFILTERPINS2& rgPin{ prf2->rgPins2[i] };
				if (rgPin.dwFlags&REG_PINFLAG_B_OUTPUT) {
					continue;
				}

				for (UINT j{ 0U }; j < rgPin.nMediaTypes; ++j) {
					if (!rgPin.lpMediaType[j].clsMajorType || !rgPin.lpMediaType[j].clsMinorType) {
						break;
					}
					f->guids.emplace_back(*rgPin.lpMediaType[j].clsMajorType);
					f->guids.emplace_back(*rgPin.lpMediaType[j].clsMinorType);
				}
			}
		}

		return S_OK;
	} else if (CComQIPtr<IFilterMapper2> pFM2{ m_pFM2.p }) {
		return pFM2->RegisterFilter(clsidFilter, Name, ppMoniker, pclsidCategory, szInstance, prf2);
	}

	return E_NOTIMPL;
}

[[nodiscard]] STDMETHODIMP CFilterMapper2::EnumMatchingFilters(IEnumMoniker** const ppEnum, const DWORD dwFlags, const BOOL bExactMatch, const DWORD dwMerit,
		const BOOL bInputNeeded, const DWORD cInputTypes, const GUID* const pInputTypes, const REGPINMEDIUM* const pMedIn, const CLSID* const pPinCategoryIn, const BOOL bRender,
		const BOOL bOutputNeeded, const DWORD cOutputTypes, const GUID* const pOutputTypes, const REGPINMEDIUM* const pMedOut, const CLSID* const pPinCategoryOut){
	if (CComQIPtr<IFilterMapper2> pFM2{ m_pFM2.p }) {
		pFM2->EnumMatchingFilters(ppEnum, dwFlags, bExactMatch, dwMerit,
								  bInputNeeded, cInputTypes, pInputTypes, pMedIn, pPinCategoryIn, bRender,
								  bOutputNeeded, cOutputTypes, pOutputTypes, pMedOut, pPinCategoryOut);
	}

	return E_NOTIMPL;
}
