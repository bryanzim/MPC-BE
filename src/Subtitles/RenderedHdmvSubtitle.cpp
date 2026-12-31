/*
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
#include <cstring>

#include <array>
#include "DSUtil/GolombBuffer.h"
#include "HdmvSub.h"
#include "DVBSub.h"
#include "SubtitleHelpers.h"
#include "RenderedHdmvSubtitle.h"

CRenderedHdmvSubtitle::CRenderedHdmvSubtitle(CCritSec* const pLock, const SUBTITLE_TYPE nType, const CString& name, const LCID lcid)
	: CSubPicProviderImpl{pLock}
	, m_name{name}
	, m_lcid{lcid}
	, m_nType{nType}
{
	switch (m_nType) {
		case ST_DVB :
			m_pSub = DNew CDVBSub();
			if (name.IsEmpty() || (name == L"Unknown")) { m_name = L"DVB"; }
			break;
		case ST_HDMV :
			m_pSub = DNew CHdmvSub();
			if (name.IsEmpty() || (name == L"Unknown")) { m_name = L"PGS"; }
			break;
		default :
			ASSERT(FALSE);
			m_pSub = nullptr;
	}

	if (m_pSub) {
		const auto bForced{ (CString(name).MakeLower().Find(L"forced") >= 0) };
		m_pSub->SetForced(bForced);
	}
}

CRenderedHdmvSubtitle::CRenderedHdmvSubtitle(CCritSec* const pLock)
	: CSubPicProviderImpl{pLock}
	, m_lcid{0}
	, m_nType{ST_HDMV}
	, m_pSub{nullptr}
	, m_bLoadFromFile{true}
{
}

CRenderedHdmvSubtitle::~CRenderedHdmvSubtitle(void)
{
	m_bStopParsing = true;
	if (m_parsingThread.joinable()) {
		m_parsingThread.join();
	}

	SAFE_DELETE(m_pSub);
}

[[nodiscard]] STDMETHODIMP CRenderedHdmvSubtitle::NonDelegatingQueryInterface(REFIID riid, void** const ppv){
	CheckPointer(ppv, E_POINTER);
	*ppv = nullptr;

	return
		QI(IPersist)
		QI(ISubStream)
		QI(ISubPicProvider)
		__super::NonDelegatingQueryInterface(riid, ppv);
}

// ISubPicProvider

STDMETHODIMP_(POSITION) CRenderedHdmvSubtitle::GetStartPosition(const REFERENCE_TIME rt, const double fps, const bool CleanOld)
{
	CAutoLock cAutoLock(&m_csCritSec);

	return m_pSub->GetStartPosition(rt, fps, CleanOld);
}

STDMETHODIMP_(POSITION) CRenderedHdmvSubtitle::GetNext(const POSITION pos)
{
	CAutoLock cAutoLock(&m_csCritSec);

	return m_pSub->GetNext (pos);
}

STDMETHODIMP_(REFERENCE_TIME) CRenderedHdmvSubtitle::GetStart(const POSITION pos, [[maybe_unused]] const double fps)
{
	CAutoLock cAutoLock(&m_csCritSec);

	return m_pSub->GetStart(pos);
}

STDMETHODIMP_(REFERENCE_TIME) CRenderedHdmvSubtitle::GetStop(const POSITION pos, [[maybe_unused]] const double fps)
{
	CAutoLock cAutoLock(&m_csCritSec);

	return m_pSub->GetStop(pos);
}

STDMETHODIMP_(bool) CRenderedHdmvSubtitle::IsAnimated([[maybe_unused]] const POSITION pos)
{
	return false;
}

[[nodiscard]] STDMETHODIMP CRenderedHdmvSubtitle::Render(SubPicDesc& spd, const REFERENCE_TIME rt, [[maybe_unused]] const double fps, RECT& bbox) {
	CAutoLock cAutoLock(&m_csCritSec);

	const HRESULT hr{ static_cast<HRESULT>(m_pSub->Render(spd, rt, bbox)) };

	if (!m_bLoadFromFile) {
		m_pSub->CleanOld(rt - 60*10000000i64); // Cleanup subtitles older than 1 minute ...
	}

	return hr;
}

[[nodiscard]] STDMETHODIMP CRenderedHdmvSubtitle::GetTextureSize(const POSITION pos, SIZE& MaxTextureSize, SIZE& VideoSize, POINT& VideoTopLeft) {
	CAutoLock cAutoLock(&m_csCritSec);

	const HRESULT hr{ static_cast<HRESULT>(m_pSub->GetTextureSize(pos, MaxTextureSize, VideoSize, VideoTopLeft)) };
	return hr;
};

// IPersist

[[nodiscard]] STDMETHODIMP CRenderedHdmvSubtitle::GetClassID(CLSID* const pClassID) {
	return pClassID ? *pClassID = __uuidof(this), S_OK : E_POINTER;
}

// ISubStream

STDMETHODIMP_(int) CRenderedHdmvSubtitle::GetStreamCount()
{
	return 1;
}

[[nodiscard]] STDMETHODIMP CRenderedHdmvSubtitle::GetStreamInfo(const int iStream, WCHAR** const ppName, LCID* const pLCID){
	if (iStream != 0) {
		return E_INVALIDARG;
	}

	if (ppName) {
		*ppName = reinterpret_cast<WCHAR*>(const_cast<void*>(static_cast<const void*>(::CoTaskMemAlloc((m_name.GetLength() + 1) * sizeof(WCHAR)))));
		if (!(*ppName)) {
			return E_OUTOFMEMORY;
		}

		::wcscpy_s(*ppName, m_name.GetLength() + 1, CStringW(m_name));
	}

	if (pLCID) {
		*pLCID = m_lcid;
	}

	return S_OK;
}

STDMETHODIMP_(int) CRenderedHdmvSubtitle::GetStream()
{
	return 0;
}

[[nodiscard]] STDMETHODIMP CRenderedHdmvSubtitle::SetStream(const int iStream) {
	return iStream == 0 ? S_OK : E_FAIL;
}

[[nodiscard]] STDMETHODIMP CRenderedHdmvSubtitle::Reload() {
	return S_OK;
}

[[nodiscard]] STDMETHODIMP CRenderedHdmvSubtitle::SetSourceTargetInfo(const LPCWSTR yuvMatrix, const LPCWSTR inputRange, const LPCWSTR outpuRange) {
	ColorConvert::ConvertType convertType{ ColorConvert::ConvertType::TV_2_TV };


	if (std::wcscmp(inputRange, L"TV") == 0) {
		if (std::wcscmp(outpuRange, L"TV") == 0) {
			convertType = ColorConvert::ConvertType::TV_2_TV;
		}
		else if (std::wcscmp(outpuRange, L"PC") == 0) {
			convertType = ColorConvert::ConvertType::TV_2_PC;
		}
	}
	else if (std::wcscmp(inputRange, L"PC") == 0) {
		if (std::wcscmp(outpuRange, L"PC") == 0) {
			convertType = ColorConvert::ConvertType::PC_2_PC;
		}
		else if (std::wcscmp(outpuRange, L"TV") == 0) {
			convertType = ColorConvert::ConvertType::PC_2_TV;
		}
	}

	return m_pSub->SetConvertType(yuvMatrix, convertType);
}

[[nodiscard]] HRESULT CRenderedHdmvSubtitle::ParseSample(BYTE* const pData, const long nLen, const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop){
	CAutoLock cAutoLock(&m_csCritSec);

	const HRESULT hr{ static_cast<HRESULT>(m_pSub->ParseSample(pData, nLen, rtStart, rtStop)) };
	return hr;
}

[[nodiscard]] HRESULT CRenderedHdmvSubtitle::NewSegment([[maybe_unused]] const REFERENCE_TIME tStart, [[maybe_unused]] const REFERENCE_TIME tStop, [[maybe_unused]] const double dRate) {
	CAutoLock cAutoLock(&m_csCritSec);

	m_pSub->Reset();
	return S_OK;
}

[[nodiscard]] HRESULT CRenderedHdmvSubtitle::EndOfStream() {
	CAutoLock cAutoLock(&m_csCritSec);

	return m_pSub->EndOfStream();
}

[[nodiscard]] bool CRenderedHdmvSubtitle::Open(const CString& fn, const CString& name, const CString& videoName) {
	CFile f;
	if (!f.Open(fn, CFile::modeRead | CFile::typeBinary | CFile::shareDenyNone)) {
		return false;
	}

	WORD wSyncCode{ 0U };
	f.Read(&wSyncCode, sizeof(wSyncCode));
	if (_byteswap_ushort(wSyncCode) != PGS_SYNC_CODE) {
		return false;
	}

	if (name.IsEmpty()) {
		m_name = Subtitle::GuessSubtitleName(fn, videoName);
	} else {
		m_name = name;
	}
	m_pSub = DNew CHdmvSub();

	m_parsingThread = std::thread([this, fn] { ParseFile(fn); });

	return true;
}

void CRenderedHdmvSubtitle::ParseFile(const CString& fn) {
	CFile f;
	if (!f.Open(fn, CFile::modeRead | CFile::typeBinary | CFile::shareDenyNone)) {
		return;
	}

	// Header: Sync code | start time | stop time | segment type | segment size
	std::array<BYTE, 2 + 2 * 4 + 1 + 2> header;
	const unsigned nExtraSize{ static_cast<unsigned>(1U + 2) }; // segment type + segment size
	std::vector<BYTE> segBuff;

	while (!m_bStopParsing && (f.Read(header.data(), header.size()) == header.size())) {
		// Parse the header
		CGolombBuffer headerBuffer(header.data(), static_cast<int>(header.size()));

		if (static_cast<WORD>(headerBuffer.ReadShort()) != PGS_SYNC_CODE) {
			break;
		}

		const REFERENCE_TIME rtStart{ static_cast<REFERENCE_TIME>(headerBuffer.ReadDword()) * 1000 / 9 };
		const REFERENCE_TIME rtStop{ static_cast<REFERENCE_TIME>(headerBuffer.ReadDword()) * 1000 / 9 };
		headerBuffer.ReadByte(); // segment type
		const WORD wLenSegment{ static_cast<WORD>(headerBuffer.ReadShort()) };

		// Leave some room to add the segment type and size
		const unsigned nLenData{ static_cast<unsigned>(nExtraSize + wLenSegment) };
		if (nLenData > segBuff.size()) {
			segBuff.resize(nLenData);
		}
		std::memcpy(segBuff.data(), &header[header.size() - nExtraSize], nExtraSize);

		// Read the segment
		if (wLenSegment && (f.Read(&segBuff[nExtraSize], wLenSegment) != wLenSegment)) {
			break;
		}

		// Parse the data (even if the segment size is 0 because the header itself is important)
		m_pSub->ParseSample(segBuff.data(), nLenData, rtStart, rtStop);
	}
}
