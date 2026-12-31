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

#include <array>

#include "../BaseSplitter/BaseSplitter.h"

#define RoQSplitterName			L"MPC RoQ Splitter"
#define RoQSourceName			L"MPC RoQ Source"
#define RoQVideoDecoderName		L"MPC RoQ Video Decoder"
#define RoQAudioDecoderName		L"MPC RoQ Audio Decoder"

class __declspec(uuid("C73DF7C1-21F2-44C7-A430-D35FB9BB298F"))
CRoQSplitterFilter : public CBaseSplitterFilter
{
	CComPtr<IAsyncReader> m_pAsyncReader;

	struct index {REFERENCE_TIME rtv, rta; __int64 fp;};
	std::list<index> m_index;
	std::list<index>::const_iterator m_indexpos;

protected:
	[[nodiscard]] HRESULT CreateOutputs(IAsyncReader* const pAsyncReader);

	[[nodiscard]] bool DemuxInit();
	void DemuxSeek(const REFERENCE_TIME rt);
	[[nodiscard]] bool DemuxLoop();

public:
	CRoQSplitterFilter(const LPUNKNOWN pUnk, HRESULT* const phr);

	STDMETHODIMP_(HRESULT) QueryFilterInfo(FILTER_INFO* const pInfo);
};

class __declspec(uuid("02B8E5C2-4E1F-45D3-9A8E-B8F1EDE6DE09"))
CRoQSourceFilter : public CRoQSplitterFilter
{
public:
	CRoQSourceFilter(const LPUNKNOWN pUnk, HRESULT* const phr);

	STDMETHODIMP_(HRESULT) QueryFilterInfo(FILTER_INFO* const pInfo);
};

class __declspec(uuid("FBEFC5EC-ABA0-4E6C-ACA3-D05FDFEFB853"))
CRoQVideoDecoder : public CTransformFilter
{
	REFERENCE_TIME m_rtStart{ 0 };

	std::array<BYTE*, 2U> m_y{};
	std::array<BYTE*, 2U> m_u{};
	std::array<BYTE*, 2U> m_v{};
	int m_pitch{ 0 };

	#pragma pack(push, 1)
	struct roq_cell { BYTE y0, y1, y2, y3, u, v; };
	std::array<roq_cell, 256U> m_cells{};
	struct roq_qcell { std::array<roq_cell*, 4U> idx{}; };
	std::array<roq_qcell, 256U> m_qcells{};
	#pragma pack(pop)
	void apply_vector_2x2(const int x, const int y, roq_cell* const cell);
	void apply_vector_4x4(const int x, const int y, roq_cell* const cell);
	void apply_motion_4x4(const int x, const int y, const unsigned char mv, const char mean_x, const char mean_y);
	void apply_motion_8x8(const int x, const int y, const unsigned char mv, const char mean_x, const char mean_y);

public:
	CRoQVideoDecoder(const LPUNKNOWN lpunk, HRESULT* const phr);
	virtual ~CRoQVideoDecoder();

	[[nodiscard]] HRESULT NewSegment(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, const double dRate);

	[[nodiscard]] HRESULT Transform(IMediaSample* const pIn, IMediaSample* const pOut);
	[[nodiscard]] HRESULT CheckInputType(const CMediaType* const mtIn);
	[[nodiscard]] HRESULT CheckTransform(const CMediaType* const mtIn, const CMediaType* const mtOut);
	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties);
	[[nodiscard]] HRESULT GetMediaType(const int iPosition, CMediaType* const pMediaType);

	[[nodiscard]] HRESULT StartStreaming();
	[[nodiscard]] HRESULT StopStreaming();
};

class __declspec(uuid("226FAF85-E358-4502-8C98-F4224BE76953"))
CRoQAudioDecoder : public CTransformFilter
{
public:
	CRoQAudioDecoder(const LPUNKNOWN lpunk, HRESULT* const phr);
	virtual ~CRoQAudioDecoder();

	[[nodiscard]] HRESULT Transform(IMediaSample* const pIn, IMediaSample* const pOut);
	[[nodiscard]] HRESULT CheckInputType(const CMediaType* const mtIn);
	[[nodiscard]] HRESULT CheckTransform(const CMediaType* const mtIn, const CMediaType* const mtOut);
	[[nodiscard]] HRESULT DecideBufferSize(IMemAllocator* const pAllocator, ALLOCATOR_PROPERTIES* const pProperties);
	[[nodiscard]] HRESULT GetMediaType(const int iPosition, CMediaType* const pMediaType);
};
