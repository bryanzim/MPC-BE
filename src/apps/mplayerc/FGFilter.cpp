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
#include <array>

#include <cstring>

#include <mpconfig.h>
#include "FGFilter.h"
#include "MainFrm.h"
#include <clsids.h>
#include <moreuuids.h>

//
// CFGFilter
//

CFGFilter::CFGFilter(const CLSID& clsid, const CStringW name, const UINT64 merit)
	: m_clsid{clsid}
	, m_name{name}
{
	m_merit.val = merit;
}

const std::list<GUID>& CFGFilter::GetTypes() const
{
	return m_types;
}

void CFGFilter::SetTypes(const std::list<GUID>& types)
{
	//m_types.clear();
	m_types = types;
}

void CFGFilter::SetMerit(const UINT64 merit) {
	m_merit.val = merit;
}

void CFGFilter::SetName(const CString name) {
	m_name = name;
}

void CFGFilter::AddType(const GUID& majortype, const GUID& subtype) {
	m_types.emplace_back(majortype);
	m_types.emplace_back(subtype);
}

bool CFGFilter::CheckTypes(const std::vector<GUID>& types, const bool fExactMatch) const
{
	auto it{ m_types.cbegin() };
	while ((it != m_types.cend()) && (std::next(it) != m_types.cend())) {
		const GUID& majortype{ *it++ };
		const GUID& subtype{ *it++ };

		for (int i{ 0 }, len{ types.size() & ~1 }; i < len; i += 2) {
			if (fExactMatch) {
				if ((majortype == types[i]) && (majortype != GUID_NULL)
						&& (subtype == types[i+1]) && (subtype != GUID_NULL)) {
					return true;
				}
			} else {
				if (((majortype == GUID_NULL) || (types[i] == GUID_NULL) || (majortype == types[i]))
						&& ((subtype == GUID_NULL) || (types[i+1] == GUID_NULL) || (subtype == types[i+1]))) {
					return true;
				}
			}
		}
	}

	return false;
}

//
// CFGFilterRegistry
//

CFGFilterRegistry::CFGFilterRegistry(IMoniker* const pMoniker, const UINT64 merit)
	: CFGFilter{GUID_NULL, L"", merit}
	, m_pMoniker{pMoniker}
{
	if (!m_pMoniker) {
		return;
	}

	LPOLESTR str{ nullptr };
	if (FAILED(m_pMoniker->GetDisplayName(0, 0, &str))) {
		return;
	}
	m_DisplayName = m_name = str;
	::CoTaskMemFree(str), str = nullptr;

	QueryProperties();

	if (merit != MERIT64_DO_USE) {
		m_merit.val = merit;
	}
}

CFGFilterRegistry::CFGFilterRegistry(const CStringW DisplayName, const UINT64 merit)
	: CFGFilter{GUID_NULL, L"", merit}
	, m_DisplayName{DisplayName}
{
	if (m_DisplayName.IsEmpty()) {
		return;
	}

	CComPtr<IBindCtx> pBC;
	CreateBindCtx(0, &pBC);

	ULONG chEaten;
	if (S_OK != MkParseDisplayName(pBC, CComBSTR(m_DisplayName), &chEaten, &m_pMoniker)) {
		return;
	}

	QueryProperties();

	if (merit != MERIT64_DO_USE) {
		m_merit.val = merit;
	}
}

void CFGFilterRegistry::QueryProperties() {
	ASSERT(m_pMoniker);
	CComPtr<IPropertyBag> pPB;
	if (SUCCEEDED(m_pMoniker->BindToStorage(0, 0, IID_IPropertyBag, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pPB)))))) {
		CComVariant var;
		if (SUCCEEDED(pPB->Read(CComBSTR(L"FriendlyName"), &var, nullptr))) {
			m_name = var.bstrVal;
			var.Clear();
		}

		if (SUCCEEDED(pPB->Read(CComBSTR(L"CLSID"), &var, nullptr))) {
			CLSIDFromString(var.bstrVal, &m_clsid);
			var.Clear();
		}

		if (SUCCEEDED(pPB->Read(CComBSTR(L"FilterData"), &var, nullptr))) {
			BSTR* pstr;
			if (SUCCEEDED(SafeArrayAccessData(var.parray, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pstr)))))) {
				ExtractFilterData(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(pstr))), var.parray->cbElements*(var.parray->rgsabound[0].cElements));
				SafeArrayUnaccessData(var.parray);
			}

			var.Clear();
		}
	}
}

CFGFilterRegistry::CFGFilterRegistry(const CLSID& clsid, const UINT64 merit)
	: CFGFilter{clsid, L"", merit}
{
	if (m_clsid == GUID_NULL) {
		return;
	}

	const CString guid{ CStringFromGUID(m_clsid) };

	CRegKey key;

	if (ERROR_SUCCESS == key.Open(HKEY_CLASSES_ROOT, L"CLSID\\" + guid, KEY_READ)) {
		ULONG nChars{ 0U };
		if (ERROR_SUCCESS == key.QueryStringValue(nullptr, nullptr, &nChars)) {
			CString name;
			if (ERROR_SUCCESS == key.QueryStringValue(nullptr, name.GetBuffer(nChars), &nChars)) {
				name.ReleaseBuffer(nChars);
				m_name = name;
			}
		}

		key.Close();
	}

	CRegKey catkey;

	if (ERROR_SUCCESS == catkey.Open(HKEY_CLASSES_ROOT, L"CLSID\\{083863F1-70DE-11d0-BD40-00A0C911CE86}\\Instance", KEY_READ)) {
		if (ERROR_SUCCESS != key.Open(catkey, guid, KEY_READ)) {
			// illiminable pack uses the name of the filter and not the clsid, have to enum all keys to find it...

			FILETIME ft;
			std::array<WCHAR, 256U> buff{};
			DWORD len{ static_cast<DWORD>(std::size(buff)) };
			for (DWORD i{ 0U }; ERROR_SUCCESS == catkey.EnumKey(i, buff.data(), &len, &ft); ++i, len = std::size(buff)) {
				if (ERROR_SUCCESS == key.Open(catkey, buff.data(), KEY_READ)) {
					std::array<WCHAR, 256U> str{};
					len = std::size(str);
					if ((ERROR_SUCCESS == key.QueryStringValue(L"CLSID", str.data(), &len)) && (GUIDFromCString(str.data()) == m_clsid)) {
						break;
					}

					key.Close();
				}
			}
		}

		if (key) {
			ULONG nChars{ 0U };
			if (ERROR_SUCCESS == key.QueryStringValue(L"FriendlyName", nullptr, &nChars)) {
				CString name;
				if (ERROR_SUCCESS == key.QueryStringValue(L"FriendlyName", name.GetBuffer(nChars), &nChars)) {
					name.ReleaseBuffer(nChars);
					m_name = name;
				}
			}

			ULONG nBytes{ 0U };
			if (ERROR_SUCCESS == key.QueryBinaryValue(L"FilterData", nullptr, &nBytes)) {
				const std::unique_ptr<BYTE[]> buff{new(std::nothrow) BYTE[nBytes]};
				if (buff && (ERROR_SUCCESS == key.QueryBinaryValue(L"FilterData", buff.get(), &nBytes))) {
					ExtractFilterData(buff.get(), nBytes);
				}
			}

			key.Close();
		}
	}

	if (merit != MERIT64_DO_USE) {
		m_merit.val = merit;
	}
}

HRESULT CFGFilterRegistry::Create(IBaseFilter** const ppBF, [[maybe_unused]] std::list<CComQIPtr<IUnknown, &IID_IUnknown>>& pUnks)
{
	CheckPointer(ppBF, E_POINTER);

	HRESULT hr{ static_cast<HRESULT>(E_FAIL) };

	if (m_pMoniker) {
		if (SUCCEEDED(hr = m_pMoniker->BindToObject(0, 0, IID_IBaseFilter, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(ppBF)))))) {
			m_clsid = ::GetCLSID(*ppBF);
		}
	} else if (m_clsid != GUID_NULL) {
		CComQIPtr<IBaseFilter> pBF;

		if (FAILED(pBF.CoCreateInstance(m_clsid))) {
			return E_FAIL;
		}

		*ppBF = pBF.Detach();

		hr = S_OK;
	}

	return hr;
};

interface __declspec(uuid("97f7c4d4-547b-4a5f-8332-536430ad2e4d"))
IAMFilterData :
public IUnknown {
	STDMETHOD (ParseFilterData) (BYTE* rgbFilterData, ULONG cb, BYTE** prgbRegFilter2) PURE;
	STDMETHOD (CreateFilterData) (REGFILTER2* prf2, BYTE** prgbFilterData, ULONG* pcb) PURE;
};

void CFGFilterRegistry::ExtractFilterData(BYTE* const p, const UINT len){
	CComPtr<IAMFilterData> pFD;
	BYTE* ptr{ nullptr };

	if (SUCCEEDED(pFD.CoCreateInstance(CLSID_FilterMapper2))
			&& (SUCCEEDED(pFD->ParseFilterData(p, len, reinterpret_cast<BYTE**>(const_cast<void*>(static_cast<const void*>(&ptr))))))) {
		REGFILTER2* const prf{ reinterpret_cast<REGFILTER2*>(*reinterpret_cast<WPARAM*>(const_cast<void*>(static_cast<const void*>(ptr)))) }; // this is f*cked up

		m_merit.mid = prf->dwMerit;

		if (prf->dwVersion == 1) {
			for (UINT i{ 0U }; i < prf->cPins; ++i) {
				if (prf->rgPins[i].bOutput) {
					continue;
				}

				for (UINT j{ 0U }; j < prf->rgPins[i].nMediaTypes; ++j) {
					if ((!prf->rgPins[i].lpMediaType[j].clsMajorType) || (!prf->rgPins[i].lpMediaType[j].clsMinorType)) {
						break;
					}

					const REGPINTYPES& rpt{ prf->rgPins[i].lpMediaType[j] };
					AddType(*rpt.clsMajorType, *rpt.clsMinorType);
				}
			}
		} else if (prf->dwVersion == 2) {
			for (UINT i{ 0U }; i < prf->cPins2; ++i) {
				if (prf->rgPins2[i].dwFlags&REG_PINFLAG_B_OUTPUT) {
					continue;
				}

				for (UINT j{ 0U }; j < prf->rgPins2[i].nMediaTypes; ++j) {
					if ((!prf->rgPins2[i].lpMediaType[j].clsMajorType) || (!prf->rgPins2[i].lpMediaType[j].clsMinorType)) {
						break;
					}

					const REGPINTYPES& rpt{ prf->rgPins2[i].lpMediaType[j] };
					AddType(*rpt.clsMajorType, *rpt.clsMinorType);
				}
			}
		}

		::CoTaskMemFree(prf);
	} else {
		BYTE* pPtr{ p };
		BYTE* base{ p };

#define ChkLen(size) if (pPtr - base + size > static_cast<int>(len)) return;

		ChkLen(4)
		if (*reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(pPtr))) != 0x00000002) {
			return;    // only version 2 supported, no samples found for 1
		}
		pPtr += 4;

		ChkLen(4)
		m_merit.mid = *reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(pPtr)));
		pPtr += 4;

		m_types.clear();

		ChkLen(8)
		DWORD nPins{ static_cast<DWORD>(*reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(pPtr)))) };
		pPtr += 8;
		while (nPins-- > 0) {
			ChkLen(1)
			[[maybe_unused]] const BYTE n{ static_cast<BYTE>(*pPtr-0x30) };
			++pPtr;

			ChkLen(2)
			[[maybe_unused]] const WORD pi{ static_cast<WORD>(*reinterpret_cast<WORD*>(const_cast<void*>(static_cast<const void*>(pPtr)))) };
			pPtr += 2;
			ASSERT(pi == 'ip');

			ChkLen(1)
			[[maybe_unused]] const BYTE x33{ static_cast<BYTE>(*pPtr) };
			++pPtr;
			ASSERT(x33 == 0x33);

			ChkLen(8)
			const bool fOutput{ static_cast<bool>(!!(*pPtr&REG_PINFLAG_B_OUTPUT)) };
			pPtr += 8;

			ChkLen(12)
			DWORD nTypes{ static_cast<DWORD>(*reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(pPtr)))) };
			pPtr += 12;
			while (nTypes-- > 0) {
				ChkLen(1)
				[[maybe_unused]] const BYTE n{ static_cast<BYTE>(*pPtr-0x30) };
				++pPtr;

				ChkLen(2)
				[[maybe_unused]] const WORD ty{ static_cast<WORD>(*reinterpret_cast<WORD*>(const_cast<void*>(static_cast<const void*>(pPtr)))) };
				pPtr += 2;
				ASSERT(ty == 'yt');

				ChkLen(5)
				[[maybe_unused]] const BYTE x33{ static_cast<BYTE>(*pPtr) };
				++pPtr;
				ASSERT(x33 == 0x33);
				pPtr += 4;

				ChkLen(8)
				if ((*reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(pPtr))) < static_cast<DWORD>((pPtr-base+8)))|| (*reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(pPtr))) >= len)
						|| (*reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>((pPtr+4))))< static_cast<DWORD>((pPtr-base+8)))|| (*reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>((pPtr+4))))>= len)) {
					pPtr += 8;
					continue;
				}

				GUID majortype, subtype;
				std::memcpy(&majortype, &base[*reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>(pPtr)))], sizeof(GUID));
				pPtr += 4;
				if (!fOutput) {
					AddType(majortype, subtype);
				}
			}
		}

#undef ChkLen
	}
}

//
// CFGFilterFile
//

CFGFilterFile::CFGFilterFile(const CLSID& clsid, const CString path, const CStringW name, const UINT64 merit)
	: CFGFilter{clsid, name, merit}
	, m_path{path}
{
}

HRESULT CFGFilterFile::Create(IBaseFilter** const ppBF, [[maybe_unused]] std::list<CComQIPtr<IUnknown, &IID_IUnknown>>& pUnks)
{
	CheckPointer(ppBF, E_POINTER);

	return LoadExternalFilter(m_path, m_clsid, ppBF);
}

//
// CFGFilterVideoRenderer
//

CFGFilterVideoRenderer::CFGFilterVideoRenderer(const HWND hWnd, const CLSID& clsid, const CStringW name, const UINT64 merit, const bool bIsPreview)
	: CFGFilter{clsid, name, merit}
	, m_hWnd{hWnd}
	, m_bIsPreview{bIsPreview}
{
	AddType(MEDIATYPE_Video, MEDIASUBTYPE_NULL);
}

HRESULT CFGFilterVideoRenderer::Create(IBaseFilter** const ppBF, std::list<CComQIPtr<IUnknown, &IID_IUnknown>>& pUnks)
{
	DLog(L"CFGFilterVideoRenderer::Create() on thread: %d", ::GetCurrentThreadId());
	CheckPointer(ppBF, E_POINTER);

	const auto pMainFrame{ reinterpret_cast<CMainFrame *>(const_cast<void*>(static_cast<const void*>((AfxGetApp()->m_pMainWnd)))) };
	const bool bFullscreen{ static_cast<bool>(pMainFrame && pMainFrame->IsD3DFullScreenMode()) };
	CComPtr<IAllocatorPresenter> pCAP;

	HRESULT hr{ static_cast<HRESULT>(CreateAllocatorPresenter(m_clsid, m_hWnd, bFullscreen, &pCAP)) };

	if (hr == E_NOTIMPL) {
		CComPtr<IBaseFilter> pBF;
		hr = pBF.CoCreateInstance(m_clsid);
		if (FAILED(hr)) {
			return hr;
		}

		if (m_clsid == CLSID_EnhancedVideoRenderer) {
			if (!m_bIsPreview) {
				if (CComQIPtr<IEVRFilterConfig> pConfig{ pBF.p }) {
					// 3 video streams are required to play DVD-Video with some decoders
					VERIFY(SUCCEEDED(pConfig->SetNumberOfStreams(3)));
				}
			}

			if (CComQIPtr<IMFGetService> pMFGS{ pBF.p }) {
				CComPtr<IMFVideoDisplayControl> pMFVDC;
				if (SUCCEEDED(pMFGS->GetService(MR_VIDEO_RENDER_SERVICE, IID_PPV_ARGS(&pMFVDC)))) {
					VERIFY(SUCCEEDED(pMFVDC->SetVideoWindow(m_hWnd)));
					if (m_bIsPreview) {
						pMFVDC->SetRenderingPrefs(MFVideoRenderPrefs_DoNotRepaintOnStop);
					}
				}
			}
		}

		BeginEnumPins(pBF, pEP, pPin) {
			if (CComQIPtr<IMixerPinConfig, &IID_IMixerPinConfig> pMPC{ pPin.p }) {
				pUnks.emplace_back(pMPC);
				break;
			}
		}
		EndEnumPins;

		*ppBF = pBF.Detach();
	}
	else if (pCAP) {
		if (m_bIsPreview) {
			pCAP->DisableSubPicInitialization();
			pCAP->EnablePreviewModeInitialization();
			ExtraRendererSettings ExtraSets;
			ExtraSets.nEVRBuffers = 2;
			pCAP->SetExtraSettings(&ExtraSets);
		}
		else {
			pCAP->SetSubpicSettings(&GetRenderersSettings().SubpicSets);
			pCAP->SetExtraSettings(&GetRenderersSettings().ExtraSets);
		}

		CComPtr<IUnknown> pRenderer;
		if (SUCCEEDED(hr = pCAP->CreateRenderer(&pRenderer))) {
			*ppBF = CComQIPtr<IBaseFilter>(pRenderer).Detach();
			pUnks.emplace_back(pCAP);

			if ((m_clsid == CLSID_EVRAllocatorPresenter) || (m_clsid == CLSID_SyncAllocatorPresenter)) {
				if (!m_bIsPreview) {
					if (CComQIPtr<IEVRFilterConfig> pConfig{ *ppBF }) {
						// 3 video streams are required to play DVD-Video with some decoders
						VERIFY(SUCCEEDED(pConfig->SetNumberOfStreams(3)));
					}
				}
			}
			else if (m_clsid == CLSID_madVRAllocatorPresenter) {
				if (CComQIPtr<IMadVRSubclassReplacement> pMVRSR{ *ppBF }) {
					VERIFY(SUCCEEDED(pMVRSR->DisableSubclassing()));
				}
				// madVR supports calling IVideoWindow::put_Owner before the pins are connected
				if (CComQIPtr<IVideoWindow> pVW{ *ppBF }) {
					VERIFY(SUCCEEDED(pVW->put_Owner(reinterpret_cast<OAHWND>(m_hWnd))));
				}
			}
			else if (m_clsid == CLSID_MPCVRAllocatorPresenter) {
				if (CComQIPtr<ID3DFullscreenControl> pD3DFS{ *ppBF }) {
					pD3DFS->SetD3DFullscreen(bFullscreen);
				}
				// MPC VR supports calling IVideoWindow::put_Owner before the pins are connected
				if (CComQIPtr<IVideoWindow> pVW{ *ppBF }) {
					VERIFY(SUCCEEDED(pVW->put_Owner(reinterpret_cast<OAHWND>(m_hWnd))));
				}
			}
		}
	}

	CheckPointer(*ppBF, E_FAIL);

	return hr;
}

//
// CFGFilterList
//

CFGFilterList::CFGFilterList()
{
}

CFGFilterList::~CFGFilterList()
{
	RemoveAll();
}

void CFGFilterList::RemoveAll() {
	while (!m_filters.empty()) {
		const filter_t& f{ m_filters.front() };
		if (f.autodelete) {
			delete f.pFGF;
		}
		m_filters.pop_front();
	}

	m_sortedfilters.clear();
}

void CFGFilterList::Insert(CFGFilter* const pFGF, const int group, const bool exactmatch, const bool autodelete){
	if (CFGFilterRegistry* f1r{ dynamic_cast<CFGFilterRegistry*>(pFGF) }) {
		for (const auto& f2 : m_filters) {
			if (group != f2.group) {
				continue;
			}

			if (CFGFilterRegistry* f2r{ dynamic_cast<CFGFilterRegistry*>(f2.pFGF) }) {
				if (((f1r->GetMoniker()) && (f2r->GetMoniker()) && (S_OK == f1r->GetMoniker()->IsEqual(f2r->GetMoniker())))
						|| ((f1r->GetCLSID() != GUID_NULL) && (f1r->GetCLSID() == f2r->GetCLSID()))) {
					DLog(L"FGM: Inserting %d %d %016I64x '%s' NOT!",
						  group, exactmatch, pFGF->GetMerit(),
						  pFGF->GetName().IsEmpty() ? CStringFromGUID(pFGF->GetCLSID()) : CString(pFGF->GetName()));

					if (autodelete) {
						delete pFGF;
					}
					return;
				}
			}
		}
	}

	for (const auto& f : m_filters) {
		CFGFilter* const pFGF2{ f.pFGF };
		if ((pFGF2->GetCLSID() == pFGF->GetCLSID()) && ((pFGF2->GetMerit() >= pFGF->GetMerit()) || (f.group < group))) {
			if (pFGF->GetType() != pFGF2->GetType()) {
				continue;
			}
			if ((!pFGF->GetName().IsEmpty()) && (!pFGF2->GetName().IsEmpty())) {
				if (pFGF2->GetName() != pFGF->GetName()) {
					continue;
				}
			}

			DLog(L"FGM: Inserting %d %d %016I64x '%s', type = '%s' DUP!",
				  group, exactmatch, pFGF->GetMerit(),
				  pFGF->GetName().IsEmpty() ? CStringFromGUID(pFGF->GetCLSID()) : CString(pFGF->GetName()),
				  pFGF->GetType());

			if (autodelete) {
				delete pFGF;
			}
			return;
		}
	}

	DLog(L"FGM: Inserting %d %d %016I64x '%s', type = '%s'",
		  group, exactmatch, pFGF->GetMerit(),
		  pFGF->GetName().IsEmpty() ? CStringFromGUID(pFGF->GetCLSID()) : CString(pFGF->GetName()),
		  pFGF->GetType());

	CString name{ pFGF->GetName() };
	if (StartsWith(name, L"MPC ") && (pFGF->GetType() != L"CFGFilterInternal") && (name != L"MPC Video Renderer")) {
		CString external;
		external.Format(L" (%s)", ResStr(IDS_EXTERNAL));

		if (name.Find(external) < 0) {
			name.Append(external);
			pFGF->SetName(name);
		}
	}

	filter_t f {m_filters.size(), pFGF, group, exactmatch, autodelete};
	m_filters.emplace_back(f);

	m_sortedfilters.clear();
}

[[nodiscard]] unsigned CFGFilterList::GetSortedSize() {
	if (m_sortedfilters.empty()) {
		std::vector<filter_t> flts;
		flts.reserve(m_filters.size());

		for (const auto& flt : m_filters) {
			if (flt.pFGF->GetMerit() >= MERIT64_DO_USE) {
				flts.emplace_back(flt);
			}
		}

		std::sort(flts.begin(), flts.end(), [](const filter_t& a, const filter_t& b) {
			return (filter_cmp(a, b) < 0);
		});

		m_sortedfilters.reserve(flts.size());
		for (const auto& flt : flts) {
			m_sortedfilters.emplace_back(flt.pFGF);
		}

#ifdef DEBUG_OR_LOG
		DLog(L"FGM: Sorting filters");
		for (const auto& pFGF : m_sortedfilters) {
			DLog(L"FGM:    %016I64x '%s', type = '%s'",
				pFGF->GetMerit(),
				pFGF->GetName().IsEmpty() ? CStringFromGUID(pFGF->GetCLSID()) : CString(pFGF->GetName()),
				pFGF->GetType());
		}
#endif
	}

	return static_cast<unsigned>(m_sortedfilters.size());
}

[[nodiscard]] CFGFilter* CFGFilterList::GetFilter(const unsigned pos) const {
	return pos < m_sortedfilters.size() ? m_sortedfilters[pos] : nullptr;
}

[[nodiscard]] int CFGFilterList::filter_cmp(const filter_t& a, const filter_t& b) {
	if (a.group < b.group) {
		return -1;
	}
	if (a.group > b.group) {
		return +1;
	}

	if (a.pFGF->GetMerit() > b.pFGF->GetMerit()) {
		return -1;
	}
	if (a.pFGF->GetMerit() < b.pFGF->GetMerit()) {
		return +1;
	}

	if (a.pFGF->GetCLSID() == b.pFGF->GetCLSID()) {
		CFGFilterFile* const fgfa{ dynamic_cast<CFGFilterFile*>(a.pFGF) };
		CFGFilterFile* const fgfb{ dynamic_cast<CFGFilterFile*>(b.pFGF) };

		if (fgfa && !fgfb) {
			return -1;
		}
		if (!fgfa && fgfb) {
			return +1;
		}
	}

	if (a.exactmatch && !b.exactmatch) {
		return -1;
	}
	if (!a.exactmatch && b.exactmatch) {
		return +1;
	}

	if (a.index < b.index) {
		return -1;
	}
	if (a.index > b.index) {
		return +1;
	}

	return 0;
}
