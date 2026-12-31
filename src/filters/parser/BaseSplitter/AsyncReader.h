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

#pragma once

#include "MultiFiles.h"
#include "DSUtil/HTTPAsync.h"

interface __declspec(uuid("6DDB4EE7-45A0-4459-A508-BD77B32C91B2"))
ISyncReader :
public IUnknown {
	STDMETHOD_(void, SetBreakEvent)(const HANDLE hBreakEvent) PURE;
	STDMETHOD_(bool, HasErrors)() PURE;
	STDMETHOD_(void, ClearErrors)() PURE;
	STDMETHOD_(void, SetPTSOffset)(REFERENCE_TIME* rtPTSOffset) PURE;
	STDMETHOD_(int, GetSourceType)() PURE;
	STDMETHOD (ReOpen)(CHdmvClipInfo::CPlaylist& Items) PURE;
};

interface __declspec(uuid("7D55F67A-826E-40B9-8A7D-3DF0CBBD272D"))
IFileHandle :
public IUnknown {
	STDMETHOD_(HANDLE, GetFileHandle)() PURE;
	STDMETHOD_(LPCWSTR, GetFileName)() PURE;
	STDMETHOD_(BOOL, IsValidFileName)() PURE;
};

class CAsyncFileReader : public CUnknown, public CMultiFiles, public IAsyncReader, public ISyncReader, public IFileHandle
{
public:
	enum SourceType {
		LOCAL,
		HTTP
	};

protected:
	HANDLE m_hBreakEvent{ nullptr };
	LONG m_lOsError{ 0 }; // CFileException::m_lOsError

	SourceType m_sourcetype{ SourceType::LOCAL };

	BOOL m_bSupportURL{ static_cast<BOOL>(FALSE) };
	CHTTPAsync m_HTTPAsync;
	ULONGLONG m_total{ 0U };
	LONGLONG m_pos{ 0 };
	CString m_url;

	[[nodiscard]] virtual BOOL Open(const LPCWSTR lpszFileName)final;
	[[nodiscard]] virtual ULONGLONG GetLength()final;

public:

	CAsyncFileReader(const CString fn, HRESULT& hr, const BOOL bSupportURL);
	CAsyncFileReader(CHdmvClipInfo::CPlaylist& Items, HRESULT& hr);

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// IAsyncReader
	[[nodiscard]] STDMETHODIMP RequestAllocator([[maybe_unused]] IMemAllocator* const pPreferred, [[maybe_unused]] ALLOCATOR_PROPERTIES* const pProps, [[maybe_unused]] IMemAllocator** const ppActual) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP Request([[maybe_unused]] IMediaSample* const pSample, [[maybe_unused]] const DWORD_PTR dwUser) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP WaitForNext([[maybe_unused]] const DWORD dwTimeout, [[maybe_unused]] IMediaSample** const ppSample, [[maybe_unused]] DWORD_PTR* const pdwUser) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP SyncReadAligned([[maybe_unused]] IMediaSample* const pSample) { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP SyncRead(const LONGLONG llPosition, const LONG lLength, BYTE* const pBuffer);
	[[nodiscard]] STDMETHODIMP Length(LONGLONG* const pTotal, LONGLONG* const pAvailable);
	[[nodiscard]] STDMETHODIMP BeginFlush() { return E_NOTIMPL; }
	[[nodiscard]] STDMETHODIMP EndFlush() { return E_NOTIMPL; }

	// ISyncReader
	STDMETHODIMP_(void) SetBreakEvent(const HANDLE hBreakEvent) { m_hBreakEvent = hBreakEvent; }
	STDMETHODIMP_(bool) HasErrors() { return m_lOsError != 0; }
	STDMETHODIMP_(void) ClearErrors() { m_lOsError = 0; }
	STDMETHODIMP_(void) SetPTSOffset(REFERENCE_TIME* const rtPTSOffset) { m_pCurrentPTSOffset = rtPTSOffset; };
	STDMETHODIMP_(int) GetSourceType() { return static_cast<int>(m_sourcetype); }
	[[nodiscard]] STDMETHODIMP ReOpen(CHdmvClipInfo::CPlaylist& Items) { return OpenFiles(Items) ? S_OK : E_FAIL; }

	// IFileHandle
	STDMETHODIMP_(HANDLE) GetFileHandle() { return m_hFile; }
	STDMETHODIMP_(LPCWSTR) GetFileName() { return !m_url.IsEmpty() ? m_url : (m_nCurPart != -1 ? m_strFiles[m_nCurPart] : m_strFiles[0]); }
	STDMETHODIMP_(BOOL) IsValidFileName() { return !m_url.IsEmpty() || !m_strFiles.empty(); }
};
