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

#include "AudioTools/Mixer.h"
#include "AudioTools/BassRedirect.h"
#include "AudioTools/Filter.h"
#include "AudioTools/DitherInt16.h"
#include "DSUtil/SimpleBuffer.h"
#include "StreamSwitcher.h"
#include "IAudioSwitcherFilter.h"
#include "AudioNormalizer.h"

#define AudioSwitcherName L"MPC AudioSwitcher"

class __declspec(uuid("18C16B08-6497-420e-AD14-22D21C2CEAB7"))
	CAudioSwitcherFilter : public CStreamSwitcherFilter, public IAudioSwitcherFilter
{
	CCritSec m_csTransform;

	CSimpleBuffer<float> m_buffer;

	CMixer	m_Mixer;
	bool	m_bMixer;
	int		m_nMixerLayout;

	CBassRedirect m_BassRedirect;
	bool	m_bBassRedirect;

	double	m_dCenterLevel;
	double	m_dSurroundLevel;
	double	m_dGainFactor;

	CAudioNormalizer m_AudioNormalizer;
	bool	m_bAutoVolumeControl;
	bool	m_bNormBoost;
	int		m_iNormLevel;
	int		m_iNormRealeaseTime;

	CAudioFilter m_AudioFilter;
	std::list<std::pair<CStringA, CStringA>> m_afilters;
	bool m_bAudioFiltersDisableForStereo{ false };

	CDitherInt16 m_DitherInt16;

	bool	m_bInt16;
	bool	m_bInt24;
	bool	m_bInt32;
	bool	m_bFloat;

	bool m_bInt24Support{ true };
	bool m_bInt32Support{ true };
	bool m_bFloatSupport{ true };

	REFERENCE_TIME m_rtAudioTimeShift;

	REFERENCE_TIME m_rtNextStart;

	void CheckSupportedOutputMediaType()override;

public:
	CAudioSwitcherFilter(const LPUNKNOWN lpunk, HRESULT* const phr);
	~CAudioSwitcherFilter();

	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt)override;
	[[nodiscard]] HRESULT Transform(IMediaSample* const pIn, IMediaSample* const pOut)override;
	void TransformMediaType(CMediaType& mt, const bool bForce16Bit = false)override;
	[[nodiscard]] HRESULT DeliverNewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate)override;

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// IAudioSwitcherFilter
	[[nodiscard]] STDMETHODIMP SetChannelMixer(const bool bMixer, const int nLayout)override;
	[[nodiscard]] STDMETHODIMP SetBassRedirect(const bool bBassRedirect)override;
	[[nodiscard]] STDMETHODIMP SetLevels(const double dCenterLevel_dB, const double dSurroundLevel_dB)override;
	[[nodiscard]] STDMETHODIMP SetAudioGain(const double dGain_dB)override;
	[[nodiscard]] STDMETHODIMP SetAutoVolumeControl(const bool bAutoVolumeControl, const bool bNormBoost, const int iNormLevel, const int iNormRealeaseTime)override;
	[[nodiscard]] STDMETHODIMP SetOutputFormats(const int iSampleFormats)override;
	STDMETHODIMP_(REFERENCE_TIME) GetAudioTimeShift() override;
	[[nodiscard]] STDMETHODIMP SetAudioTimeShift(const REFERENCE_TIME rtAudioTimeShift)override;
	[[nodiscard]] STDMETHODIMP SetAudioFilter1(const char* const str_filter)override;
	STDMETHODIMP_(int) GetAudioFilterState() override;
	[[nodiscard]] STDMETHODIMP SetAudioFiltersNotForStereo(const bool bDisableForStereo)override;

	// IAMStreamSelect
	[[nodiscard]] STDMETHODIMP Enable(const long lIndex, const DWORD dwFlags)override;
};
