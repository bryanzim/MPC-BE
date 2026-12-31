/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2023 see Authors.txt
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

#define StreamDriveThruName L"MPC StreamDriveThru"

class CStreamDriveThruInputPin : public CBasePin
{
	CComQIPtr<IAsyncReader> m_pAsyncReader;

public:
	CStreamDriveThruInputPin(const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
	virtual ~CStreamDriveThruInputPin();

	[[nodiscard]] HRESULT GetAsyncReader(IAsyncReader** const ppAsyncReader) const;

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);

	[[nodiscard]] HRESULT CheckConnect(IPin* const pPin);
	[[nodiscard]] HRESULT BreakConnect();
	[[nodiscard]] HRESULT CompleteConnect(IPin* const pPin);

	[[nodiscard]] STDMETHODIMP BeginFlush();
	[[nodiscard]] STDMETHODIMP EndFlush();
};

class CStreamDriveThruOutputPin : public CBaseOutputPin
{
	CComQIPtr<IStream> m_pStream;

public:
	CStreamDriveThruOutputPin(const LPCWSTR pName, CBaseFilter* const pFilter, CCritSec* const pLock, HRESULT* const phr);
	virtual ~CStreamDriveThruOutputPin();

	[[nodiscard]] HRESULT GetStream(IStream** const ppStream) const;

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAlloc, ALLOCATOR_PROPERTIES* const pProperties);

	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);
	[[nodiscard]] HRESULT GetMediaType(const int iPosition, CMediaType* const pmt);

	[[nodiscard]] HRESULT CheckConnect(IPin* const pPin);
	[[nodiscard]] HRESULT BreakConnect();
	[[nodiscard]] HRESULT CompleteConnect(IPin* const pPin);

	[[nodiscard]] STDMETHODIMP BeginFlush();
	[[nodiscard]] STDMETHODIMP EndFlush();

	[[nodiscard]] STDMETHODIMP Notify(IBaseFilter* const pSender, const Quality q);
};

class __declspec(uuid("534FE6FD-F1F0-4aec-9F45-FF397320CE33"))
	CStreamDriveThruFilter : public CBaseFilter, protected CAMThread, public IMediaSeeking
{
	CCritSec m_csLock;

	CStreamDriveThruInputPin* m_pInput;
	CStreamDriveThruOutputPin* m_pOutput;

protected:
	enum {CMD_EXIT, CMD_STOP, CMD_PAUSE, CMD_RUN};
	[[nodiscard]] DWORD ThreadProc();

	LONGLONG m_position;

public:
	CStreamDriveThruFilter(const LPUNKNOWN pUnk, HRESULT* const phr);
	virtual ~CStreamDriveThruFilter();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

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
	[[nodiscard]] STDMETHODIMP ConvertTimeFormat(LONGLONG* const pTarget, const GUID* const pTargetFormat, const LONGLONG Source, const GUID* const pSourceFormat);
	[[nodiscard]] STDMETHODIMP SetPositions(LONGLONG* const pCurrent, const DWORD dwCurrentFlags, LONGLONG* const pStop, const DWORD dwStopFlags);
	[[nodiscard]] STDMETHODIMP GetPositions(LONGLONG* const pCurrent, LONGLONG* const pStop);
	[[nodiscard]] STDMETHODIMP GetAvailable(LONGLONG* const pEarliest, LONGLONG* const pLatest);
	[[nodiscard]] STDMETHODIMP SetRate(const double dRate);
	[[nodiscard]] STDMETHODIMP GetRate(double* const pdRate);
	[[nodiscard]] STDMETHODIMP GetPreroll(LONGLONG* const pllPreroll);
};
