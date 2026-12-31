/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2026 see Authors.txt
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

#include <thread>
#include "AsyncReader.h"

#define FM_FILE     1 // complete file or stream of known size (local file, VTS Reader, File Source (Async.), source filter with random access)
#define FM_FILE_DL  2 // downloading stream of known size (File Source (URL) for files < 4 GB, source filter with continuous download)
#define FM_FILE_VAR 4 // local file whose size increases
#define FM_STREAM   8 // downloading stream of unknown size (IPTV, radio)

class CBaseSplitterFile
{
	CComPtr<IAsyncReader> m_pAsyncReader;
	CComPtr<ISyncReader>  m_pSyncReader;
	__int64 m_pos{ 0 };
	__int64 m_len{ 0 };
	__int64 m_available{ 0 };
	bool    m_bConnectionLost{ false };

	std::unique_ptr<BYTE[]> m_pCache;
	__int64 m_cachepos{ 0 };
	int     m_cachelen{ 0 };
	int     m_cachetotal{ 0 };
	std::unique_ptr<BYTE[]> m_pCachePrevious;
	__int64 m_cacheposPrevious{ 0 };
	int     m_cachelenPrevious{ 0 };
	int     m_cachetotalPrevious{ 0 };

	UINT64  m_bitbuff{ 0U };
	int     m_bitlen{ 0 };

	int     m_fmode{ 0 };

	HANDLE  m_hBreak{ nullptr };

	HRESULT m_hrLastReadError{ static_cast<HRESULT>(S_OK) };

	[[nodiscard]] bool WaitData(const __int64 pos);

	[[nodiscard]] HRESULT Read(BYTE* const pData, const int len);
	[[nodiscard]] HRESULT SyncRead(BYTE* const pData, int& len);

	// thread to update the length of the stream
	CAMEvent m_evStopThreadLength;
	std::thread m_ThreadLength;
	void ThreadUpdateLength();

public:
	CBaseSplitterFile(IAsyncReader* const pReader, HRESULT& hr, const int fmode = FM_FILE);
	~CBaseSplitterFile();

	[[nodiscard]] HRESULT Refresh();

	[[nodiscard]] bool SetCacheSize(const int cachelen);

	[[nodiscard]] __int64 GetPos() const;
	[[nodiscard]] __int64 GetAvailable() const;
	[[nodiscard]] __int64 GetLength() const;
	[[nodiscard]] virtual __int64 GetRemaining() const;

	virtual void Seek(const __int64 pos);
	void Skip(const __int64 offset);

	[[nodiscard]] UINT64 UExpGolombRead();
	[[nodiscard]] INT64 SExpGolombRead();

	void BitByteAlign();
	void BitFlush();
	[[nodiscard]] UINT64 BitRead(const int nBits, const bool fPeek = false);
	[[nodiscard]] HRESULT ByteRead(void* const pData, const __int64 len);

	[[nodiscard]] constexpr bool IsStreaming() const noexcept { return m_fmode == FM_STREAM; }
	[[nodiscard]] constexpr bool IsRandomAccess() const noexcept { return (m_fmode == FM_FILE) || (m_fmode == FM_FILE_VAR); }
	[[nodiscard]] constexpr bool IsVariableSize() const noexcept { return m_fmode == FM_FILE_VAR; }
	[[nodiscard]] bool IsURL() const   { return (m_pSyncReader && (m_pSyncReader->GetSourceType() == CAsyncFileReader::SourceType::HTTP)) || !IsRandomAccess(); }

	void SetBreakHandle(const HANDLE hBreak) noexcept { m_hBreak = hBreak; }

	[[nodiscard]] constexpr HRESULT GetLastReadError() const noexcept { return m_hrLastReadError; }
};
