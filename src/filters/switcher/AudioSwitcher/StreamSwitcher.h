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

class CStreamSwitcherFilter;

class CStreamSwitcherPassThru : public IMediaSeeking, public CMediaPosition
{
protected:
	CStreamSwitcherFilter* m_pFilter;

public:
	CStreamSwitcherPassThru(LPUNKNOWN, HRESULT* const phr, CStreamSwitcherFilter* const pFilter);

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// IMediaSeeking methods
	[[nodiscard]] STDMETHODIMP GetCapabilities(DWORD* const pCapabilities);
	[[nodiscard]] STDMETHODIMP CheckCapabilities(DWORD* const pCapabilities);
	[[nodiscard]] STDMETHODIMP SetTimeFormat(const GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP GetTimeFormat(GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP IsUsingTimeFormat(const GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP IsFormatSupported(const GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP QueryPreferredFormat(GUID* const pFormat);
	[[nodiscard]] STDMETHODIMP ConvertTimeFormat(LONGLONG* const pTarget, const GUID* const pTargetFormat, const LONGLONG Source, const GUID* const pSourceFormat);
	[[nodiscard]] STDMETHODIMP SetPositions(LONGLONG* const pCurrent, const DWORD CurrentFlags, LONGLONG* const pStop, const DWORD StopFlags);
	[[nodiscard]] STDMETHODIMP GetPositions(LONGLONG* const pCurrent, LONGLONG* const pStop);
	[[nodiscard]] STDMETHODIMP GetCurrentPosition(LONGLONG* const pCurrent);
	[[nodiscard]] STDMETHODIMP GetStopPosition(LONGLONG* const pStop);
	[[nodiscard]] STDMETHODIMP SetRate(const double dRate);
	[[nodiscard]] STDMETHODIMP GetRate(double* const pdRate);
	[[nodiscard]] STDMETHODIMP GetDuration(LONGLONG* const pDuration);
	[[nodiscard]] STDMETHODIMP GetAvailable(LONGLONG* const pEarliest, LONGLONG* const pLatest);
	[[nodiscard]] STDMETHODIMP GetPreroll(LONGLONG* const pllPreroll);

	// IMediaPosition properties
	[[nodiscard]] STDMETHODIMP get_Duration(REFTIME* const plength);
	[[nodiscard]] STDMETHODIMP put_CurrentPosition(const REFTIME llTime);
	[[nodiscard]] STDMETHODIMP get_StopTime(REFTIME* const pllTime);
	[[nodiscard]] STDMETHODIMP put_StopTime(const REFTIME llTime);
	[[nodiscard]] STDMETHODIMP get_PrerollTime(REFTIME * const pllTime);
	[[nodiscard]] STDMETHODIMP put_PrerollTime(const REFTIME llTime);
	[[nodiscard]] STDMETHODIMP get_Rate(double* const pdRate);
	[[nodiscard]] STDMETHODIMP put_Rate(const double dRate);
	[[nodiscard]] STDMETHODIMP get_CurrentPosition(REFTIME* const pllTime);
	[[nodiscard]] STDMETHODIMP CanSeekForward(LONG* const pCanSeekForward);
	[[nodiscard]] STDMETHODIMP CanSeekBackward(LONG* const pCanSeekBackward);
};

class CStreamSwitcherInputPin;

class CStreamSwitcherAllocator : public CMemAllocator
{
protected:
	CStreamSwitcherInputPin* m_pPin;

	CMediaType m_mt;
	bool m_fMediaTypeChanged;

public:
	CStreamSwitcherAllocator(CStreamSwitcherInputPin* const pPin, HRESULT* const phr);
#ifdef _DEBUG
	~CStreamSwitcherAllocator();
#endif

	STDMETHODIMP_(ULONG) NonDelegatingAddRef();
	STDMETHODIMP_(ULONG) NonDelegatingRelease();

	[[nodiscard]] STDMETHODIMP GetBuffer(
		IMediaSample** const ppBuffer,
		REFERENCE_TIME* const pStartTime, REFERENCE_TIME* const pEndTime,
		const DWORD dwFlags);

	void NotifyMediaType(const CMediaType& mt);
};

interface __declspec(uuid("DA395FA3-4A3E-4D85-805E-0BEFF53D4BCD"))
IStreamSwitcherInputPin :
public IUnknown {
	STDMETHOD_(bool, IsActive)() PURE;
};

class CStreamSwitcherInputPin : public CBaseInputPin, public IPinConnection, public IStreamSwitcherInputPin
{
	friend class CStreamSwitcherAllocator;

	CStreamSwitcherAllocator m_Allocator;

	BOOL m_bSampleSkipped;
	BOOL m_bQualityChanged;
	BOOL m_bUsingOwnAllocator;

	CAMEvent m_evBlock;
	bool m_bCanBlock;
	[[nodiscard]] HRESULT Active();
	[[nodiscard]] HRESULT Inactive();

	[[nodiscard]] HRESULT QueryAcceptDownstream(const AM_MEDIA_TYPE* const pmt);

	[[nodiscard]] HRESULT InitializeOutputSample(IMediaSample* const pInSample, IMediaSample** const ppOutSample);

	HANDLE m_hNotifyEvent;

	CStreamSwitcherFilter* m_pSSF;
	CComPtr<IAMStreamSelect> m_pISSF;

public:
	CStreamSwitcherInputPin(CStreamSwitcherFilter* const pFilter, HRESULT* const phr, const LPCWSTR pName);

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] constexpr CMediaType& CurrentMediaType() noexcept { return m_mt; }
	[[nodiscard]] constexpr const CMediaType& CurrentMediaType() const noexcept { return m_mt; }
	[[nodiscard]] constexpr IMemAllocator* CurrentAllocator() noexcept { return m_pAllocator; }
	[[nodiscard]] constexpr IMemAllocator* CurrentAllocator() const noexcept { return m_pAllocator; }

	[[nodiscard]] constexpr bool IsUsingOwnAllocator() const noexcept { return m_bUsingOwnAllocator == TRUE; }

	void Block(const bool bBlock);

	CCritSec m_csReceive;

	[[nodiscard]] CComPtr<IAMStreamSelect> GetStreamSelectionFilter() const { return m_pISSF; }
	// pure virtual
	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);

	// virtual
	[[nodiscard]] HRESULT CheckConnect(IPin* const pPin);
	[[nodiscard]] HRESULT CompleteConnect(IPin* const pReceivePin);

	// IPin
	[[nodiscard]] STDMETHODIMP QueryAccept(const AM_MEDIA_TYPE* const pmt);
	[[nodiscard]] STDMETHODIMP ReceiveConnection(IPin* const pConnector, const AM_MEDIA_TYPE* const pmt);
	[[nodiscard]] STDMETHODIMP GetAllocator(IMemAllocator** const ppAllocator);
	[[nodiscard]] STDMETHODIMP NotifyAllocator(IMemAllocator* const pAllocator, const BOOL bReadOnly);
	[[nodiscard]] STDMETHODIMP BeginFlush();
	[[nodiscard]] STDMETHODIMP EndFlush();
	[[nodiscard]] STDMETHODIMP EndOfStream();

	// IMemInputPin
	[[nodiscard]] STDMETHODIMP Receive(IMediaSample* const pSample);
	[[nodiscard]] STDMETHODIMP NewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);

	// IPinConnection
	[[nodiscard]] STDMETHODIMP DynamicQueryAccept(const AM_MEDIA_TYPE* const pmt);
	[[nodiscard]] STDMETHODIMP NotifyEndOfStream(const HANDLE hNotifyEvent);
	[[nodiscard]] STDMETHODIMP IsEndPin();
	[[nodiscard]] STDMETHODIMP DynamicDisconnect();

	// IStreamSwitcherInputPin
	STDMETHODIMP_(bool) IsActive();
};

class CStreamSwitcherOutputPin : public CBaseOutputPin, public IStreamBuilder
{
	CStreamSwitcherFilter* m_pSSF;

	CComPtr<IUnknown> m_pStreamSwitcherPassThru;
	CComPtr<IPinConnection> m_pPinConnection;

	CMediaType mtLastFormat;

	[[nodiscard]] HRESULT QueryAcceptUpstream(const AM_MEDIA_TYPE* const pmt);

public:
	bool m_bForce16Bit{ false };

	CStreamSwitcherOutputPin(CStreamSwitcherFilter* const pFilter, HRESULT* const phr);

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] constexpr CMediaType& CurrentMediaType() noexcept { return m_mt; }
	[[nodiscard]] constexpr const CMediaType& CurrentMediaType() const noexcept { return m_mt; }
	[[nodiscard]] constexpr IMemAllocator* CurrentAllocator() noexcept { return m_pAllocator; }
	[[nodiscard]] constexpr IMemAllocator* CurrentAllocator() const noexcept { return m_pAllocator; }
	[[nodiscard]] IPinConnection* CurrentPinConnection() const { return m_pPinConnection; }

	// pure virtual
	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties);

	// virtual
	[[nodiscard]] HRESULT CheckConnect(IPin* const pPin);
	[[nodiscard]] HRESULT BreakConnect();
	[[nodiscard]] HRESULT CompleteConnect(IPin* const pReceivePin);

	HRESULT SetMediaType(const CMediaType* const pmt);
	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);
	[[nodiscard]] HRESULT GetMediaType(const int iPosition, CMediaType* const pmt);

	// IPin
	[[nodiscard]] STDMETHODIMP QueryAccept(const AM_MEDIA_TYPE* const pmt);

	// IQualityControl
	[[nodiscard]] STDMETHODIMP Notify(IBaseFilter* const pSender, const Quality q);

	// IStreamBuilder
	[[nodiscard]] STDMETHODIMP Render(IPin* const ppinOut, IGraphBuilder* const pGraph);
	[[nodiscard]] STDMETHODIMP Backout(IPin* const ppinOut, IGraphBuilder* const pGraph);
};

class CStreamSwitcherFilter : public CBaseFilter, public IAMStreamSelect
{
	friend class CStreamSwitcherInputPin;
	friend class CStreamSwitcherOutputPin;
	friend class CStreamSwitcherPassThru;

	std::list<CStreamSwitcherInputPin*> m_pInputs;
	CStreamSwitcherInputPin* m_pInput;
	CStreamSwitcherOutputPin* m_pOutput;

	CCritSec m_csState, m_csPins;

	bool m_bInputPinChanged{ false };

	[[nodiscard]] HRESULT CompleteConnect(const PIN_DIRECTION dir, CBasePin* const pPin, IPin* const pReceivePin);

	virtual void CheckSupportedOutputMediaType() PURE;

protected:
	double m_dRate{ 1.0 };
	bool m_bOutputFormatChanged{ false };

	void SelectInput(CStreamSwitcherInputPin* const pInput);

public:
	CStreamSwitcherFilter(const LPUNKNOWN lpunk, HRESULT* const phr, const CLSID& clsid);
	virtual ~CStreamSwitcherFilter();

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	[[nodiscard]] int GetPinCount();
	[[nodiscard]] CBasePin* GetPin(const int n);

	[[nodiscard]] int GetConnectedInputPinCount();
	[[nodiscard]] CStreamSwitcherInputPin* GetConnectedInputPin(const int n);
	[[nodiscard]] CStreamSwitcherInputPin* GetInputPin() const;
	[[nodiscard]] CStreamSwitcherOutputPin* GetOutputPin() const;

	// override these
	virtual HRESULT CheckMediaType(const CMediaType* const pmt) PURE;
	[[nodiscard]] virtual HRESULT Transform(IMediaSample* const pIn, IMediaSample* const pOut);
	virtual void TransformMediaType(CMediaType& mt, const bool bForce16Bit = false) PURE;

	// and maybe these
	[[nodiscard]] virtual HRESULT DeliverEndOfStream();
	[[nodiscard]] virtual HRESULT DeliverBeginFlush();
	[[nodiscard]] virtual HRESULT DeliverEndFlush();
	[[nodiscard]] virtual HRESULT DeliverNewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);

	// IAMStreamSelect
	[[nodiscard]] STDMETHODIMP Count(DWORD* const pcStreams);
	[[nodiscard]] STDMETHODIMP Info(long lIndex, AM_MEDIA_TYPE** const ppmt, DWORD* const pdwFlags, LCID* const plcid, DWORD* const pdwGroup, WCHAR** const ppszName, IUnknown** const ppObject, IUnknown** const ppUnk);
	[[nodiscard]] STDMETHODIMP Enable(long lIndex, const DWORD dwFlags);
};
