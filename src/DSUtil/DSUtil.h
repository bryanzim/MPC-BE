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

#include <cstddef>


#include <ExtLib/BaseClasses/streams.h>
#include "H264Nalu.h"
#include "MediaTypeEx.h"
#include "MFCHelper.h"
#include "text.h"
#include "Log.h"
#include <basestruct.h>
#include <mpc_defines.h>
#include "ds_defines.h"
#include "Utils.h"
#include "ISOLang.h"

[[nodiscard]] extern int CountPins(IBaseFilter* const pBF, int& nIn, int& nOut, int& nInC, int& nOutC);
[[nodiscard]] extern bool IsSplitter(IBaseFilter* const pBF, const bool fCountConnectedOnly = false);
[[nodiscard]] extern bool IsMultiplexer(IBaseFilter* const pBF, const bool fCountConnectedOnly = false);
[[nodiscard]] extern bool IsStreamStart(IBaseFilter* const pBF);
[[nodiscard]] extern bool IsStreamEnd(IBaseFilter* const pBF);
[[nodiscard]] extern bool IsVideoDecoder(IBaseFilter* const pBF, const bool fCountConnectedOnly = false);
[[nodiscard]] extern bool IsVideoRenderer(IBaseFilter* const pBF);
[[nodiscard]] extern bool IsVideoRenderer(const CLSID clsid);
[[nodiscard]] extern bool IsAudioWaveRenderer(IBaseFilter* const pBF);

[[nodiscard]] extern IBaseFilter* GetUpStreamFilter(IBaseFilter* const pBF, IPin* const pInputPin = nullptr);
[[nodiscard]] extern IPin* GetUpStreamPin(IBaseFilter* const pBF, IPin* const pInputPin = nullptr);
[[nodiscard]] extern IBaseFilter* GetDownStreamFilter(IBaseFilter* const pBF, IPin* const pInputPin = nullptr);
[[nodiscard]] extern IPin* GetDownStreamPin(IBaseFilter* const pBF, IPin* const pInputPin = nullptr);
[[nodiscard]] extern IPin* GetFirstPin(IBaseFilter* const pBF, const PIN_DIRECTION dir = PINDIR_INPUT);
[[nodiscard]] extern IPin* GetFirstDisconnectedPin(IBaseFilter* const pBF, const PIN_DIRECTION dir);
[[nodiscard]] extern IBaseFilter* FindFilter(const LPCWSTR clsid, IFilterGraph* const pFG);
[[nodiscard]] extern IBaseFilter* FindFilter(const CLSID& clsid, IFilterGraph* const pFG);
[[nodiscard]] extern IPin* FindPin(IBaseFilter* const pBF, const PIN_DIRECTION direction, const AM_MEDIA_TYPE* const pRequestedMT);
[[nodiscard]] extern IPin* FindPin(IBaseFilter* const pBF, const PIN_DIRECTION direction, const GUID majortype);
[[nodiscard]] extern CStringW GetFilterName(IBaseFilter* const pBF);
[[nodiscard]] extern CStringW GetPinName(IPin* const pPin);
[[nodiscard]] extern IFilterGraph* GetGraphFromFilter(IBaseFilter* const pBF);
[[nodiscard]] extern IBaseFilter* GetFilterFromPin(IPin* const pPin);
[[nodiscard]] extern IPin* AppendFilter(IPin* const pPin, const CStringW DisplayName, IGraphBuilder* const pGB);
[[nodiscard]] extern IBaseFilter* AppendFilter(IPin* const pPin, IMoniker* const pMoniker, IGraphBuilder* const pGB);
[[nodiscard]] extern IPin* InsertFilter(IPin* const pPin, const CStringW DisplayName, IGraphBuilder* const pGB);
[[nodiscard]] extern bool CreateFilter(const CStringW DisplayName, IBaseFilter** const ppBF, CStringW& FriendlyName);
[[nodiscard]] extern bool HasMediaType(IFilterGraph * const pFilterGraph, const GUID &mediaType);

extern void				ExtractMediaTypes(IPin* const pPin, std::vector<GUID>& types);
extern void				ExtractMediaTypes(IPin* const pPin, std::list<PinType>& types);
extern void				ExtractMediaTypes(IPin* const pPin, std::list<CMediaType>& mts);

[[nodiscard]] const BITMAPINFOHEADER* GetBitmapInfoHeader(const AM_MEDIA_TYPE* const pmt);
[[nodiscard]] extern bool ExtractBIH(const AM_MEDIA_TYPE* const pmt, BITMAPINFOHEADER* const bih);
[[nodiscard]] extern bool ExtractBIH(IMediaSample* const pMS, BITMAPINFOHEADER* const bih);
[[nodiscard]] extern bool ExtractAvgTimePerFrame(const AM_MEDIA_TYPE* const pmt, REFERENCE_TIME& rtAvgTimePerFrame);
[[nodiscard]] extern bool ExtractDim(const AM_MEDIA_TYPE* const pmt, int& w, int& h, int& arx, int& ary);
[[nodiscard]] UINT GetExColorInfo(const AM_MEDIA_TYPE* const pmt); // returns DXVA2_ExtendedFormat if present, otherwise 0

[[nodiscard]] extern CLSID GetCLSID(IBaseFilter* const pBF);
[[nodiscard]] extern CLSID GetCLSID(IPin* const pPin);

[[nodiscard]] extern bool IsCLSIDRegistered(const LPCWSTR clsid);
[[nodiscard]] extern bool IsCLSIDRegistered(const CLSID& clsid);

// return S_OK if installed and available, S_FALSE if installed but not available, E_FAIL if not installed
[[nodiscard]] extern HRESULT CheckFilterCLSID(const CLSID& clsid);

extern void				CStringToBin(const CStringW str, std::vector<BYTE>& data);
[[nodiscard]] extern CStringW BinToCString(const BYTE* const ptr, const std::size_t len);

[[nodiscard]] constexpr bool HourOrMore(const REFERENCE_TIME rt) { return (rt > UNITS * 3600); };
[[nodiscard]] TimeCode_t ReftimeToTimecode(const REFERENCE_TIME rt);
[[nodiscard]] TimeCode_t ReftimeToHMS(const REFERENCE_TIME rt); // seconds rounded to the nearest value
[[nodiscard]] REFERENCE_TIME TimecodeToReftime(const TimeCode_t tc);
[[nodiscard]] CStringW ReftimeToString(const REFERENCE_TIME rt, const bool showZeroHours = true);  // hh:mm::ss.millisec
[[nodiscard]] CStringW ReftimeToString2(const REFERENCE_TIME rt, const bool showZeroHours = true); // hh:mm::ss (round)

[[nodiscard]] extern DVD_HMSF_TIMECODE RT2HMSF(const REFERENCE_TIME rt, const double fps = 0); // use to remember the current position
[[nodiscard]] extern DVD_HMSF_TIMECODE RT2HMS_r(const REFERENCE_TIME rt);                // use only for information (for display on the screen)
[[nodiscard]] extern REFERENCE_TIME HMSF2RT(const DVD_HMSF_TIMECODE hmsf, const double fps = 0);
[[nodiscard]] extern CStringW DVDtimeToString(const DVD_HMSF_TIMECODE dvd_tc, const bool showZeroHours = false);
[[nodiscard]] extern REFERENCE_TIME StringToReftime(const LPCWSTR strVal);
[[nodiscard]] extern REFERENCE_TIME StringToReftime2(const LPCWSTR strVal);

[[nodiscard]] extern CStringW GetFriendlyName(const CStringW DisplayName);
[[nodiscard]] extern HRESULT LoadExternalObject(const LPCWSTR path, REFCLSID clsid, REFIID iid, void** const ppv);
[[nodiscard]] extern HRESULT LoadExternalFilter(const LPCWSTR path, REFCLSID clsid, IBaseFilter** const ppBF);
[[nodiscard]] extern HRESULT LoadExternalPropertyPage(IPersist* const pP, REFCLSID clsid, IPropertyPage** const ppPP);
extern void UnloadExternalObjects();

[[nodiscard]] extern CStringW MakeFullPath(const LPCWSTR path);
// simple file system path detector
[[nodiscard]] extern bool IsLikelyFilePath(const CStringW &str);

[[nodiscard]] extern GUID GUIDFromCString(const CStringW str);
[[nodiscard]] extern HRESULT GUIDFromCString(const CStringW str, GUID& guid);
[[nodiscard]] extern CStringW CStringFromGUID(const GUID& guid);
[[nodiscard]] extern GUID GetMediaSubtypeGUID(const DWORD fourcc);
[[nodiscard]] extern bool GetMediaSubtypeFourcc(const GUID& subtype, DWORD& fourcc);

[[nodiscard]] extern bool DeleteRegKey(const LPCWSTR pszKey, const LPCWSTR pszSubkey);
[[nodiscard]] extern bool SetRegKeyValue(const LPCWSTR pszKey, const LPCWSTR pszSubkey, const LPCWSTR pszValueName, const LPCWSTR pszValue);
[[nodiscard]] extern bool SetRegKeyValue(const LPCWSTR pszKey, const LPCWSTR pszSubkey, const LPCWSTR pszValue);

extern void RegisterSourceFilter(const CLSID& clsid, const GUID& subtype2, const LPCWSTR chkbytes, const LPCWSTR ext = nullptr, ...);
extern void				RegisterSourceFilter(const CLSID& clsid, const GUID& subtype2, const std::vector<LPCWSTR>& chkbytes, const LPCWSTR ext = nullptr, ...);
extern void UnRegisterSourceFilter(const GUID& subtype);

extern void TraceFilterInfo(IBaseFilter* const pBF);
extern void TracePinInfo(IPin* const pPin);

extern void getExtraData(const BYTE* const format, const GUID* const formattype, const ULONG formatlen, BYTE* const extra, unsigned int* const extralen);

[[nodiscard]] extern int MakeAACInitData(BYTE* const pData, const int profile, const int freq, const int channels);
[[nodiscard]] extern bool MakeMPEG2MediaType(CMediaType& mt, BYTE* const seqhdr, const DWORD len, const int w, const int h);
[[nodiscard]] extern HRESULT CreateMPEG2VIfromAVC(CMediaType* const mt, BITMAPINFOHEADER* const pbmi, const REFERENCE_TIME AvgTimePerFrame, const CSize pictAR, BYTE* const extra, const std::size_t extralen);
[[nodiscard]] extern HRESULT CreateMPEG2VIfromMVC(CMediaType* const mt, BITMAPINFOHEADER* const pbmi, const REFERENCE_TIME AvgTimePerFrame, const CSize pictAR, BYTE* const extra, const std::size_t extralen);
[[nodiscard]] extern HRESULT CreateMPEG2VISimple(CMediaType* const mt, BITMAPINFOHEADER* const pbmi, const REFERENCE_TIME AvgTimePerFrame, const CSize pictAR, BYTE* const extra, const std::size_t extralen, const DWORD dwProfile = 0U, const DWORD dwLevel = 0U, const DWORD dwFlags = 0U);
[[nodiscard]] extern HRESULT CreateAVCfromH264(CMediaType* const mt);

extern void				CreateVorbisMediaType(CMediaType& mt, std::vector<CMediaType>& mts, const DWORD Channels, const DWORD SamplesPerSec, const DWORD BitsPerSample, const BYTE* const pData, const std::size_t Count);

[[nodiscard]] extern CStringA VobSubDefHeader(const int w, const int h, const CStringA palette = "");
extern void CorrectWaveFormatEx(CMediaType& mt);

[[nodiscard]] extern inline const LONGLONG GetPerfCounter();


class CPinInfo : public PIN_INFO
{
public:
	explicit CPinInfo() noexcept { pFilter = nullptr; }
	~CPinInfo() { if (pFilter) { pFilter->Release(); } }
};

class CFilterInfo : public FILTER_INFO
{
public:
	explicit CFilterInfo() noexcept { pGraph = nullptr; }
	~CFilterInfo() { if (pGraph) { pGraph->Release(); } }
};

template <class T>
static CUnknown* WINAPI CreateInstance(const LPUNKNOWN lpunk, HRESULT* const phr)
{
	*phr = S_OK;
	CUnknown* const punk{ new(std::nothrow) T(lpunk, phr) };
	if (punk == nullptr) {
		*phr = E_OUTOFMEMORY;
	}
	return punk;
}

namespace CStringUtils
{
	struct IgnoreCaseLess {
		bool operator()(const CStringW& str1, const CStringW& str2) const {
			return str1.CompareNoCase(str2) < 0;
		}
	};
	struct LogicalLess {
		bool operator()(const CStringW& str1, const CStringW& str2) const {
			return StrCmpLogicalW(str1, str2) < 0;
		}
	};
}
