/*
 * (C) 2016-2025 see Authors.txt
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

#include <cstdint>


#include <wininet.h>
#include <mutex>
#include "UrlParser.h"
#include "mpc_defines.h"

namespace http {
	inline CStringW userAgent { L"Mozilla/5.0" };
	inline DWORD connectTimeout{ 10000U };
	inline DWORD readTimeout{ 10000U };
}

class CHTTPAsync
{
protected:
	std::mutex m_mutexRequest;

	enum Context {
		CONTEXT_INITIAL = -1,
		CONTEXT_CONNECT,
		CONTEXT_REQUEST
	};
	Context m_context{ CONTEXT_INITIAL };

	HANDLE m_hConnectedEvent{ INVALID_HANDLE_VALUE };
	HANDLE m_hRequestOpenedEvent{ INVALID_HANDLE_VALUE };
	HANDLE m_hRequestCompleteEvent{ INVALID_HANDLE_VALUE };
	BOOL m_bRequestComplete{ static_cast<BOOL>(TRUE) };

	HINTERNET m_hInstance{ nullptr };
	HINTERNET m_hConnect{ nullptr };
	HINTERNET m_hRequest{ nullptr };

	CStringW m_url_str;
	CStringW m_host;
	CStringW m_path;
	CStringW m_schemeName;

	CStringW m_url_redirect_str;

	INTERNET_PORT m_nPort{ 0 };
	INTERNET_SCHEME m_nScheme{ INTERNET_SCHEME_HTTP };

	CStringA m_header;
	CStringA m_contentType;
	CStringA m_contentEncoding;
	UINT64 m_lenght{ 0U };

	bool m_bClosing{ true };

	bool m_bIsCompressed{ false };

	bool m_bSupportsRanges{ false };
	bool m_bIsGoogleMedia{ false };

	struct http_chunk_t {
		bool use;
		UINT64 size;
		UINT64 start;
		UINT64 end;
		UINT64 read;
	} m_http_chunk{};
	static constexpr std::uint64_t googlemedia_maximum_chunk_size { 10ull * MEGABYTE - 1 };

	static void CALLBACK Callback([[maybe_unused]] __in const HINTERNET hInternet,
								  __in const DWORD_PTR dwContext,
								  __in const DWORD dwInternetStatus,
								  __in_opt const LPVOID lpvStatusInformation,
								  __in const DWORD dwStatusInformationLength);

	[[nodiscard]] CStringA QueryInfoStr(const DWORD dwInfoLevel) const;
	[[nodiscard]] DWORD QueryInfoDword(const DWORD dwInfoLevel) const;

	[[nodiscard]] HRESULT SeekInternal(const UINT64 position);
	[[nodiscard]] HRESULT RangeInternal(const UINT64 start, const UINT64 end);

	[[nodiscard]] HRESULT ReadInternal(const PBYTE pBuffer, const DWORD dwSizeToRead, DWORD& dwSizeRead, const DWORD dwTimeOut);

public:
	explicit CHTTPAsync();
	virtual ~CHTTPAsync();

	void Close();

	[[nodiscard]] HRESULT Connect(const LPCWSTR lpszURL, const DWORD dwTimeOut = INFINITE, const LPCWSTR lpszCustomHeader = L"");
	[[nodiscard]] HRESULT SendRequest(const LPCWSTR lpszCustomHeader = L"", const DWORD dwTimeOut = INFINITE, const bool bNoAutoRedirect = false);
	[[nodiscard]] HRESULT Read(const PBYTE pBuffer, const DWORD dwSizeToRead, DWORD& dwSizeRead, const DWORD dwTimeOut = INFINITE);

	[[nodiscard]] HRESULT Seek(const UINT64 position);

	[[nodiscard]] const CStringA& GetHeader() const noexcept;

	// get content type in lowercase
	[[nodiscard]] const CStringA& GetContentType() const noexcept;
	// get content encoding in lowercase
	[[nodiscard]] const CStringA& GetContentEncoding() const noexcept;

	[[nodiscard]] constexpr bool IsSupportsRanges() const noexcept { return m_bSupportsRanges; }
	[[nodiscard]] constexpr bool IsGoogleMedia() const noexcept { return m_bIsGoogleMedia; }

	[[nodiscard]] constexpr bool IsCompressed() const noexcept { return m_bIsCompressed; }
	[[nodiscard]] bool GetUncompressed(std::vector<BYTE>& buffer);

	[[nodiscard]] constexpr UINT64 GetLenght() const noexcept { return m_lenght; }

	[[nodiscard]] const CStringW& GetRedirectURL() const noexcept;
};

