/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2022 see Authors.txt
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

#include "BaseMuxerInputPin.h"
#include "BaseMuxerOutputPin.h"

class CBaseMuxerFilter
	: public CBaseFilter
	, public CCritSec
	, public CAMThread
	, public IMediaSeeking
	, public IDSMPropertyBagImpl
	, public IDSMResourceBagImpl
	, public IDSMChapterBagImpl
{
private:
	std::list<std::unique_ptr<CBaseMuxerInputPin>> m_pInputs;
	std::unique_ptr<CBaseMuxerOutputPin> m_pOutput;
	std::list<std::unique_ptr<CBaseMuxerRawOutputPin>> m_pRawOutputs;

	enum { CMD_EXIT, CMD_RUN };
	[[nodiscard]] DWORD ThreadProc();

	REFERENCE_TIME m_rtCurrent;
	std::list<CBaseMuxerInputPin*> m_pActivePins;

	[[nodiscard]] std::unique_ptr<MuxerPacket> GetPacket();

	void MuxHeaderInternal();
	void MuxPacketInternal(const MuxerPacket* const pPacket);
	void MuxFooterInternal();

protected:
	std::list<CBaseMuxerInputPin*> m_pPins;
	[[nodiscard]] CBaseMuxerOutputPin* GetOutputPin() const { return m_pOutput.get(); }

	virtual void MuxInit() = 0;

	// only called when the output pin is connected
	virtual void MuxHeader([[maybe_unused]] IBitStream* const pBS) {}
	virtual void MuxPacket([[maybe_unused]] IBitStream* const pBS, [[maybe_unused]] const MuxerPacket* const pPacket) {}
	virtual void MuxFooter([[maybe_unused]] IBitStream* const pBS) {}

	// always called (useful if the derived class wants to write somewhere else than downstream)
	virtual void MuxHeader() {}
	virtual void MuxPacket([[maybe_unused]] const MuxerPacket* const pPacket) {}
	virtual void MuxFooter() {}

	// allows customized pins in derived classes
	[[nodiscard]] virtual HRESULT CreateInput(const CStringW name, CBaseMuxerInputPin** const ppPin);
	[[nodiscard]] virtual HRESULT CreateRawOutput(const CStringW name, CBaseMuxerRawOutputPin** const ppPin);

public:
	CBaseMuxerFilter(const LPUNKNOWN pUnk, HRESULT* const phr, const CLSID& clsid);
	virtual ~CBaseMuxerFilter();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	void AddInput();

	[[nodiscard]] int GetPinCount();
	[[nodiscard]] CBasePin* GetPin(const int n);

	[[nodiscard]] STDMETHODIMP Stop();
	[[nodiscard]] STDMETHODIMP Pause();
	[[nodiscard]] STDMETHODIMP Run(const REFERENCE_TIME tStart);

	// IMediaSeeking

	[[nodiscard]] STDMETHODIMP GetCapabilities(DWORD* const pCapabilities);
	[[nodiscard]] STDMETHODIMP CheckCapabilities(DWORD* const pCapabilities);
	[[nodiscard]] STDMETHODIMP IsFormatSupported(const GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP QueryPreferredFormat(GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP GetTimeFormat(GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP IsUsingTimeFormat(const GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP SetTimeFormat(const GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP GetDuration(LONGLONG* const pDuration);
	[[nodiscard]] STDMETHODIMP GetStopPosition(LONGLONG* const pStop);
	[[nodiscard]] STDMETHODIMP GetCurrentPosition(LONGLONG* const pCurrent);
	[[nodiscard]] STDMETHODIMP ConvertTimeFormat(LONGLONG* const pTarget, const GUID* const pTargetFormat,
								   const LONGLONG Source, const GUID* const pSourceFormat);
	[[nodiscard]] STDMETHODIMP SetPositions(LONGLONG* const pCurrent, const DWORD dwCurrentFlags,
							  LONGLONG* const pStop, const DWORD dwStopFlags);
	[[nodiscard]] STDMETHODIMP GetPositions(LONGLONG* const pCurrent, LONGLONG* const pStop);
	[[nodiscard]] STDMETHODIMP GetAvailable(LONGLONG* const pEarliest, LONGLONG* const pLatest);
	[[nodiscard]] STDMETHODIMP SetRate(const double dRate);
	[[nodiscard]] STDMETHODIMP GetRate(double* const pdRate);
	[[nodiscard]] STDMETHODIMP GetPreroll(LONGLONG* const pllPreroll);
};
