/*
 * (C) 2017-2024 see Authors.txt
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

#include <FilterInterfaces.h>

class CExFilterInfoImpl : public IExFilterInfo
{
	[[nodiscard]] STDMETHODIMP GetPropertyInt([[maybe_unused]] const LPCSTR field, [[maybe_unused]] int    * const value) { return E_NOTIMPL; };
	[[nodiscard]] STDMETHODIMP GetPropertyString([[maybe_unused]] const LPCSTR field, [[maybe_unused]] LPWSTR * const value, [[maybe_unused]] unsigned * const chars) { return E_NOTIMPL; };
	[[nodiscard]] STDMETHODIMP GetPropertyBin([[maybe_unused]] const LPCSTR field, [[maybe_unused]] LPVOID * const value, [[maybe_unused]] unsigned * const size ) { return E_NOTIMPL; };
};

class CExFilterConfigImpl : public IExFilterConfig
{
	[[nodiscard]] STDMETHODIMP Flt_GetBool([[maybe_unused]] const LPCSTR field, [[maybe_unused]] bool    * const value) { return E_NOTIMPL; };
	[[nodiscard]] STDMETHODIMP Flt_GetInt([[maybe_unused]] const LPCSTR field, [[maybe_unused]] int     * const value) { return E_NOTIMPL; };
	[[nodiscard]] STDMETHODIMP Flt_GetInt64([[maybe_unused]] const LPCSTR field, [[maybe_unused]] __int64 * const value) { return E_NOTIMPL; };
	[[nodiscard]] STDMETHODIMP Flt_GetDouble([[maybe_unused]] const LPCSTR field, [[maybe_unused]] double  * const value) { return E_NOTIMPL; };
	[[nodiscard]] STDMETHODIMP Flt_GetString([[maybe_unused]] const LPCSTR field, [[maybe_unused]] LPWSTR  * const value, [[maybe_unused]] unsigned * const chars) { return E_NOTIMPL; };
	[[nodiscard]] STDMETHODIMP Flt_GetBin([[maybe_unused]] const LPCSTR field, [[maybe_unused]] LPVOID  * const value, [[maybe_unused]] unsigned * const size ) { return E_NOTIMPL; };

	[[nodiscard]] STDMETHODIMP Flt_SetBool([[maybe_unused]] const LPCSTR field, [[maybe_unused]] const bool value) { return E_NOTIMPL; };
	[[nodiscard]] STDMETHODIMP Flt_SetInt([[maybe_unused]] const LPCSTR field, [[maybe_unused]] const int value) { return E_NOTIMPL; };
	[[nodiscard]] STDMETHODIMP Flt_SetInt64([[maybe_unused]] const LPCSTR field, [[maybe_unused]] const __int64 value) { return E_NOTIMPL; };
	[[nodiscard]] STDMETHODIMP Flt_SetDouble([[maybe_unused]] const LPCSTR field, [[maybe_unused]] const double value) { return E_NOTIMPL; };
	[[nodiscard]] STDMETHODIMP Flt_SetString([[maybe_unused]] const LPCSTR field, [[maybe_unused]] const LPWSTR value, [[maybe_unused]] const int chars) { return E_NOTIMPL; };
	[[nodiscard]] STDMETHODIMP Flt_SetBin([[maybe_unused]] const LPCSTR field, [[maybe_unused]] const LPVOID value, [[maybe_unused]] const int size ) { return E_NOTIMPL; };
};
