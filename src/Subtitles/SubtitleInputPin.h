/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2021 see Authors.txt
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


#include <thread>
#include <condition_variable>

#include "SubPic/ISubPic.h"

//
// CSubtitleInputPin
//

class CSubtitleInputPin : public CBaseInputPin
{
	CCritSec m_csReceive;

	CCritSec* m_pSubLock;
	CComPtr<ISubStream> m_pSubStream;

	struct SubtitleSample {
		REFERENCE_TIME rtStart, rtStop;
		std::vector<BYTE> data;

		SubtitleSample(const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop, BYTE* const pData, const std::size_t len)
			: rtStart{rtStart}
			, rtStop{rtStop}
			, data{pData, pData + len} {}
	};

	std::list<std::unique_ptr<SubtitleSample>> m_sampleQueue;

	bool m_bExitDecodingThread, m_bStopDecoding;
	std::thread m_decodeThread;
	std::mutex m_mutexQueue; // to protect m_sampleQueue
	std::condition_variable m_condQueueReady;

	void DecodeSamples();
	REFERENCE_TIME DecodeSample(const std::unique_ptr<SubtitleSample>& pSample);
	void InvalidateSamples();

protected:
	virtual void AddSubStream(ISubStream* const pSubStream) PURE;
	virtual void RemoveSubStream(ISubStream* const pSubStream) PURE;
	virtual void InvalidateSubtitle(const REFERENCE_TIME rtStart, ISubStream* const pSubStream) PURE;

public:
	CSubtitleInputPin(CBaseFilter* const pFilter, CCritSec* const pLock, CCritSec* const pSubLock, HRESULT* const phr);
	~CSubtitleInputPin();

	[[nodiscard]] HRESULT CheckMediaType(const CMediaType* const pmt);
	[[nodiscard]] HRESULT CompleteConnect(IPin* const pReceivePin);
	[[nodiscard]] HRESULT BreakConnect();
	[[nodiscard]] STDMETHODIMP ReceiveConnection(IPin* const pConnector, const AM_MEDIA_TYPE* const pmt);
	[[nodiscard]] STDMETHODIMP NewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);
	[[nodiscard]] STDMETHODIMP Receive(IMediaSample* const pSample);
	[[nodiscard]] STDMETHODIMP EndOfStream();

	[[nodiscard]] ISubStream* GetSubStream() const { return m_pSubStream; }
};
