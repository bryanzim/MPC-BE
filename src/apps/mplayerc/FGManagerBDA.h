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

#pragma once

#include <array>


#include <bdatypes.h>
#include <bdamedia.h>
#include <bdaiface.h>
#include "FGManager.h"


class CDVBStream
{
public :
	explicit CDVBStream() :
		m_ulMappedPID{0} {
	}

	CDVBStream(const LPCWSTR strName, const AM_MEDIA_TYPE* const pmt, const bool bFindExisting = false, const MEDIA_SAMPLE_CONTENT nMsc = MEDIA_ELEMENTARY_STREAM) :
		m_Name{strName},
		m_bFindExisting{bFindExisting},
		m_pmt{pmt},
		m_nMsc{nMsc},
		m_ulMappedPID{0}
	{}

	[[nodiscard]] LPCWSTR GetName() const {
		return m_Name;
	};
	[[nodiscard]] constexpr const AM_MEDIA_TYPE* GetMediaType() const noexcept {
		return m_pmt;
	};
	[[nodiscard]] constexpr bool GetFindExisting() const noexcept { return m_bFindExisting; };
	[[nodiscard]] IBaseFilter* GetFilter() const noexcept {
		return m_pFilter;
	};

	void SetPin(IPin* const pPin){
		CComPtr<IPin> pPinOut;
		PIN_INFO      PinInfo;

		m_pMap = pPin;
		if (m_pMap &&
				(SUCCEEDED (pPin->ConnectedTo (&pPinOut))) &&
				(SUCCEEDED (pPinOut->QueryPinInfo (&PinInfo)))) {
			m_pFilter.Attach (PinInfo.pFilter);
		}
	}

	[[nodiscard]] HRESULT Map(const ULONG ulPID) {
	ULONG pid{ ulPID };
		CheckPointer (m_pMap, E_UNEXPECTED);
		ClearMaps();
		m_ulMappedPID = pid;
		return m_pMap->MapPID (1, &pid, m_nMsc);
	}

	[[nodiscard]] HRESULT Unmap(const ULONG ulPID) {
	ULONG pid{ ulPID };
		CheckPointer (m_pMap, E_UNEXPECTED);
		m_ulMappedPID = 0;
		return m_pMap->UnmapPID (1, &pid);
	}

	[[nodiscard]] constexpr ULONG GetMappedPID() const noexcept { return m_ulMappedPID; }

private :
	CComQIPtr<IMPEG2PIDMap>	m_pMap;
	CComPtr<IBaseFilter>	m_pFilter;
	const AM_MEDIA_TYPE*	m_pmt;
	bool					m_bFindExisting;
	LPCWSTR					m_Name;
	MEDIA_SAMPLE_CONTENT	m_nMsc;
	ULONG					m_ulMappedPID;

	void ClearMaps() {
		HRESULT					hr;
		CComPtr<IEnumPIDMap>	pEnumMap;

		if (SUCCEEDED(hr = m_pMap->EnumPIDMap(&pEnumMap))) {
			std::array<PID_MAP, 8U> maps{};
			ULONG nbPids{ 0U };

			if (pEnumMap->Next(std::size(maps), maps.data(), &nbPids)==S_OK) {
				for (ULONG i{ 0U }; i<nbPids; ++i) {
					ULONG pid{ static_cast<ULONG>(maps[i].ulPID) };

					m_pMap->UnmapPID(1, &pid);
				}
			}
		}
	}
};

class CFGManagerBDA : public CFGManagerPlayer, IBDATuner, IAMStreamSelect
{
public:
	CFGManagerBDA(const LPCWSTR pName, const LPUNKNOWN pUnk, const HWND hWnd);
	~CFGManagerBDA();

	// IGraphBuilder
	[[nodiscard]] STDMETHODIMP RenderFile(const LPCWSTR lpcwstrFile, const LPCWSTR lpcwstrPlayList);

	// IFilterGraph
	[[nodiscard]] STDMETHODIMP ConnectDirect(IPin* const pPinOut, IPin* const pPinIn, const AM_MEDIA_TYPE* const pmt);

	// IBDATuner
	[[nodiscard]] STDMETHODIMP SetChannel(const int nChannelPrefNumber);
	[[nodiscard]] STDMETHODIMP SetAudio(const int nAudioIndex);
	[[nodiscard]] STDMETHODIMP SetFrequency(const ULONG freq);
	[[nodiscard]] STDMETHODIMP Scan(const ULONG ulFrequency, const HWND hWnd);
	[[nodiscard]] STDMETHODIMP GetStats(BOOLEAN& bPresent, BOOLEAN& bLocked, LONG& lStrength, LONG& lQuality);

	// IAMStreamSelect
	[[nodiscard]] STDMETHODIMP Count(DWORD* const pcStreams);
	[[nodiscard]] STDMETHODIMP Enable(const long lIndex, const DWORD dwFlags);
	[[nodiscard]] STDMETHODIMP Info(const long lIndex, AM_MEDIA_TYPE** const ppmt, DWORD* const pdwFlags, LCID* const plcid, DWORD* const pdwGroup, WCHAR** const ppszName, IUnknown** const ppObject, IUnknown** const ppUnk);

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);
	[[nodiscard]] STDMETHODIMP UpdatePSI(PresentFollowing &NowNext);

private :

	CComQIPtr<IBDA_DeviceControl>			m_pBDAControl;
	CComPtr<IBDA_FrequencyFilter>			m_pBDAFreq;
	CComPtr<IBDA_SignalStatistics>			m_pBDAStats;
	std::map<DVB_STREAM_TYPE, CDVBStream>	m_DVBStreams;

	DVB_STREAM_TYPE							m_nCurVideoType;
	DVB_STREAM_TYPE							m_nCurAudioType;
	CString									m_BDANetworkProvider;
	bool									m_fHideWindow;
	CComPtr<IPin>							m_pPin_h264;

	[[nodiscard]] HRESULT CreateKSFilter(IBaseFilter** const ppBF, const CLSID KSCategory, const CStringW& DisplayName);
	[[nodiscard]] HRESULT ConnectFilters(IBaseFilter* const pOutFiter, IBaseFilter* const pInFilter);
	HRESULT			CreateMicrosoftDemux(IBaseFilter* const pReceiver, CComPtr<IBaseFilter>& pMpeg2Demux);
	[[nodiscard]] HRESULT SetChannelInternal(CDVBChannel* const pChannel);
	[[nodiscard]] HRESULT SwitchStream(DVB_STREAM_TYPE& nOldType, const DVB_STREAM_TYPE nNewType);
	[[nodiscard]] HRESULT ChangeState(const FILTER_STATE nRequested);
	[[nodiscard]] FILTER_STATE GetState();

	template <class ITF>
	HRESULT SearchIBDATopology(const CComPtr<IBaseFilter> & pTuner, CComPtr<ITF> & pItf) {
		CComPtr<IUnknown>	pUnk;
		HRESULT hr{ static_cast<HRESULT>(SearchIBDATopology(pTuner, __uuidof(ITF), pUnk)) };

		if (SUCCEEDED(hr)) {
			hr = pUnk.QueryInterface(&pItf);
		}
		return !pItf ? E_NOINTERFACE : hr;
	}

	HRESULT		SearchIBDATopology(const CComPtr<IBaseFilter>& pTuner, REFIID iid, CComPtr<IUnknown>& pUnk);

	void Sleep(const unsigned int mseconds) {
		const clock_t goal{ static_cast<clock_t>(mseconds + std::clock()) };
		while (goal > std::clock()) {
			;
		}
	}
};
