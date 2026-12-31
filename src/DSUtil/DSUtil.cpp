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

#include "stdafx.h"
#include <array>

#include <cstring>
#include <cmath>
#include <cstdint>
#include <cstddef>

#include <Vfw.h>
#include "DSUtil.h"
#include "Mpeg2Def.h"
#include "AudioParser.h"
#include "NullRenderers.h"
#include "std_helper.h"
#include "FileHandle.h"
#include <clsids.h>
#include <wmcodecdsp.h>
#include <moreuuids.h>
#include <basestruct.h>
#include <emmintrin.h>
#include <d3d9.h>
#include <mvrInterfaces.h>

[[nodiscard]] int CountPins(IBaseFilter* const pBF, int& nIn, int& nOut, int& nInC, int& nOutC){
	nIn = nOut = 0;
	nInC = nOutC = 0;

	BeginEnumPins(pBF, pEP, pPin) {
		PIN_DIRECTION dir;
		if (SUCCEEDED(pPin->QueryDirection(&dir))) {
			CComPtr<IPin> pPinConnectedTo;
			pPin->ConnectedTo(&pPinConnectedTo);

			if (dir == PINDIR_INPUT) {
				++nIn;
				if (pPinConnectedTo) {
					++nInC;
				}
			} else if (dir == PINDIR_OUTPUT) {
				++nOut;
				if (pPinConnectedTo) {
					++nOutC;
				}
			}
		}
	}
	EndEnumPins

	return (nIn + nOut);
}

[[nodiscard]] bool IsSplitter(IBaseFilter* const pBF, const bool fCountConnectedOnly){
	int nIn, nOut, nInC, nOutC;
	CountPins(pBF, nIn, nOut, nInC, nOutC);
	return (fCountConnectedOnly ? nOutC > 1 : nOut > 1);
}

[[nodiscard]] bool IsMultiplexer(IBaseFilter* const pBF, const bool fCountConnectedOnly){
	int nIn, nOut, nInC, nOutC;
	CountPins(pBF, nIn, nOut, nInC, nOutC);
	return (fCountConnectedOnly ? nInC > 1 : nIn > 1);
}

[[nodiscard]] bool IsStreamStart(IBaseFilter* const pBF){
	const CComQIPtr<IAMFilterMiscFlags> pAMMF{pBF};
	if (pAMMF && (pAMMF->GetMiscFlags()&AM_FILTER_MISC_FLAGS_IS_SOURCE)) {
		return true;
	}

	int nIn, nOut, nInC, nOutC;
	CountPins(pBF, nIn, nOut, nInC, nOutC);
	CMediaType mt;
	const CComPtr<IPin> pIn{ GetFirstPin(pBF) };
	return ((nOut > 1)
		   || ((nOut > 0) && (nIn == 1) && pIn && SUCCEEDED(pIn->ConnectionMediaType(&mt)) && (mt.majortype == MEDIATYPE_Stream)));
}

[[nodiscard]] bool IsStreamEnd(IBaseFilter* const pBF){
	int nIn, nOut, nInC, nOutC;
	CountPins(pBF, nIn, nOut, nInC, nOutC);
	return (nOut == 0);
}

[[nodiscard]] bool IsVideoDecoder(IBaseFilter* const pBF, const bool fCountConnectedOnly){
	const CLSID clsid{ GetCLSID(pBF) };
	if (clsid == CLSID_SmartTee) {
		return false;
	}

	const CStringW filterName{ GetFilterName(pBF).MakeLower() };

	if (StartsWith(filterName, L"directvobsub")) {
		return true;
	}
	if (filterName.Find(L"video") < 0) {
		// All popular video decoders includes in the name the "video"
		return false;
	}

	int nIn, nOut, nInC, nOutC;
	nIn = nInC = 0;
	nOut = nOutC = 0;

	BeginEnumPins(pBF, pEP, pPin) {

		PIN_DIRECTION dir;
		if (SUCCEEDED(pPin->QueryDirection(&dir))) {
			CComPtr<IPin> pPinConnectedTo;
			pPin->ConnectedTo(&pPinConnectedTo);

			if (dir == PINDIR_INPUT) {
				AM_MEDIA_TYPE mt;
				if (S_OK != pPin->ConnectionMediaType(&mt)) {
					continue;
				}
				FreeMediaType(mt);

				if ((mt.majortype == MEDIATYPE_Video) || (mt.majortype == MEDIATYPE_DVD_ENCRYPTED_PACK)) {
					++nIn;
					if (pPinConnectedTo) {
						++nInC;
					}
				}
			} else if (dir == PINDIR_OUTPUT) {
				AM_MEDIA_TYPE mt;
				if (S_OK != pPin->ConnectionMediaType(&mt)) {
					continue;
				}
				FreeMediaType(mt);

				if (mt.majortype == MEDIATYPE_Video) {
					++nOut;
					if (pPinConnectedTo) {
						++nOutC;
					}
				}
			}
		}
	}
	EndEnumPins

	return fCountConnectedOnly ? (nInC && nOutC) : (nIn && nOut);
}

[[nodiscard]] bool IsVideoRenderer(IBaseFilter* const pBF){
	int nIn, nOut, nInC, nOutC;
	CountPins(pBF, nIn, nOut, nInC, nOutC);

	if ((nInC > 0) && (nOut == 0)) {
		BeginEnumPins(pBF, pEP, pPin) {
			AM_MEDIA_TYPE mt;
			if (S_OK != pPin->ConnectionMediaType(&mt)) {
				continue;
			}

			FreeMediaType(mt);

			return !!(mt.majortype == MEDIATYPE_Video);
		}
		EndEnumPins
	}

	return IsVideoRenderer(GetCLSID(pBF));
}

[[nodiscard]] bool IsVideoRenderer(const CLSID clsid) {
	if ((clsid == CLSID_VideoRendererDefault)
		|| (clsid == CLSID_VideoRenderer)
		|| ((clsid == CLSID_EnhancedVideoRenderer))   // EVR
		|| ((clsid == CLSID_EVRAllocatorPresenter))   // EVR-CP
		|| ((clsid == CLSID_SyncAllocatorPresenter))  // Sync VR
		|| ((clsid == CLSID_VideoMixingRenderer))     // VMR-7
		|| ((clsid == CLSID_VideoMixingRenderer9))    // VMR-9
		|| ((clsid == CLSID_DXR))                     // Haali VR
		|| ((clsid == CLSID_DXRAllocatorPresenter))   // AP for Haali VR
		|| ((clsid == CLSID_madVR))                   // madVR
		|| ((clsid == CLSID_madVRAllocatorPresenter)) // AP for madVR
		|| ((clsid == CLSID_MPCVR))                   // MPC VR
		|| ((clsid == CLSID_MPCVRAllocatorPresenter)) // AP for MPC VR
		|| (clsid == CLSID_FrankyRenderer)
		|| (clsid == CLSID_FrankyAllocatorPresenter)
		|| (clsid == CLSID_OverlayMixer)) {
		return true;
	}

	return false;
}

[[nodiscard]] bool IsAudioWaveRenderer(IBaseFilter* const pBF){
	int nIn, nOut, nInC, nOutC;
	CountPins(pBF, nIn, nOut, nInC, nOutC);

	if ((nInC > 0) && (nOut == 0) && (CComQIPtr<IBasicAudio>(pBF))) {
		BeginEnumPins(pBF, pEP, pPin) {
			AM_MEDIA_TYPE mt;
			if (S_OK != pPin->ConnectionMediaType(&mt)) {
				continue;
			}
			FreeMediaType(mt);

			return !!(mt.majortype == MEDIATYPE_Audio);
		}
		EndEnumPins
	}

	CLSID clsid{ GUID_NULL };
	pBF->GetClassID(&clsid);

	return ((// system
			clsid == CLSID_DSoundRender) ||
			(clsid == CLSID_AudioRender) ||
			(// internal
			clsid == CLSID_MpcAudioRenderer) ||
			(clsid == __uuidof(CNullAudioRenderer)) ||
			(clsid == __uuidof(CNullUAudioRenderer)) ||
			(// external
			clsid == CLSID_ReClock) ||
			(clsid == CLSID_SanearAudioRenderer) ||
			(clsid == GUIDFromCString(L"{EC9ED6FC-7B03-4cb6-8C01-4EABE109F26B}")) || (// MediaPortal Audio Renderer
			clsid == GUIDFromCString(L"{50063380-2B2F-4855-9A1E-40FCA344C7AC}")) || (// Surodev ASIO Renderer
			clsid == GUIDFromCString(L"{8DE31E85-10FC-4088-8861-E0EC8E70744A}")) || (// MultiChannel ASIO Renderer
			clsid == GUIDFromCString(L"{205F9417-8EEF-40B4-91CF-C7C6A96936EF}")) || (// MBSE MultiChannel ASIO Renderer
			clsid == GUIDFromCString(L"{8A793BA1-CF7E-4F24-939F-288D13CA5787}"))    // ARE Audio Renderer
	);
}

[[nodiscard]] IBaseFilter* GetUpStreamFilter(IBaseFilter* const pBF, IPin* const pInputPin){
	return GetFilterFromPin(GetUpStreamPin(pBF, pInputPin));
}

[[nodiscard]] IPin* GetUpStreamPin(IBaseFilter* const pBF, IPin* const pInputPin){
	BeginEnumPins(pBF, pEP, pPin) {
		if (pInputPin && (pInputPin != pPin)) {
			continue;
		}

		PIN_DIRECTION dir;
		CComPtr<IPin> pPinConnectedTo;
		if ((SUCCEEDED(pPin->QueryDirection(&dir))) && (dir == PINDIR_INPUT)
				&& (SUCCEEDED(pPin->ConnectedTo(&pPinConnectedTo)))) {
			IPin* const pRet{ pPinConnectedTo.Detach() };
			pRet->Release();
			return pRet;
		}
	}
	EndEnumPins

	return nullptr;
}

[[nodiscard]] IBaseFilter* GetDownStreamFilter(IBaseFilter* const pBF, IPin* const pInputPin){
	return GetFilterFromPin(GetDownStreamPin(pBF, pInputPin));
}

[[nodiscard]] IPin* GetDownStreamPin(IBaseFilter* const pBF, IPin* const pInputPin){
	BeginEnumPins(pBF, pEP, pPin) {
		if (!pInputPin || (pInputPin == pPin)) {
			PIN_DIRECTION dir;
			CComPtr<IPin> pPinConnectedTo;
			if ((SUCCEEDED(pPin->QueryDirection(&dir))) && (dir == PINDIR_OUTPUT)
					&& (SUCCEEDED(pPin->ConnectedTo(&pPinConnectedTo)))) {
				IPin* const pRet{ pPinConnectedTo.Detach() };
				pRet->Release();
				return pRet;
			}
		}
	}
	EndEnumPins

	return nullptr;
}

[[nodiscard]] IPin* GetFirstPin(IBaseFilter* const pBF, const PIN_DIRECTION dir){
	if (!pBF) {
		return nullptr;
	}

	BeginEnumPins(pBF, pEP, pPin) {
		PIN_DIRECTION dir2;
		pPin->QueryDirection(&dir2);
		if (dir == dir2) {
			IPin* const pRet{ pPin.Detach() };
			pRet->Release();
			return pRet;
		}
	}
	EndEnumPins

	return nullptr;
}

[[nodiscard]] IPin* GetFirstDisconnectedPin(IBaseFilter* const pBF, const PIN_DIRECTION dir){
	if (!pBF) {
		return nullptr;
	}

	BeginEnumPins(pBF, pEP, pPin) {
		PIN_DIRECTION dir2;
		pPin->QueryDirection(&dir2);
		CComPtr<IPin> pPinTo;
		if ((dir == dir2) && (S_OK != pPin->ConnectedTo(&pPinTo))) {
			IPin* const pRet{ pPin.Detach() };
			pRet->Release();
			return pRet;
		}
	}
	EndEnumPins

	return nullptr;
}

[[nodiscard]] IBaseFilter* FindFilter(const LPCWSTR clsid, IFilterGraph* const pFG){
	CLSID clsid2;
	CLSIDFromString(CComBSTR(clsid), &clsid2);
	return FindFilter(clsid2, pFG);
}

[[nodiscard]] IBaseFilter* FindFilter(const CLSID& clsid, IFilterGraph* const pFG){
	BeginEnumFilters(pFG, pEF, pBF) {
		CLSID clsid2;
		if ((SUCCEEDED(pBF->GetClassID(&clsid2))) && (clsid == clsid2)) {
			return pBF;
		}
	}
	EndEnumFilters

	return nullptr;
}

[[nodiscard]] IPin* FindPin(IBaseFilter* const pBF, const PIN_DIRECTION direction, const AM_MEDIA_TYPE* const pRequestedMT){
	if (!pBF) {
		return nullptr;
	}

	PIN_DIRECTION	pindir;
	BeginEnumPins(pBF, pEP, pPin) {
		CComPtr<IPin>		pFellow;

		if ((SUCCEEDED (pPin->QueryDirection(&pindir))) &&
				(pindir == direction) &&
				(pPin->ConnectedTo(&pFellow) == VFW_E_NOT_CONNECTED)) {
			BeginEnumMediaTypes(pPin, pEM, pmt) {
				if ((pmt->majortype == pRequestedMT->majortype) && (pmt->subtype == pRequestedMT->subtype)) {
					return (pPin);
				}
			}
			EndEnumMediaTypes(pmt)
		}
	}
	EndEnumPins

	return nullptr;
}

[[nodiscard]] IPin* FindPin(IBaseFilter* const pBF, const PIN_DIRECTION direction, const GUID majortype){
	if (!pBF) {
		return nullptr;
	}

	PIN_DIRECTION	pindir;
	BeginEnumPins(pBF, pEP, pPin) {

		if ((SUCCEEDED (pPin->QueryDirection(&pindir))) && (pindir == direction)) {
			BeginEnumMediaTypes(pPin, pEM, pmt) {
				if (pmt->majortype == majortype) {
					return (pPin);
				}
			}
			EndEnumMediaTypes(pmt)
		}
	}
	EndEnumPins

	return nullptr;
}

[[nodiscard]] CStringW GetFilterName(IBaseFilter* const pBF){
	CStringW name;

	if (pBF) {
		CFilterInfo fi;
		if (SUCCEEDED(pBF->QueryFilterInfo(&fi))) {
			name = fi.achName;
		}
	}

	return name;
}

[[nodiscard]] CStringW GetPinName(IPin* const pPin){
	CStringW name;
	CPinInfo pi;
	if (pPin && (SUCCEEDED(pPin->QueryPinInfo(&pi)))) {
		name = pi.achName;
	}

	return name;
}

[[nodiscard]] IFilterGraph* GetGraphFromFilter(IBaseFilter* const pBF){
	if (pBF) {
		CFilterInfo fi;
		if (SUCCEEDED(pBF->QueryFilterInfo(&fi))) {
			return fi.pGraph;
		}
	}
	return nullptr;
}

[[nodiscard]] IBaseFilter* GetFilterFromPin(IPin* const pPin){
	if (pPin) {
		CPinInfo pi;
		if (SUCCEEDED(pPin->QueryPinInfo(&pi))) {
			return pi.pFilter;
		}
	}
	return nullptr;
}

[[nodiscard]] IPin* AppendFilter(IPin* const pPin, const CStringW DisplayName, IGraphBuilder* const pGB){
	IPin* pRet{ pPin };

	std::list<CComPtr<IBaseFilter>> pFilters;

	do {
		if (!pPin || DisplayName.IsEmpty() || !pGB) {
			break;
		}

		CComPtr<IPin> pPinTo;
		PIN_DIRECTION dir;
		if ((FAILED(pPin->QueryDirection(&dir))) || (dir != PINDIR_OUTPUT) || (SUCCEEDED(pPin->ConnectedTo(&pPinTo)))) {
			break;
		}

		CComPtr<IBindCtx> pBindCtx;
		CreateBindCtx(0, &pBindCtx);

		CComPtr<IMoniker> pMoniker;
		ULONG chEaten;
		if (S_OK != MkParseDisplayName(pBindCtx, CComBSTR(DisplayName), &chEaten, &pMoniker)) {
			break;
		}

		CComPtr<IBaseFilter> pBF;
		if ((FAILED(pMoniker->BindToObject(pBindCtx, 0, IID_IBaseFilter, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pBF)))))) || !pBF) {
			break;
		}

		CComPtr<IPropertyBag> pPB;
		if (FAILED(pMoniker->BindToStorage(pBindCtx, 0, IID_IPropertyBag, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pPB)))))) {
			break;
		}

		CComVariant var;
		if (FAILED(pPB->Read(CComBSTR(L"FriendlyName"), &var, nullptr))) {
			break;
		}

		pFilters.emplace_back(pBF);
		BeginEnumFilters(pGB, pEnum, pBF2)
		pFilters.emplace_back(pBF2);
		EndEnumFilters

		if (FAILED(pGB->AddFilter(pBF, CStringW(var.bstrVal)))) {
			break;
		}

		BeginEnumFilters(pGB, pEnum, pBF2)
		if (!Contains(pFilters, pBF2) && (SUCCEEDED(pGB->RemoveFilter(pBF2)))) {
			pEnum->Reset();
		}
		EndEnumFilters

		pPinTo = GetFirstPin(pBF, PINDIR_INPUT);
		if (!pPinTo) {
			pGB->RemoveFilter(pBF);
			break;
		}

		HRESULT hr;
		if (FAILED(hr = pGB->ConnectDirect(pPin, pPinTo, nullptr))) {
			hr = pGB->Connect(pPin, pPinTo);
			pGB->RemoveFilter(pBF);
			break;
		}

		BeginEnumFilters(pGB, pEnum, pBF2)
		if (!Contains(pFilters, pBF2) && (SUCCEEDED(pGB->RemoveFilter(pBF2)))) {
			pEnum->Reset();
		}
		EndEnumFilters

		pRet = GetFirstPin(pBF, PINDIR_OUTPUT);
		if (!pRet) {
			pRet = pPin;
			pGB->RemoveFilter(pBF);
			break;
		}
	} while (false);

	return pRet;
}

[[nodiscard]] IPin* InsertFilter(IPin* const pPin, const CStringW DisplayName, IGraphBuilder* const pGB){
	IPin* pPinPtr{ pPin };
	do {
		if (!pPinPtr || DisplayName.IsEmpty() || !pGB) {
			break;
		}

		PIN_DIRECTION dir;
		if (FAILED(pPinPtr->QueryDirection(&dir))) {
			break;
		}

		CComPtr<IPin> pFrom, pTo;

		if (dir == PINDIR_INPUT) {
			pPinPtr->ConnectedTo(&pFrom);
			pTo = pPinPtr;
		} else if (dir == PINDIR_OUTPUT) {
			pFrom = pPinPtr;
			pPinPtr->ConnectedTo(&pTo);
		}

		if (!pFrom || !pTo) {
			break;
		}

		CComPtr<IBindCtx> pBindCtx;
		CreateBindCtx(0, &pBindCtx);

		CComPtr<IMoniker> pMoniker;
		ULONG chEaten;
		if (S_OK != MkParseDisplayName(pBindCtx, CComBSTR(DisplayName), &chEaten, &pMoniker)) {
			break;
		}

		CComPtr<IBaseFilter> pBF;
		if ((FAILED(pMoniker->BindToObject(pBindCtx, 0, IID_IBaseFilter, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pBF)))))) || !pBF) {
			break;
		}

		CComPtr<IPropertyBag> pPB;
		if (FAILED(pMoniker->BindToStorage(pBindCtx, 0, IID_IPropertyBag, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pPB)))))) {
			break;
		}

		CComVariant var;
		if (FAILED(pPB->Read(CComBSTR(L"FriendlyName"), &var, nullptr))) {
			break;
		}

		if (FAILED(pGB->AddFilter(pBF, CStringW(var.bstrVal)))) {
			break;
		}

		const CComPtr<IPin> pFromTo{ GetFirstPin(pBF, PINDIR_INPUT) };
		if (!pFromTo) {
			pGB->RemoveFilter(pBF);
			break;
		}

		if ((FAILED(pGB->Disconnect(pFrom))) || (FAILED(pGB->Disconnect(pTo)))) {
			pGB->RemoveFilter(pBF);
			pGB->ConnectDirect(pFrom, pTo, nullptr);
			break;
		}

		HRESULT hr;
		if (FAILED(hr = pGB->ConnectDirect(pFrom, pFromTo, nullptr))) {
			pGB->RemoveFilter(pBF);
			pGB->ConnectDirect(pFrom, pTo, nullptr);
			break;
		}

		const CComPtr<IPin> pToFrom{ GetFirstPin(pBF, PINDIR_OUTPUT) };
		if (!pToFrom) {
			pGB->RemoveFilter(pBF);
			pGB->ConnectDirect(pFrom, pTo, nullptr);
			break;
		}

		if (FAILED(pGB->ConnectDirect(pToFrom, pTo, nullptr))) {
			pGB->RemoveFilter(pBF);
			pGB->ConnectDirect(pFrom, pTo, nullptr);
			break;
		}

		pPinPtr = pToFrom;
	} while (false);

	return pPinPtr;
}

void ExtractMediaTypes(IPin* const pPin, std::vector<GUID>& types)
{
	types.clear();

	BeginEnumMediaTypes(pPin, pEM, pmt) {
		bool fFound{ false };

		for (std::size_t i{ 0U }; i < types.size(); i += 2) {
			if ((types[i] == pmt->majortype) && (types[i+1] == pmt->subtype)) {
				fFound = true;
				break;
			}
		}

		if (!fFound) {
			types.push_back(pmt->majortype);
			types.push_back(pmt->subtype);
		}
	}
	EndEnumMediaTypes(pmt)
}

void ExtractMediaTypes(IPin* const pPin, std::list<PinType>& types)
{
	types.clear();

	BeginEnumMediaTypes(pPin, pEM, pmt) {
		bool fFound{ false };

		for (const auto& type : types) {
			if ((type.major == pmt->majortype) && (type.sub == pmt->subtype)) {
				fFound = true;
				break;
			}
		}

		if (!fFound) {
			types.push_back({ pmt->majortype, pmt->subtype });
		}
	}
	EndEnumMediaTypes(pmt)
}

void ExtractMediaTypes(IPin* const pPin, std::list<CMediaType>& mts)
{
	mts.clear();

	BeginEnumMediaTypes(pPin, pEM, pmt) {
		bool fFound{ false };

		for (const auto& mt : mts) {
			if ((mt.majortype == pmt->majortype) && (mt.subtype == pmt->subtype)) {
				fFound = true;
				break;
			}
		}

		if (!fFound) {
			mts.emplace_back(*pmt);
		}
	}
	EndEnumMediaTypes(pmt)
}

[[nodiscard]] CLSID GetCLSID(IBaseFilter* const pBF){
	CLSID clsid{ GUID_NULL };
	if (pBF) {
		pBF->GetClassID(&clsid);
	}
	return clsid;
}

[[nodiscard]] CLSID GetCLSID(IPin* const pPin){
	return GetCLSID(GetFilterFromPin(pPin));
}

[[nodiscard]] bool IsCLSIDRegistered(const LPCWSTR clsid) {
	const CStringW rootkey1{L"CLSID\\"};
	const CStringW rootkey2{L"CLSID\\{083863F1-70DE-11d0-BD40-00A0C911CE86}\\Instance\\"};

	return (ERROR_SUCCESS == CRegKey().Open(HKEY_CLASSES_ROOT, rootkey1 + clsid, KEY_READ))
		   || (ERROR_SUCCESS == CRegKey().Open(HKEY_CLASSES_ROOT, rootkey2 + clsid, KEY_READ));
}

[[nodiscard]] bool IsCLSIDRegistered(const CLSID& clsid) {
	bool fRet{ false };

	LPOLESTR pStr{ nullptr };
	if ((S_OK == StringFromCLSID(clsid, &pStr)) && pStr) {
		fRet = IsCLSIDRegistered(CStringW(pStr));
		::CoTaskMemFree(pStr);
	}

	return fRet;
}

[[nodiscard]] HRESULT CheckFilterCLSID(const CLSID& clsid) {
	LPOLESTR pStr{ nullptr };
	if ((S_OK == StringFromCLSID(clsid, &pStr)) && pStr) {
		const CStringW str_clsid{pStr};
		::CoTaskMemFree(pStr);

		CRegKey key;
		if (ERROR_SUCCESS == key.Open(HKEY_CLASSES_ROOT, L"CLSID\\{083863F1-70DE-11D0-BD40-00A0C911CE86}\\Instance\\" + str_clsid, KEY_READ)) {
			std::array<WCHAR, MAX_PATH> buf{};
			ULONG len{ static_cast<ULONG>(MAX_PATH) };
			if ((ERROR_SUCCESS == key.Open(HKEY_CLASSES_ROOT, L"CLSID\\" + str_clsid + L"\\InprocServer32", KEY_READ))
					&& (ERROR_SUCCESS == key.QueryStringValue(nullptr, buf.data(), &len))
					&& ::PathFileExistsW(buf.data())) {

				return S_OK; // installed and available
			}

			return S_FALSE; // installed but not available
		}
	}

	return E_FAIL; // not installed
}

void CStringToBin(const CStringW str, std::vector<BYTE>& data)
{
	CStringW strValue{ str };
	strValue.Trim();
	ASSERT((strValue.GetLength()&1) == 0);
	data.reserve(strValue.GetLength()/2);

	BYTE b{ 0U };
	for (int i{ 0 }, len{ strValue.GetLength() }; i < len; ++i) {
		WCHAR ch{ static_cast<WCHAR>(strValue[i]) };
		if ((ch >= '0') && (ch <= '9')) {
			ch -= '0';
		}
		else if ((ch >= 'A') && (ch <= 'F')) {
			ch -= ('A'-10);
		}
		else if ((ch >= 'a') && (ch <= 'f')) {
			ch -= ('a'-10);
		}
		else {
			break;
		}

		if (i & 1) {
			b |= static_cast<BYTE>(ch);
			data.push_back(b);
		} else {
			b = static_cast<BYTE>(ch) << 4;
		}
	}
}

[[nodiscard]] CStringW BinToCString(const BYTE* const ptr, const std::size_t len){
	const BYTE* ptrPtr{ ptr };
	CStringW ret;
	WCHAR high, low;
	std::size_t remaining{ len };

	while (remaining-- > 0) {
		high = *ptrPtr >> 4;
		high += (high >= 10) ? ('A'-10) : '0';
		low = *ptrPtr & 0xf;
		low += (low >= 10) ? ('A'-10) : '0';

		ret.AppendChar(high);
		ret.AppendChar(low);

		++ptrPtr;
	}

	return ret;
}

[[nodiscard]] TimeCode_t ReftimeToTimecode(const REFERENCE_TIME rt) {
	TimeCode_t timecode;

	lldiv_t d { rt / 10000, 0 };

	d = std::lldiv(d.quot, 1000);
	timecode.Milliseconds = static_cast<std::int16_t>(d.rem);

	d = std::lldiv(d.quot, 60);
	timecode.Seconds = static_cast<std::int8_t>(d.rem);

	d = std::lldiv(d.quot, 60);
	timecode.Hours = static_cast<std::int32_t>(d.quot);
	timecode.Minutes = static_cast<std::int8_t>(d.rem);

	return timecode;
}

[[nodiscard]] TimeCode_t ReftimeToHMS(const REFERENCE_TIME rt) {
	TimeCode_t timecode;

	lldiv_t d { (rt + 5000000) / 10000000, 0 };

	d = std::lldiv(d.quot, 60);
	timecode.Seconds = static_cast<std::int8_t>(d.rem);
	timecode.Milliseconds = 0;

	d = std::lldiv(d.quot, 60);
	timecode.Hours = static_cast<std::int32_t>(d.quot);
	timecode.Minutes = static_cast<std::int8_t>(d.rem);

	return timecode;
}

[[nodiscard]] REFERENCE_TIME TimecodeToReftime(const TimeCode_t tc) {
	return (((static_cast<REFERENCE_TIME>(tc.Hours) * 60 + tc.Minutes) * 60 + tc.Seconds) * 1000 + tc.Milliseconds) * 10000;
}

// hh:mm::ss.millisec
CStringW ReftimeToString(const REFERENCE_TIME rt, const bool showZeroHours /* = true*/)
{
	if (rt == INVALID_TIME) {
		return L"INVALID TIME";
	}

	const TimeCode_t tc{ ReftimeToTimecode(rt) };
	CStringW str;
	if (tc.Hours || showZeroHours) {
		str.Format(L"%02d:%02d:%02d.%03d", tc.Hours, tc.Minutes, tc.Seconds, tc.Milliseconds);
	} else {
		str.Format(L"%02d:%02d.%03d", tc.Minutes, tc.Seconds, tc.Milliseconds);
	}

	return str;
}

// hour, minute, second (round)
CStringW ReftimeToString2(const REFERENCE_TIME rt, const bool showZeroHours /* = true*/)
{
	if (rt == INVALID_TIME) {
		return L"INVALID TIME";
	}

	const TimeCode_t tc{ ReftimeToHMS(rt) };
	CStringW str;
	if (tc.Hours || showZeroHours) {
		str.Format(L"%02d:%02d:%02d", tc.Hours, tc.Minutes, tc.Seconds);
	} else {
		str.Format(L"%02d:%02d", tc.Minutes, tc.Seconds);
	}

	return str;
}

DVD_HMSF_TIMECODE RT2HMSF(const REFERENCE_TIME rt, const double fps) // use to remember the current position
{
	const DVD_HMSF_TIMECODE hmsf {
		static_cast<BYTE>(((rt/10000000/60/60))),
		static_cast<BYTE>(((rt/10000000/60)%60)),
		static_cast<BYTE>(((rt/10000000)%60)),
		static_cast<BYTE>((1.0*((rt/10000)%1000) * fps / 1000))
	};

	return hmsf;
}

DVD_HMSF_TIMECODE RT2HMS_r(const REFERENCE_TIME rt) // use only for information (for display on the screen)
{
	const REFERENCE_TIME rounded{ (rt + 5000000) / 10000000 };
	const DVD_HMSF_TIMECODE hmsf {
		static_cast<BYTE>((rounded / 3600)),
		static_cast<BYTE>((rounded / 60 % 60)),
		static_cast<BYTE>((rounded % 60)),
		0
	};

	return hmsf;
}

[[nodiscard]] REFERENCE_TIME HMSF2RT(const DVD_HMSF_TIMECODE hmsf, const double fps) {
	DVD_HMSF_TIMECODE timecode{ hmsf };
	double frameRate{ fps };
	if (frameRate == 0) {
		timecode.bFrames = 0;
		frameRate = 1;
	}
	return static_cast<REFERENCE_TIME>((((static_cast<REFERENCE_TIME>(timecode.bHours)*60+timecode.bMinutes)*60+timecode.bSeconds)*1000+1.0*timecode.bFrames*1000/frameRate))*10000;
}

[[nodiscard]] const BITMAPINFOHEADER* GetBitmapInfoHeader(const AM_MEDIA_TYPE* const pmt) {
	if (pmt && (pmt->pbFormat)) {
		if ((pmt->formattype == FORMAT_VideoInfo2) || (pmt->formattype == FORMAT_MPEG2_VIDEO) || (pmt->formattype == FORMAT_DiracVideoInfo)) {
			VIDEOINFOHEADER2* vih2{ reinterpret_cast<VIDEOINFOHEADER2*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))) };
			return &vih2->bmiHeader;
		}
		else if ((pmt->formattype == FORMAT_VideoInfo) || (pmt->formattype == FORMAT_MPEGVideo)) {
			VIDEOINFOHEADER* vih{ reinterpret_cast<VIDEOINFOHEADER*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))) };
			return &vih->bmiHeader;
		}
	}

	return nullptr;
}

[[nodiscard]] bool ExtractBIH(const AM_MEDIA_TYPE* const pmt, BITMAPINFOHEADER* const bih){
	if (pmt && bih) {
		if (auto pBIH{ GetBitmapInfoHeader(pmt) }) {
			std::memcpy(bih, pBIH, sizeof(BITMAPINFOHEADER));
			return true;
		} else {
			std::memset(bih, 0, sizeof(*bih));
		}
	}

	return false;
}

[[nodiscard]] bool ExtractBIH(IMediaSample* const pMS, BITMAPINFOHEADER* const bih){
	AM_MEDIA_TYPE* pmt{ nullptr };
	pMS->GetMediaType(&pmt);
	if (pmt) {
		const bool fRet{ static_cast<bool>(ExtractBIH(pmt, bih)) };
		DeleteMediaType(pmt);
		return fRet;
	}

	return false;
}

[[nodiscard]] bool ExtractAvgTimePerFrame(const AM_MEDIA_TYPE* const pmt, REFERENCE_TIME& rtAvgTimePerFrame) {
	if (pmt->formattype==FORMAT_VideoInfo) {
		rtAvgTimePerFrame = (reinterpret_cast<VIDEOINFOHEADER*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))))->AvgTimePerFrame;
	} else if (pmt->formattype==FORMAT_VideoInfo2) {
		rtAvgTimePerFrame = (reinterpret_cast<VIDEOINFOHEADER2*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))))->AvgTimePerFrame;
	} else if (pmt->formattype==FORMAT_MPEGVideo) {
		rtAvgTimePerFrame = (reinterpret_cast<MPEG1VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))))->hdr.AvgTimePerFrame;
	} else if (pmt->formattype==FORMAT_MPEG2Video) {
		rtAvgTimePerFrame = (reinterpret_cast<MPEG2VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))))->hdr.AvgTimePerFrame;
	} else {
		return false;
	}

	if (rtAvgTimePerFrame < 1) { // invalid value
		rtAvgTimePerFrame = 1;
	}

	return true;
}

[[nodiscard]] bool ExtractDim(const AM_MEDIA_TYPE* const pmt, int& w, int& h, int& arx, int& ary) {
	w = h = arx = ary = 0;

	if ((pmt->formattype == FORMAT_VideoInfo) || (pmt->formattype == FORMAT_MPEGVideo)) {
		VIDEOINFOHEADER* const vih{ reinterpret_cast<VIDEOINFOHEADER*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))) };
		w = vih->bmiHeader.biWidth;
		h = std::abs(vih->bmiHeader.biHeight);
		arx = w * vih->bmiHeader.biYPelsPerMeter;
		ary = h * vih->bmiHeader.biXPelsPerMeter;
	} else if ((pmt->formattype == FORMAT_VideoInfo2) || (pmt->formattype == FORMAT_MPEG2_VIDEO) || (pmt->formattype == FORMAT_DiracVideoInfo)) {
		VIDEOINFOHEADER2* const vih{ reinterpret_cast<VIDEOINFOHEADER2*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))) };
		w = vih->bmiHeader.biWidth;
		h = std::abs(vih->bmiHeader.biHeight);
		arx = vih->dwPictAspectRatioX;
		ary = vih->dwPictAspectRatioY;
	} else {
		return false;
	}

	if (!arx || !ary) {
		BYTE* ptr{ nullptr };
		DWORD len{ 0U };

		if (pmt->formattype == FORMAT_MPEGVideo) {
			ptr = (reinterpret_cast<MPEG1VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))))->bSequenceHeader;
			len = (reinterpret_cast<MPEG1VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))))->cbSequenceHeader;

			if (ptr && (len >= 8) && (GETU32(ptr) == 0xb3010000)) {
				w = (ptr[4]<<4)|(ptr[5]>>4);
				h = ((ptr[5]&0xf)<<8)|ptr[6];
				const std::array<float, 16U> ar{
					1.0000f,1.0000f,0.6735f,0.7031f,
					0.7615f,0.8055f,0.8437f,0.8935f,
					0.9157f,0.9815f,1.0255f,1.0695f,
					1.0950f,1.1575f,1.2015f,1.0000f,
				};
				arx = static_cast<int>((static_cast<float>(w) / ar[ptr[7]>>4] + 0.5));
				ary = h;
			}
		} else if (pmt->formattype == FORMAT_MPEG2_VIDEO) {
			ptr = reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>((reinterpret_cast<MPEG2VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))))->dwSequenceHeader)));
			len = (reinterpret_cast<MPEG2VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat))))->cbSequenceHeader;

			if (ptr && (len >= 8) && (GETU32(ptr) == 0xb3010000)) {
				w = (ptr[4]<<4)|(ptr[5]>>4);
				h = ((ptr[5]&0xf)<<8)|ptr[6];
				struct ar_t {
					int x, y;
				};

				std::array<ar_t, 5U> ar{{{w,h},{4,3},{16,9},{221,100},{w,h}}};
				const int i{ static_cast<int>(std::clamp(ptr[7]>>4, 1, 5) - 1) };
				arx = ar[i].x;
				ary = ar[i].y;
			}
		}
	}

	if (!arx || !ary) {
		arx = w;
		ary = h;
	}

	ReduceDim(arx, ary);

	return true;
}

[[nodiscard]] UINT GetExColorInfo(const AM_MEDIA_TYPE* const pmt){
	if (pmt) {
		VIDEOINFOHEADER2* pVIH2{ nullptr };

		if ((pmt->formattype == FORMAT_VideoInfo2) || (pmt->formattype == FORMAT_MPEG2_VIDEO) || (pmt->formattype == FORMAT_DiracVideoInfo)) {
			pVIH2 = reinterpret_cast<VIDEOINFOHEADER2*>(const_cast<void*>(static_cast<const void*>(pmt->pbFormat)));

			if (pVIH2 && (pVIH2->dwControlFlags & (AMCONTROL_USED | AMCONTROL_COLORINFO_PRESENT))) {
				return pVIH2->dwControlFlags;
			}
		}
	}

	return 0;
}

[[nodiscard]] bool MakeMPEG2MediaType(CMediaType& mt, BYTE* const seqhdr, const DWORD len, const int w, const int h){
	DWORD seqLen{ len };
	mt = CMediaType();

	if ((seqLen < 4) || (GETU32(seqhdr) != 0xb3010000)) {
		mt.majortype					= MEDIATYPE_Video;
		mt.subtype						= MEDIASUBTYPE_MPEG2_VIDEO;
		mt.formattype					= FORMAT_MPEG2Video;

		MPEG2VIDEOINFO* const vih{ reinterpret_cast<MPEG2VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(mt.AllocFormatBuffer(FIELD_OFFSET(MPEG2VIDEOINFO, dwSequenceHeader))))) };
		std::memset(mt.Format(), 0, mt.FormatLength());
		vih->hdr.bmiHeader.biSize		= sizeof(vih->hdr.bmiHeader);
		vih->hdr.bmiHeader.biWidth		= w;
		vih->hdr.bmiHeader.biHeight		= h;
		vih->hdr.bmiHeader.biPlanes		= 1;
		vih->hdr.bmiHeader.biBitCount	= 12;
		vih->hdr.bmiHeader.biSizeImage	= DIBSIZE(vih->hdr.bmiHeader);

		vih->cbSequenceHeader		= 0;

		return true;
	}

	BYTE* seqhdr_ext{ nullptr };
	BYTE* seqhdr_end{ seqhdr + 7 };

	while (seqhdr_end < (seqhdr + seqLen - 6)) {
		if (GETU32(seqhdr_end) == 0xb5010000) {
			seqhdr_ext = seqhdr_end;
			seqhdr_end += 10;
			seqLen = static_cast<DWORD>((seqhdr_end - seqhdr));
			break;
		}
		++seqhdr_end;
	}

	mt.majortype					= MEDIATYPE_Video;
	mt.subtype						= MEDIASUBTYPE_MPEG2_VIDEO;
	mt.formattype					= FORMAT_MPEG2Video;

	MPEG2VIDEOINFO* const vih{ reinterpret_cast<MPEG2VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(mt.AllocFormatBuffer(FIELD_OFFSET(MPEG2VIDEOINFO, dwSequenceHeader) + seqLen)))) };
	std::memset(mt.Format(), 0, mt.FormatLength());
	vih->hdr.bmiHeader.biSize		= sizeof(vih->hdr.bmiHeader);
	vih->hdr.bmiHeader.biWidth		= w;
	vih->hdr.bmiHeader.biHeight		= h;
	vih->hdr.bmiHeader.biPlanes		= 1;
	vih->hdr.bmiHeader.biBitCount	= 12;
	vih->hdr.bmiHeader.biSizeImage	= DIBSIZE(vih->hdr.bmiHeader);


	BYTE* const pSequenceHeader{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(vih->dwSequenceHeader))) };
	std::memcpy(pSequenceHeader, seqhdr, seqLen);
	vih->cbSequenceHeader		= seqLen;

	static const std::array<DWORD, 8U> profile{
		0, AM_MPEG2Profile_High, AM_MPEG2Profile_SpatiallyScalable, AM_MPEG2Profile_SNRScalable,
		AM_MPEG2Profile_Main, AM_MPEG2Profile_Simple, 0, 0
	};

	static const std::array<DWORD, 16U> level{
		0, 0, 0, 0,
		AM_MPEG2Level_High, 0, AM_MPEG2Level_High1440, 0,
		AM_MPEG2Level_Main, 0, AM_MPEG2Level_Low, 0,
		0, 0, 0, 0
	};

	if (seqhdr_ext && ((seqhdr_ext[4] & 0xf0) == 0x10)) {
		vih->dwProfile	= profile[seqhdr_ext[4] & 0x07];
		vih->dwLevel	= level[seqhdr_ext[5] >> 4];
	}

	return true;
}

[[nodiscard]] bool CreateFilter(const CStringW DisplayName, IBaseFilter** const ppBF, CStringW& FriendlyName){
	if (!ppBF) {
		return false;
	}

	*ppBF = nullptr;
	FriendlyName.Empty();

	CComPtr<IBindCtx> pBindCtx;
	CreateBindCtx(0, &pBindCtx);

	CComPtr<IMoniker> pMoniker;
	ULONG chEaten;
	if (S_OK != MkParseDisplayName(pBindCtx, CComBSTR(DisplayName), &chEaten, &pMoniker)) {
		return false;
	}

	if ((FAILED(pMoniker->BindToObject(pBindCtx, 0, IID_IBaseFilter, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(ppBF)))))) || !*ppBF) {
		return false;
	}

	CComPtr<IPropertyBag> pPB;
	CComVariant var;
	if ((SUCCEEDED(pMoniker->BindToStorage(pBindCtx, 0, IID_IPropertyBag, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pPB))))))
			&& (SUCCEEDED(pPB->Read(CComBSTR(L"FriendlyName"), &var, nullptr)))) {
		FriendlyName = var.bstrVal;
	}

	return true;
}

[[nodiscard]] bool HasMediaType(IFilterGraph * const pFilterGraph, const GUID &mediaType){
	CheckPointer(pFilterGraph, false);
	bool bFound{ false };

	BeginEnumFilters(pFilterGraph, pEF, pBF)
		BeginEnumPins(pBF, pEP, pPin)
			PIN_DIRECTION dir;
			if ((SUCCEEDED(pPin->QueryDirection(&dir))) && (dir == PINDIR_OUTPUT)) {
				CComPtr<IPin> pPinConnectedTo;
				if (SUCCEEDED(pPin->ConnectedTo(&pPinConnectedTo))) {
					BeginEnumMediaTypes(pPin, pEM, pmt)
						if ((pmt->majortype == mediaType) || (pmt->subtype == mediaType)) {
							bFound = true;
							break;
						}
					EndEnumMediaTypes(pmt)
				}
			}
			if (bFound) {
				break;
			}
		EndEnumPins
		if (bFound) {
			break;
		}
	EndEnumFilters

	return bFound;
}

[[nodiscard]] IBaseFilter* AppendFilter(IPin* const pPin, IMoniker* const pMoniker, IGraphBuilder* const pGB){
	do {
		if (!pPin || !pMoniker || !pGB) {
			break;
		}

		{
			CComPtr<IPin> pPinTo;
			PIN_DIRECTION dir;
			if ((FAILED(pPin->QueryDirection(&dir))) || (dir != PINDIR_OUTPUT) || (SUCCEEDED(pPin->ConnectedTo(&pPinTo)))) {
				break;
			}
		}

		CComPtr<IBindCtx> pBindCtx;
		CreateBindCtx(0, &pBindCtx);

		CComPtr<IPropertyBag> pPB;
		if (FAILED(pMoniker->BindToStorage(pBindCtx, 0, IID_IPropertyBag, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pPB)))))) {
			break;
		}

		CComVariant var;
		if (FAILED(pPB->Read(CComBSTR(L"FriendlyName"), &var, nullptr))) {
			break;
		}

		CComPtr<IBaseFilter> pBF;
		if ((FAILED(pMoniker->BindToObject(pBindCtx, 0, IID_IBaseFilter, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pBF)))))) || !pBF) {
			break;
		}

		if (FAILED(pGB->AddFilter(pBF, CStringW(var.bstrVal)))) {
			break;
		}

		BeginEnumPins(pBF, pEP, pPinTo) {
			PIN_DIRECTION dir;
			if ((FAILED(pPinTo->QueryDirection(&dir))) || (dir != PINDIR_INPUT)) {
				continue;
			}

			if (SUCCEEDED(pGB->ConnectDirect(pPin, pPinTo, nullptr))) {
				return pBF;
			}
		}
		EndEnumFilters

		pGB->RemoveFilter(pBF);
	} while (false);

	return nullptr;
}

[[nodiscard]] CStringW GetFriendlyName(const CStringW DisplayName) {
	CStringW FriendlyName;

	CComPtr<IBindCtx> pBindCtx;
	CreateBindCtx(0, &pBindCtx);

	CComPtr<IMoniker> pMoniker;
	ULONG chEaten;
	if (S_OK != MkParseDisplayName(pBindCtx, CComBSTR(DisplayName), &chEaten, &pMoniker)) {
		return L"";
	}

	CComPtr<IPropertyBag> pPB;
	CComVariant var;
	if ((SUCCEEDED(pMoniker->BindToStorage(pBindCtx, 0, IID_IPropertyBag, reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pPB))))))
			&& (SUCCEEDED(pPB->Read(CComBSTR(L"FriendlyName"), &var, nullptr)))) {
		FriendlyName = var.bstrVal;
	}

	return FriendlyName;
}

struct ExternalObject {
	CStringW path;
	HINSTANCE hInst;
	CLSID clsid;
};

static std::list<ExternalObject> s_extobjs;

[[nodiscard]] HRESULT LoadExternalObject(const LPCWSTR path, REFCLSID clsid, REFIID iid, void** const ppv){
	CheckPointer(ppv, E_POINTER);

	const CStringW fullpath{ MakeFullPath(path) };

	HINSTANCE hInst{ nullptr };
	bool fFound{ false };

	for (const auto& eo : s_extobjs) {
		if (!eo.path.CompareNoCase(fullpath)) {
			hInst = eo.hInst;
			fFound = true;
			break;
		}
	}

	HRESULT hr{ static_cast<HRESULT>(E_FAIL) };

	if (!hInst) {
		hInst = CoLoadLibrary(CComBSTR(fullpath), TRUE);
	}
	if (hInst) {
		using PDllGetClassObject = HRESULT (__stdcall *)(REFCLSID rclsid, REFIID riid, LPVOID* ppv);
		const PDllGetClassObject p{ reinterpret_cast<PDllGetClassObject>(::GetProcAddress(hInst, "DllGetClassObject")) };

		if (p && FAILED(hr = p(clsid, iid, ppv))) {
			CComPtr<IClassFactory> pCF;
			if (SUCCEEDED(hr = p(clsid, __uuidof(IClassFactory), reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(&pCF)))))) {
				hr = pCF->CreateInstance(nullptr, iid, ppv);
			}
		}
	}

	if (FAILED(hr) && hInst && !fFound) {
		CoFreeLibrary(hInst);
		return hr;
	}

	if (hInst && !fFound) {
		ExternalObject eo;
		eo.path = fullpath;
		eo.hInst = hInst;
		eo.clsid = clsid;
		s_extobjs.push_back(eo);
	}

	return hr;
}

[[nodiscard]] HRESULT LoadExternalFilter(const LPCWSTR path, REFCLSID clsid, IBaseFilter** const ppBF){
	return LoadExternalObject(path, clsid, __uuidof(IBaseFilter), reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(ppBF))));
}

[[nodiscard]] HRESULT LoadExternalPropertyPage(IPersist* const pP, REFCLSID clsid, IPropertyPage** const ppPP){
	CLSID clsid2{ GUID_NULL };
	if (FAILED(pP->GetClassID(&clsid2))) {
		return E_FAIL;
	}

	for (const auto& eo : s_extobjs) {
		if (eo.clsid == clsid2) {
			return LoadExternalObject(eo.path, clsid, __uuidof(IPropertyPage), reinterpret_cast<void**>(const_cast<void*>(static_cast<const void*>(ppPP))));
		}
	}

	return E_FAIL;
}

void UnloadExternalObjects() {
	for (auto& eo : s_extobjs) {
		CoFreeLibrary(eo.hInst);
	}
	s_extobjs.clear();
}

[[nodiscard]] CStringW MakeFullPath(const LPCWSTR path) {
	CStringW full{path};
	full.Replace('/', '\\');

	CStringW base{ GetProgramPath() };

	if ((full.GetLength() >= 2) && (full[0] == '\\') && (full[1] != '\\')) {
		StripToRoot(base);
		full = base + full.Mid(1);
	} else if (full.Find(L":\\") < 0) {
		RemoveFileSpec(base);
		full = base + L"\\" + full;
	}

	const CStringW c{ GetFullCannonFilePath(full) };
	return c;
}


bool IsLikelyFilePath(const CStringW& str) // simple file system path detector
{
	auto IsLatin { [](wchar_t ch) { return (((ch >= 'A') && (ch <= 'Z')) || ((ch >= 'a') && (ch <= 'z'))); } };

	if (str.GetLength() >= 4) {
		// local file path 'x:\'
		if ((str[1] == ':') && (str[2] == '\\') && IsLatin(str[0])) {
			return true;
		}

		if ((str.GetLength() >= 7) && (str[0] == '\\') && (str[1] == '\\')) {
			// net file path '\\servername'
			if (IsLatin(str[2]) || (str[2] == '-') || ((str[2] >= '0') && (str[2] <= '9'))) {
				return true;
			}
			// local file path with prefix '\\?\x:\'
			if ((str[2] == '?') && (str[3] == '\\') && (str[5] == ':') && (str[6] == '\\') && IsLatin(str[4])) {
				return true;
			}
		}
	}

	return false;
}

//

[[nodiscard]] GUID GUIDFromCString(const CStringW str) {
	GUID guid{ GUID_NULL };
	[[maybe_unused]] const HRESULT hr{ static_cast<HRESULT>(CLSIDFromString(CComBSTR(str), &guid)) };
	//ASSERT(SUCCEEDED(hr));
	return guid;
}

[[nodiscard]] HRESULT GUIDFromCString(const CStringW str, GUID& guid) {
	guid = GUID_NULL;
	return CLSIDFromString(CComBSTR(str), &guid);
}

[[nodiscard]] CStringW CStringFromGUID(const GUID& guid) {
	CStringW str;
	const int ret{ static_cast<int>(StringFromGUID2(guid, str.GetBuffer(39), 39)) };
	if (ret) {
		str.ReleaseBufferSetLength(ret - 1);
	} else {
		str.Empty();
	}
	return str;
}

[[nodiscard]] GUID GetMediaSubtypeGUID(const DWORD fourcc) {
	const GUID mediasubtype { fourcc, 0x0000, 0x0010, 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71 };
	return mediasubtype;
}

[[nodiscard]] bool GetMediaSubtypeFourcc(const GUID& subtype, DWORD& fourcc) {
	if (std::memcmp(&subtype.Data2, &MEDIASUBTYPE_YUY2.Data2, sizeof(GUID) - sizeof(GUID::Data1)) == 0) {
		fourcc = subtype.Data1;
		return true;
	}
	return false;
}

[[nodiscard]] int MakeAACInitData(BYTE* const pData, const int profile, const int freq, const int channels) {
	int srate_idx;
	int sampleRate{ freq };

	if (92017 <= sampleRate) {
		srate_idx = 0;
	} else if (75132 <= sampleRate) {
		srate_idx = 1;
	} else if (55426 <= sampleRate) {
		srate_idx = 2;
	} else if (46009 <= sampleRate) {
		srate_idx = 3;
	} else if (37566 <= sampleRate) {
		srate_idx = 4;
	} else if (27713 <= sampleRate) {
		srate_idx = 5;
	} else if (23004 <= sampleRate) {
		srate_idx = 6;
	} else if (18783 <= sampleRate) {
		srate_idx = 7;
	} else if (13856 <= sampleRate) {
		srate_idx = 8;
	} else if (11502 <= sampleRate) {
		srate_idx = 9;
	} else if (9391 <= sampleRate) {
		srate_idx = 10;
	} else {
		srate_idx = 11;
	}

	pData[0] = ((std::abs(profile) + 1) << 3) | ((srate_idx & 0xe) >> 1);
	pData[1] = ((srate_idx & 0x1) << 7) | (channels << 3);

	int ret{ 2 };

	if (profile < 0) {
		sampleRate *= 2;

		if (92017 <= sampleRate) {
			srate_idx = 0;
		} else if (75132 <= sampleRate) {
			srate_idx = 1;
		} else if (55426 <= sampleRate) {
			srate_idx = 2;
		} else if (46009 <= sampleRate) {
			srate_idx = 3;
		} else if (37566 <= sampleRate) {
			srate_idx = 4;
		} else if (27713 <= sampleRate) {
			srate_idx = 5;
		} else if (23004 <= sampleRate) {
			srate_idx = 6;
		} else if (18783 <= sampleRate) {
			srate_idx = 7;
		} else if (13856 <= sampleRate) {
			srate_idx = 8;
		} else if (11502 <= sampleRate) {
			srate_idx = 9;
		} else if (9391 <= sampleRate) {
			srate_idx = 10;
		} else {
			srate_idx = 11;
		}

		pData[2] = 0x2B7>>3;
		pData[3] = static_cast<BYTE>(((0x2B7<<5) | 5));
		pData[4] = (1<<7) | (srate_idx<<3);

		ret = 5;
	}

	return ret;
}

// filter registration helpers

[[nodiscard]] bool DeleteRegKey(const LPCWSTR pszKey, const LPCWSTR pszSubkey) {
	bool bOK{ false };

	HKEY hKey;
	LONG ec{ static_cast<LONG>(::RegOpenKeyExW(HKEY_CLASSES_ROOT, pszKey, 0, KEY_ALL_ACCESS, &hKey)) };
	if (ec == ERROR_SUCCESS) {
		if (pszSubkey != 0) {
			ec = ::RegDeleteKeyW(hKey, pszSubkey);
		}

		bOK = (ec == ERROR_SUCCESS);

		::RegCloseKey(hKey);
	}

	return bOK;
}

[[nodiscard]] bool SetRegKeyValue(const LPCWSTR pszKey, const LPCWSTR pszSubkey, const LPCWSTR pszValueName, const LPCWSTR pszValue) {
	bool bOK{ false };

	CStringW szKey{pszKey};
	if (pszSubkey != 0) {
		szKey += CStringW(L"\\") + pszSubkey;
	}

	HKEY hKey;
	LONG ec{ static_cast<LONG>(::RegCreateKeyExW(HKEY_CLASSES_ROOT, szKey, 0, 0, REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, 0, &hKey, 0)) };
	if (ec == ERROR_SUCCESS) {
		if (pszValue != 0) {
			ec = ::RegSetValueExW(hKey, pszValueName, 0, REG_SZ,
								 reinterpret_cast<BYTE*>(const_cast<LPWSTR>(pszValue)),
								 static_cast<DWORD>((std::wcslen(pszValue) + 1))* sizeof(WCHAR));
		}

		bOK = (ec == ERROR_SUCCESS);

		::RegCloseKey(hKey);
	}

	return bOK;
}

[[nodiscard]] bool SetRegKeyValue(const LPCWSTR pszKey, const LPCWSTR pszSubkey, const LPCWSTR pszValue) {
	return SetRegKeyValue(pszKey, pszSubkey, 0, pszValue);
}

void RegisterSourceFilter(const CLSID& clsid, const GUID& subtype2, const LPCWSTR chkbytes, const LPCWSTR ext, ...) {
	const CStringW null{ CStringFromGUID(GUID_NULL) };
	const CStringW majortype{ CStringFromGUID(MEDIATYPE_Stream) };
	const CStringW subtype{ CStringFromGUID(subtype2) };

	SetRegKeyValue(L"Media Type\\" + majortype, subtype, L"0", chkbytes);
	SetRegKeyValue(L"Media Type\\" + majortype, subtype, L"Source Filter", CStringFromGUID(clsid));

	DeleteRegKey(L"Media Type\\" + null, subtype);

	va_list marker;
	va_start(marker, ext);
	LPCWSTR extName{ ext };
	for (; extName; extName = va_arg(marker, LPCWSTR)) {
		DeleteRegKey(L"Media Type\\Extensions", extName);
	}
	va_end(marker);
}

void RegisterSourceFilter(const CLSID& clsid, const GUID& subtype2, const std::vector<LPCWSTR>& chkbytes, const LPCWSTR ext, ...)
{
	const CStringW null{ CStringFromGUID(GUID_NULL) };
	const CStringW majortype{ CStringFromGUID(MEDIATYPE_Stream) };
	const CStringW subtype{ CStringFromGUID(subtype2) };

	for (unsigned i{ 0U }; i < chkbytes.size(); ++i) {
		CStringW idx;
		idx.Format(L"%u", i);
		SetRegKeyValue(L"Media Type\\" + majortype, subtype, idx, chkbytes[i]);
	}

	SetRegKeyValue(L"Media Type\\" + majortype, subtype, L"Source Filter", CStringFromGUID(clsid));

	DeleteRegKey(L"Media Type\\" + null, subtype);

	va_list marker;
	va_start(marker, ext);
	LPCWSTR extName{ ext };
	for (; extName; extName = va_arg(marker, LPCWSTR)) {
		DeleteRegKey(L"Media Type\\Extensions", extName);
	}
	va_end(marker);
}


void UnRegisterSourceFilter(const GUID& subtype) {
	DeleteRegKey(L"Media Type\\" + CStringFromGUID(MEDIATYPE_Stream), CStringFromGUID(subtype));
}

[[nodiscard]] CStringW DVDtimeToString(const DVD_HMSF_TIMECODE dvd_tc, const bool showZeroHours) {
	CStringW str;
	if ((dvd_tc.bHours > 0) || showZeroHours) {
		str.Format(L"%02d:%02d:%02d", dvd_tc.bHours, dvd_tc.bMinutes, dvd_tc.bSeconds);
	} else {
		str.Format(L"%02d:%02d", dvd_tc.bMinutes, dvd_tc.bSeconds);
	}
	return str;
}

[[nodiscard]] REFERENCE_TIME StringToReftime(const LPCWSTR strVal) {
	REFERENCE_TIME rt{ 0 };
	int			 lHour{ 0 };
	int			 lMinute{ 0 };
	int			 lSecond{ 0 };
	int			 lMillisec{ 0 };

	if ((::swscanf_s(strVal, L"%02d:%02d:%02d.%03d", &lHour, &lMinute, &lSecond, &lMillisec) == 4)
			|| (::swscanf_s(strVal, L"%02d:%02d:%02d,%03d", &lHour, &lMinute, &lSecond, &lMillisec) == 4)) {
		rt = ((((lHour * 60) + lMinute) * 60 + lSecond) * MILLISECONDS + lMillisec) * (UNITS/MILLISECONDS);
	}

	return rt;
}

[[nodiscard]] REFERENCE_TIME StringToReftime2(const LPCWSTR strVal) {
	REFERENCE_TIME rt{ 0 };
	int			 lHour{ 0 };
	int			 lMinute{ 0 };
	int			 lSecond{ 0 };

	if (::swscanf_s(strVal, L"%02d:%02d:%02d", &lHour, &lMinute, &lSecond) == 3) {
		rt = (((lHour * 60) + lMinute) * 60 + lSecond) * UNITS;
	}

	return rt;
}

void TraceFilterInfo(IBaseFilter* const pBF){
	FILTER_INFO Info;
	if (SUCCEEDED (pBF->QueryFilterInfo(&Info))) {
		DLog(L" === Filter info : %s", Info.achName);
		BeginEnumPins(pBF, pEnum, pPin) {
			TracePinInfo(pPin);
		}

		EndEnumPins
		Info.pGraph->Release();
	}
}

void TracePinInfo(IPin* const pPin){
	PIN_INFO		PinInfo;
	FILTER_INFO		ConnectedFilterInfo;
	PIN_INFO		ConnectedInfo;
	CComPtr<IPin>	pConnected;
	std::memset(&ConnectedInfo, 0, sizeof(ConnectedInfo));
	std::memset(&ConnectedFilterInfo, 0, sizeof(ConnectedFilterInfo));
	if (SUCCEEDED (pPin->ConnectedTo  (&pConnected))) {
		pConnected->QueryPinInfo (&ConnectedInfo);
		ConnectedInfo.pFilter->QueryFilterInfo(&ConnectedFilterInfo);
		ConnectedInfo.pFilter->Release();
		ConnectedFilterInfo.pGraph->Release();
	}
	pPin->QueryPinInfo (&PinInfo);
	DLog(L"        %s (%s) -> %s (Filter %s)",
		  PinInfo.achName,
		  PinInfo.dir == PINDIR_OUTPUT ? L"Out" : L"In",
		  ConnectedInfo.achName,
		  ConnectedFilterInfo.achName);
	PinInfo.pFilter->Release();
}

const wchar_t *StreamTypeToName(const PES_STREAM_TYPE _Type)
{
	switch (_Type) {
		case VIDEO_STREAM_MPEG1:
				return L"MPEG-1";
		case VIDEO_STREAM_MPEG2:
				return L"MPEG-2";
		case AUDIO_STREAM_MPEG1:
				return L"MPEG-1";
		case AUDIO_STREAM_MPEG2:
				return L"MPEG-2";
		case VIDEO_STREAM_H264:
				return L"H.264";
		case AUDIO_STREAM_LPCM:
				return L"LPCM";
		case AUDIO_STREAM_AC3:
				return L"Dolby Digital";
		case AUDIO_STREAM_DTS:
				return L"DTS";
		case AUDIO_STREAM_AC3_TRUE_HD:
				return L"Dolby TrueHD";
		case AUDIO_STREAM_AC3_PLUS:
				return L"Dolby Digital Plus";
		case AUDIO_STREAM_DTS_HD:
				return L"DTS-HD HRA";
		case AUDIO_STREAM_DTS_HD_MASTER_AUDIO:
				return L"DTS-HD MA";
		case PRESENTATION_GRAPHICS_STREAM:
				return L"PGS";
		case INTERACTIVE_GRAPHICS_STREAM:
				return L"Interactive Graphics Stream";
		case SUBTITLE_STREAM:
				return L"Subtitle";
		case SECONDARY_AUDIO_AC3_PLUS:
				return L"Secondary Dolby Digital Plus";
		case SECONDARY_AUDIO_DTS_HD:
				return L"DTS Express";
		case VIDEO_STREAM_VC1:
				return L"VC-1";
	}
	return nullptr;
}

unsigned int lav_xiphlacing(unsigned char* const s, const unsigned int v)
{
	unsigned int n{ 0U };
	unsigned int remaining{ v };
	unsigned char* p{ s };

	while (remaining >= 0xff) {
		*p++ = 0xff;
		remaining -= 0xff;
		++n;
	}
	*p = remaining;
	++n;
	return n;
}

void getExtraData(const BYTE* const format, const GUID* const formattype, const ULONG formatlen, BYTE* const extra, unsigned int* const extralen)
{
	// code from LAV ...
	BYTE* extraPtr{ extra };
	const BYTE* extraposition{ nullptr };
	ULONG extralength{ 0U };
	if (*formattype == FORMAT_WaveFormatEx) {
		const WAVEFORMATEX* const wfex{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(format))) };
		if ((wfex->wFormatTag == WAVE_FORMAT_EXTENSIBLE) && (formatlen >= sizeof(WAVEFORMATEXTENSIBLE))) {
			extraposition = format + sizeof(WAVEFORMATEXTENSIBLE);
			// Protected against over-reads
			extralength = formatlen - sizeof(WAVEFORMATEXTENSIBLE);
		} else {
			extraposition = format + sizeof(WAVEFORMATEX);
			// Protected against over-reads
			extralength = formatlen - sizeof(WAVEFORMATEX);
		}
	} else if (*formattype == FORMAT_VorbisFormat2) {
		const VORBISFORMAT2* const vf2{ reinterpret_cast<VORBISFORMAT2*>(const_cast<void*>(static_cast<const void*>(format))) };
		unsigned offset{ 1U };
		if (extraPtr) {
			*extraPtr = 2;
			offset += lav_xiphlacing(extraPtr + offset, vf2->HeaderSize[0]);
			offset += lav_xiphlacing(extraPtr + offset, vf2->HeaderSize[1]);
			extraPtr += offset;
		} else {
			offset += (vf2->HeaderSize[0] / 255U) + 1U;
			offset += (vf2->HeaderSize[1] / 255U) + 1U;
		}
		extralength = vf2->HeaderSize[0] + vf2->HeaderSize[1] + vf2->HeaderSize[2];
		extralength = std::min(extralength, formatlen - static_cast<ULONG>(sizeof(VORBISFORMAT2)));

		if ((extraPtr) && (extralength)) {
			std::memcpy(extraPtr, format + sizeof(VORBISFORMAT2), extralength);
		}
		if (extralen) {
			*extralen = static_cast<unsigned int>(extralength) + offset;
		}

		return;
	} else if (*formattype == FORMAT_VideoInfo) {
		extraposition = format + sizeof(VIDEOINFOHEADER);
		extralength = formatlen - sizeof(VIDEOINFOHEADER);
	} else if (*formattype == FORMAT_VideoInfo2) {
		extraposition = format + sizeof(VIDEOINFOHEADER2);
		extralength = formatlen - sizeof(VIDEOINFOHEADER2);
	} else if (*formattype == FORMAT_MPEGVideo) {
		MPEG1VIDEOINFO* const mp1vi{ reinterpret_cast<MPEG1VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(format))) };
		extraposition = reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(mp1vi->bSequenceHeader)));
		extralength = std::min(mp1vi->cbSequenceHeader, formatlen - FIELD_OFFSET(MPEG1VIDEOINFO, bSequenceHeader[0]));
	} else if (*formattype == FORMAT_MPEG2Video) {
		MPEG2VIDEOINFO* const mp2vi{ reinterpret_cast<MPEG2VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(format))) };
		extraposition = reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(mp2vi->dwSequenceHeader)));
		extralength = std::min(mp2vi->cbSequenceHeader, formatlen - FIELD_OFFSET(MPEG2VIDEOINFO, dwSequenceHeader[0]));
	}

	if ((extraPtr) && (extralength)) {
		std::memcpy(extraPtr, extraposition, extralength);
	}
	if (extralen) {
		*extralen = extralength;
	}
}

[[nodiscard]] HRESULT CreateMPEG2VIfromAVC(CMediaType* const mt, BITMAPINFOHEADER* const pbmi, const REFERENCE_TIME AvgTimePerFrame, const CSize pictAR, BYTE* const extra, const std::size_t extralen){
	const RECT rc {0, 0, pbmi->biWidth, std::abs(pbmi->biHeight)};

	mt->majortype					= MEDIATYPE_Video;
	mt->formattype					= FORMAT_MPEG2Video;

	MPEG2VIDEOINFO* pm2vi{ reinterpret_cast<MPEG2VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(mt->AllocFormatBuffer(FIELD_OFFSET(MPEG2VIDEOINFO, dwSequenceHeader) + extralen)))) };
	std::memset(pm2vi, 0, mt->FormatLength());
	std::memcpy(&pm2vi->hdr.bmiHeader, pbmi, sizeof(BITMAPINFOHEADER));

	pm2vi->hdr.dwPictAspectRatioX	= pictAR.cx;
	pm2vi->hdr.dwPictAspectRatioY	= pictAR.cy;
	pm2vi->hdr.AvgTimePerFrame		= AvgTimePerFrame;
	pm2vi->hdr.rcSource				= pm2vi->hdr.rcTarget = rc;
	pm2vi->cbSequenceHeader			= 0;

	HRESULT hr{ static_cast<HRESULT>(S_OK) };

	if ((extralen > 5) && extra && (extra[0] == 1)) {
		pm2vi->dwProfile	= extra[1];
		pm2vi->dwLevel		= extra[3];
		pm2vi->dwFlags		= (extra[4] & 3) + 1;

		BYTE* src{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(extra))) + 5 };
		BYTE* dst{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(pm2vi->dwSequenceHeader))) };

		BYTE* const src_end{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(extra))) + extralen };
		BYTE* const dst_end{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(pm2vi->dwSequenceHeader))) + extralen };

		for (int i{ 0 }; i < 2; ++i) {
			for (int n{ static_cast<int>(*src++ & 0x1f) }; n > 0; --n) {
				const int len{ static_cast<int>(((src[0] << 8) | src[1]) + 2) };
				if ((src + len > src_end) || (dst + len > dst_end)) {
					ASSERT(0);
					break;
				}
				std::memcpy(dst, src, len);
				src += len;
				dst += len;
				pm2vi->cbSequenceHeader += len;
			}
		}
	} else {
		hr = E_FAIL;

		pm2vi->cbSequenceHeader = extralen;
		std::memcpy(&pm2vi->dwSequenceHeader[0], extra, extralen);
	}

	mt->subtype = FOURCCMap(pm2vi->hdr.bmiHeader.biCompression);
	mt->SetSampleSize(pbmi->biWidth * pbmi-> biHeight * 4);

	if (pm2vi->cbSequenceHeader < extralen) {
		mt->ReallocFormatBuffer(FIELD_OFFSET(MPEG2VIDEOINFO, dwSequenceHeader) + pm2vi->cbSequenceHeader);
	}

	return hr;
}

[[nodiscard]] HRESULT CreateMPEG2VIfromMVC(CMediaType* const mt, BITMAPINFOHEADER* const pbmi, const REFERENCE_TIME AvgTimePerFrame, const CSize pictAR, BYTE* const extra, const std::size_t extralen){
	BYTE* extraData{ extra };
	std::size_t extraSize{ extralen };
	// code from LAV Source ... thanks to it's author
	if ((extraSize > 8) && extraData && (extraData[0] == 1)) {
		// Find "mvcC" atom
		DWORD state{ 0U };
		std::size_t i{ 0U };
		for (; i < extraSize - 4; ++i) {
			state = (state << 8) | extraData[i];
			if (state == 'mvcC') {
				break;
			}
		}

		if ((i == extraSize) || (i < 8)) {
			return E_FAIL;
		}

		// Update pointers to the start of the mvcC atom
		extraData = extraData + i - 7;
		extraSize = extraSize - i + 7;
		DWORD atomSize{ static_cast<DWORD>(GETU32(extraData)) }; atomSize = FCC(atomSize);

		// verify size atom and actual size
		if (((atomSize + 4) > extraSize) || (extraSize < 14)) {
			return E_FAIL;
		}

		// Skip atom headers
		extraData += 8;
		extraSize -= 8;

		pbmi->biCompression = FCC('MVC1');
		return CreateMPEG2VIfromAVC(mt, pbmi, AvgTimePerFrame, pictAR, extraData, extraSize);
	}

	return E_FAIL;
}

HRESULT CreateMPEG2VISimple(CMediaType* const mt, BITMAPINFOHEADER* const pbmi, const REFERENCE_TIME AvgTimePerFrame, const CSize pictAR, BYTE* const extra, const std::size_t extralen, const DWORD dwProfile/* = 0*/, const DWORD dwLevel/* = 0*/, const DWORD dwFlags/* = 0*/)
{
	CheckPointer(mt, E_FAIL);

	const RECT rc {0, 0, pbmi->biWidth, std::abs(pbmi->biHeight)};

	mt->majortype					= MEDIATYPE_Video;
	mt->formattype					= FORMAT_MPEG2Video;

	MPEG2VIDEOINFO* pm2vi{ reinterpret_cast<MPEG2VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(mt->AllocFormatBuffer(FIELD_OFFSET(MPEG2VIDEOINFO, dwSequenceHeader) + extralen)))) };
	std::memset(pm2vi, 0, mt->FormatLength());
	std::memcpy(&pm2vi->hdr.bmiHeader, pbmi, sizeof(BITMAPINFOHEADER));

	pm2vi->hdr.dwPictAspectRatioX	= pictAR.cx;
	pm2vi->hdr.dwPictAspectRatioY	= pictAR.cy;
	pm2vi->hdr.AvgTimePerFrame		= AvgTimePerFrame;
	pm2vi->hdr.rcSource				= pm2vi->hdr.rcTarget = rc;

	pm2vi->dwProfile				= dwProfile;
	pm2vi->dwLevel					= dwLevel;
	pm2vi->dwFlags					= dwFlags;
	pm2vi->cbSequenceHeader			= extralen;
	std::memcpy(&pm2vi->dwSequenceHeader[0], extra, extralen);

	mt->subtype = FOURCCMap(pm2vi->hdr.bmiHeader.biCompression);

	return S_OK;
}

[[nodiscard]] HRESULT CreateAVCfromH264(CMediaType* const mt){
	CheckPointer(mt, E_FAIL);

	if (mt->formattype != FORMAT_MPEG2_VIDEO) {
		return E_FAIL;
	}

	MPEG2VIDEOINFO* pm2vi{ reinterpret_cast<MPEG2VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(mt->pbFormat))) };
	if (!pm2vi->cbSequenceHeader) {
		return E_FAIL;
	}

	const BYTE* const extra{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&pm2vi->dwSequenceHeader[0]))) };
	const DWORD extrasize{ static_cast<DWORD>(pm2vi->cbSequenceHeader) };

	const std::unique_ptr<BYTE[]> dst_ptr{new(std::nothrow) BYTE[extrasize]};
	if (!dst_ptr) {
		return E_FAIL;
	}

	const auto dst{ dst_ptr.get() };
	DWORD dstSize{ 0U };

	CH264Nalu Nalu;
	Nalu.SetBuffer(extra, extrasize);
	while (Nalu.ReadNext()) {
		if ((Nalu.GetType() == NALU_TYPE_SPS) || (Nalu.GetType() == NALU_TYPE_PPS)) {
			const std::size_t nalLength{ static_cast<std::size_t>(Nalu.GetDataLength()) };
			*(dst + dstSize++) = static_cast<BYTE>((nalLength >> 8));
			*(dst + dstSize++) = nalLength & 0xff;

			std::memcpy(dst + dstSize, Nalu.GetDataBuffer(), nalLength);
			dstSize += nalLength;
		}
	}

	if (dstSize) {
		pm2vi = reinterpret_cast<MPEG2VIDEOINFO*>(const_cast<void*>(static_cast<const void*>(mt->ReallocFormatBuffer(FIELD_OFFSET(MPEG2VIDEOINFO, dwSequenceHeader) + dstSize))));

		mt->subtype = MEDIASUBTYPE_AVC1;
		pm2vi->hdr.bmiHeader.biCompression = mt->subtype.Data1;

		if (!pm2vi->dwFlags) {
			pm2vi->dwFlags = 4;
		}

		pm2vi->cbSequenceHeader = dstSize;
		std::memcpy(&pm2vi->dwSequenceHeader[0], dst, dstSize);

		return S_OK;
	}

	return E_FAIL;
}

void CreateVorbisMediaType(CMediaType& mt, std::vector<CMediaType>& mts, const DWORD Channels, const DWORD SamplesPerSec, const DWORD BitsPerSample, const BYTE* const pData, const std::size_t Count)
{
	const BYTE* p{ pData };
	std::vector<int> sizes;
	int totalsize{ 0 };
	for (BYTE n{ static_cast<BYTE>(*p++) }; n > 0; --n) {
		int size{ 0 };
		do {
			size += *p;
		} while (*p++ == 0xff);
		sizes.push_back(size);
		totalsize += size;
	}
	sizes.push_back(Count - (p - pData) - totalsize);
	totalsize += sizes[sizes.size()-1];

	if (sizes.size() == 3U) {
		mt.subtype          = MEDIASUBTYPE_Vorbis2;
		mt.formattype       = FORMAT_VorbisFormat2;
		VORBISFORMAT2* const pvf2{ reinterpret_cast<VORBISFORMAT2*>(const_cast<void*>(static_cast<const void*>(mt.AllocFormatBuffer(sizeof(VORBISFORMAT2) + totalsize)))) };
		std::memset(pvf2, 0, mt.FormatLength());
		pvf2->Channels      = Channels;
		pvf2->SamplesPerSec = SamplesPerSec;
		pvf2->BitsPerSample = BitsPerSample;
		BYTE* p2{ mt.Format() + sizeof(VORBISFORMAT2) };
		for (std::size_t i{ 0U }; i < sizes.size(); p += sizes[i], p2 += sizes[i], ++i) {
			std::memcpy(p2, p, pvf2->HeaderSize[i] = sizes[i]);
		}

		mts.push_back(mt);
	}
	else {
		mt.subtype    = MEDIASUBTYPE_Vorbis;
		mt.formattype = FORMAT_VorbisFormat;
		VORBISFORMAT* const vf{ reinterpret_cast<VORBISFORMAT*>(const_cast<void*>(static_cast<const void*>(mt.AllocFormatBuffer(sizeof(VORBISFORMAT))))) };
		std::memset(vf, 0, mt.FormatLength());
		vf->nChannels      = Channels;
		vf->nSamplesPerSec = SamplesPerSec;
		vf->nMinBitsPerSec = vf->nMaxBitsPerSec = vf->nAvgBitsPerSec = DWORD_MAX;
		mts.push_back(mt);
	}
}

[[nodiscard]] CStringA VobSubDefHeader(const int w, const int h, const CStringA palette) {
	CStringA hdr;
	hdr.Format(
		"# VobSub index file, v7 (do not modify this line!)\n"
		"size: %dx%d\n",
		w, h);

	if (palette.IsEmpty()) {
		hdr.Append("custom colors: ON, tridx: 1000, colors: 00000, e0e0e0, 808080, 202020\n");
	} else {
		hdr.AppendFormat("palette: %s\n", palette);
	}

	return hdr;
}

void CorrectWaveFormatEx(CMediaType& mt) {
	if ((mt.majortype == MEDIATYPE_Audio) && (mt.formattype == FORMAT_WaveFormatEx)) {
		WAVEFORMATEX* wfe{ reinterpret_cast<WAVEFORMATEX*>(mt.pbFormat) };
		WAVEFORMATEXTENSIBLE* wfex{ reinterpret_cast<WAVEFORMATEXTENSIBLE*>(const_cast<void*>(static_cast<const void*>(wfe))) };

		if (((wfe->wFormatTag == WAVE_FORMAT_PCM) && ((wfe->nChannels > 2) || ((wfe->wBitsPerSample != 8) && (wfe->wBitsPerSample != 16))))
			|| ((wfe->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) && (wfe->nChannels > 2))) {
			// convert incorrect WAVEFORMATEX to WAVEFORMATEXTENSIBLE

			wfe = reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(mt.ReallocFormatBuffer(sizeof(WAVEFORMATEXTENSIBLE)))));
			wfex = reinterpret_cast<WAVEFORMATEXTENSIBLE*>(const_cast<void*>(static_cast<const void*>(wfe)));

			wfex->Format.wFormatTag				= WAVE_FORMAT_EXTENSIBLE;
			wfex->Format.cbSize					= 22;
			wfex->Samples.wValidBitsPerSample	= wfe->wBitsPerSample;
			wfex->dwChannelMask					= GetDefChannelMask(wfe->nChannels);
			wfex->SubFormat						= mt.subtype;
		} else if ((wfe->wFormatTag == WAVE_FORMAT_EXTENSIBLE) && (wfex->dwChannelMask == 0)) {
			// fix empty dwChannelMask
			wfex->dwChannelMask = GetDefChannelMask(wfe->nChannels);
		}
	}
}

[[nodiscard]] inline const LONGLONG GetPerfCounter() {
	auto GetPerfFrequency { [] {
		LARGE_INTEGER freq;
		::QueryPerformanceFrequency(&freq);
		return freq.QuadPart;
	}};
	static const LONGLONG llPerfFrequency { GetPerfFrequency() };
	if (llPerfFrequency) {
		LARGE_INTEGER llPerfCounter;
		::QueryPerformanceCounter(&llPerfCounter);
		return llMulDiv(llPerfCounter.QuadPart, 10000000LL, llPerfFrequency, 0);
	} else {
		// ms to 100ns units
		return ::timeGetTime() * 10000;
	}
}
