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

#include <wmcodecdsp.h>
#include <moreuuids.h>
#include "MpegSplitterFile.h"
#include "../BaseSplitter/TimecodeAnalyzer.h"
#include "DSUtil/AudioParser.h"
#include "DSUtil/MP4AudioDecoderConfig.h"
#include "DSUtil/BitsWriter.h"

#include <libavutil/pixfmt.h>

CMpegSplitterFile::CMpegSplitterFile(IAsyncReader* const pAsyncReader, HRESULT& hr, CHdmvClipInfo &ClipInfo, const bool bIsBD, const bool ForcedSub, const int AC3CoreOnly, const bool SubEmptyPin, const bool bSupportMVCExtension)
	: CBaseSplitterFileEx{pAsyncReader, hr, FM_FILE | FM_FILE_DL | FM_FILE_VAR | FM_STREAM}
	, m_type{MPEG_TYPES::mpeg_invalid}
	, m_rate{0}
	, m_bPESPTSPresent{TRUE}
	, m_bIsBD{bIsBD}
	, m_ClipInfo{ClipInfo}
	, m_ForcedSub{ForcedSub}
	, m_AC3CoreOnly{AC3CoreOnly}
	, m_SubEmptyPin{SubEmptyPin}
	, m_bSupportMVCExtension{bSupportMVCExtension}
	, m_bOpeningCompleted{FALSE}
	, m_programs{m_streams}
	, m_bIMKH_CCTV{FALSE}
	, m_rtMin{0}
	, m_rtMax{0}
	, m_posMin{0}
{
	m_psm.fill(static_cast<PES_STREAM_TYPE>(0));
	if (SUCCEEDED(hr)) {
		hr = Init(pAsyncReader);
	}
}

[[nodiscard]] HRESULT CMpegSplitterFile::Init(IAsyncReader* const pAsyncReader) {
	if (m_ClipInfo.IsHdmv()) {
		if (CComQIPtr<ISyncReader> pReader{ pAsyncReader }) {
			// To support seamless BD playback, CMultiFiles should update m_rtPTSOffset variable each time when a new part is opened
			// use this code only if Blu-ray is detected
			pReader->SetPTSOffset(&m_rtPTSOffset);
		}
	}

	alignas(4) std::array<BYTE, 16U> data;
	Seek(0);
	if (ByteRead(data.data(), sizeof(data)) != S_OK) {
		return E_FAIL;
	}
	const DWORD id{ static_cast<DWORD>(GETU32(data.data())) };
	const DWORD id2{ static_cast<DWORD>(GETU32(data.data() + 4)) };

	if ((((id == FCC('RIFF')) && (GETU32(data.data()+8) != FCC('CDXA')))) // AVI, WAVE, AMV and other
			|| ((id == 0xA3DF451A))        // Matroska
			|| ((id2 == FCC('ftyp')))      // MP4
			|| ((id2 == FCC('moov')))      // MOV
			|| ((id2 == FCC('mdat')))      // MOV
			|| ((id2 == FCC('wide')))      // MOV
			|| ((id2 == FCC('skip')))      // MOV
			|| ((id2 == FCC('free')))      // MOV
			|| ((id2 == FCC('pnot')))      // MOV
			|| ((id == FCC('Rar!')))       // RAR
			|| ((id == 0x04034B50))        // ZIP
			|| ((id == 0xAFBC7A37))        // 7-Zip
			|| (GETU16(data.data()) == 'ZM')) { // EXE, DLL
		return E_FAIL;
	}

	m_bIMKH_CCTV = (id == FCC('IMKH'));

	{
		Seek(0);
		byte b{ 0 };
		while ((GetPos() < (65 * KILOBYTE)) && (S_OK == ByteRead(&b, 1)) && (b != 0x47));

		if (b == 0x47) {
			Seek(GetPos() - 1);
			int cnt{ 0 }, limit{ 4 };
			for (trhdr h; (cnt < limit) && ReadTR(h); ++cnt) {
				Seek(h.next);
			}
			if (cnt >= limit) {
				m_type = MPEG_TYPES::mpeg_ts;
			}
		}
	}

	if (m_type == MPEG_TYPES::mpeg_invalid) {
		Seek(0);
		int cnt{ 0 }, limit{ 4 };
		for (pvahdr h; (cnt < limit) && ReadPVA(h); ++cnt) {
			Seek(GetPos() + h.length);
		}
		if (cnt >= limit) {
			m_type = MPEG_TYPES::mpeg_pva;
		}
	}


	if (m_type == MPEG_TYPES::mpeg_invalid) {
		Seek(0);
		int cnt{ 0 }, limit{ 4 };

		BYTE b;
		while ((cnt < limit) && (GetPos() < MEGABYTE) && NextMpegStartCode(b)) {
			if (b == 0xba) {
				pshdr h;
				if (ReadPS(h)) {
					++cnt;
					m_rate = h.bitrate / 8;
				}
			} else if ((((b & 0xe0) == 0xc0)) // audio, 110xxxxx, mpeg1/2/3
					   || (((b & 0xf0) == 0xe0)) // video, 1110xxxx, mpeg1/2
					   || (b == 0xbd)) { // private stream 1, 0xbd, ac3/dts/lpcm/subpic
				peshdr h;
				if (ReadPES(h, b) && (BitRead(24, true) == 0x000001)) {
					++cnt;
				}
			}
		}

		if (cnt >= limit) {
			m_type = MPEG_TYPES::mpeg_ps;
		}
	}

	if (m_type == MPEG_TYPES::mpeg_invalid) {
		return E_FAIL;
	}

	if (m_ClipInfo.IsHdmv()) {
		const auto& streams{ m_ClipInfo.GetStreams() };
		for (const auto& stream : streams) {
			if (stream.m_Type == PRESENTATION_GRAPHICS_STREAM) {
				AddHdmvPGStream(stream.m_PID, stream.m_LanguageCode.data());
			}
		}
	}

	m_pmt_streams.clear();
	if (IsRandomAccess()) {
		const __int64 len{ static_cast<__int64>(GetLength()) };

		__int64 stop{ static_cast<__int64>(std::min(10LL * MEGABYTE, len)) };
		__int64 steps{ 20 };
		if (IsURL()) {
			stop = std::min(2LL * MEGABYTE, len);
			steps = 2;
		}

		SearchPrograms(0, stop);

		if (!IsURL()) {
			bool bHEVCPresent{ false };
			for (const auto& pr : m_programs) {
				for (const auto& stream : pr.second.streams) {
					if (stream.type == PES_STREAM_TYPE::VIDEO_STREAM_HEVC) {
						bHEVCPresent = true;
						break;
					}
				}
				if (bHEVCPresent) {
					break;
				}
			}

			if (bHEVCPresent) {
				stop = std::min(60LL * MEGABYTE, len);
			}
		}
		SearchStreams(0, stop);

		if (m_type == MPEG_TYPES::mpeg_ps) {
			// ignoring first wrong empty block at the beginning of some VOB files
			for (auto& [track_num, sps] : m_SyncPoints) {
				if (sps.size() >= 3U) {
					const auto dur0{ std::abs(sps[1].rt - sps[0].rt) };
					const auto dur1{ std::abs(sps[2].rt - sps[1].rt) };
					const auto dur2{ std::abs(sps[3].rt - sps[2].rt) };
					if ((dur0 > dur1 * 100) && (dur0 > dur2 * 100)) {
						// check the first block with the second and third, to exclude corrupted data in the second block
						sps.erase(sps.begin());
					}
				}
			}
		}

		const int step_size{ static_cast<int>(512 * KILOBYTE) };

		const int num{ static_cast<int>(std::min(steps, (len - stop) / step_size)) };
		if (num > 0) {
			const __int64 step{ static_cast<__int64>((len - stop) / num) };
			for (int i{ 0 }; i < num; ++i) {
				stop += step;
				const __int64 start{ static_cast<__int64>(stop - std::min(static_cast<__int64>(step_size), step)) };
				SearchPrograms(start, stop);
				SearchStreams(start, stop);
			}
		}
	} else {
		__int64 stop{ static_cast<__int64>(GetAvailable()) };
		const __int64 hi{ static_cast<__int64>(IsStreaming() ? MEGABYTE : std::min(static_cast<__int64>(MEGABYTE), GetLength())) };
		const __int64 lo{ static_cast<__int64>(IsStreaming() ? 64 * KILOBYTE : std::min(64LL * KILOBYTE, GetLength())) };
		stop = std::clamp(stop, lo, hi);
		SearchPrograms(0, stop);

		if (IsStreaming()) {
			for (const auto& pr : m_programs) {
				for (const auto& stream : pr.second.streams) {
					m_pmt_streams.emplace_back(stream);
				}
			}
		}

		stop = IsStreaming() ? 5 * MEGABYTE : std::min(10LL * MEGABYTE, GetLength());
		SearchStreams(0, stop, m_pmt_streams.empty() ? 2000 : 5000);
	}

	if (!m_bIsBD) {
		REFERENCE_TIME rtMin{ _I64_MAX };
		__int64 posMin{ -1 };
		__int64 posMax{ static_cast<__int64>(posMin) };

		CMpegSplitterFile::CStreamList* const pMasterStream{ GetMasterStream() };
		if (!pMasterStream) {
			ASSERT(0);
			return E_FAIL;
		}

		/*
		for (auto& syncPoint : m_SyncPoints) {
			auto& sps = syncPoint.second;
			std::list<REFERENCE_TIME> duplicates;
			for (size_t i = 0; i < sps.size() - 1; i++) {
				for (size_t j = i + 1; j < sps.size(); j++) {
					if (sps[i].rt == sps[j].rt) {
						duplicates.emplace_back(sps[i].rt);
					}
				}
			}

			if (!duplicates.empty()) {
				duplicates.sort();
				duplicates.unique();
				for (const auto& dup : duplicates) {
					sps.erase(
						std::remove_if(sps.begin(), sps.end(), [dup](const SyncPoint& elem){
							return elem.rt == dup;
					}), sps.end());
				}
			}
		}
		*/

		WORD main_program_number{ static_cast<WORD>(WORD_MAX) };
		if ((m_type == MPEG_TYPES::mpeg_ts) && (m_programs.size() > 1U)) {
			// Remove empty programs
			for (auto it{ m_programs.begin() }; it != m_programs.end();) {
				auto& p{ it->second };
				if (!p.streamCount(m_streams)) {
					m_programs.erase(it++);
				} else {
					++it;
				}
			}

			if (m_programs.size() > 1U) {
				const DWORD pid{ static_cast<DWORD>(pMasterStream->front()) };
				const auto program{ FindProgram(pid) };
				if (program) {
					main_program_number = program->program_number;

					// deduplicate programs
					for (auto it{ m_programs.begin() }; it != m_programs.end();) {
						auto& p{ it->second };
						if ((p.program_number != main_program_number) && p.streamFind(pid)) {
							m_programs.erase(it++);
						} else {
							++it;
						}
					}
				}
			}
		}

		auto verifyProgram { [&](const stream& s) {
			if (main_program_number != WORD_MAX) {
				const auto program{ FindProgram(s) };
				if (!program || (program->program_number != main_program_number)) {
					return false;
				}
			}

			return true;
		}};

		for (int type{ static_cast<int>(stream_type::video) }; type < stream_type::unknown; ++type) {
			if (type == stream_type::subpic) {
				continue;
			}
			const CStreamList& streams{ m_streams[type] };
			for (const auto& s : streams) {
				if (!verifyProgram(s)) {
					continue;
				}

				const SyncPoints& sps{ m_SyncPoints[s] };
				if (!sps.empty()
						&& ((sps[0].rt < rtMin) || ((sps[0].rt == rtMin) && (sps[0].fp < posMin)))) {
					rtMin = sps[0].rt;
					posMin = posMax = sps[0].fp;
				}
			}
		}

		if (rtMin >= 0) {
			m_posMin = posMin;

			const REFERENCE_TIME maxStartDelta{ 10 * 10000000i64 }; // 10 seconds
			m_rtMin = m_rtMax = rtMin;
			for (int type{ static_cast<int>(stream_type::video) }; type < stream_type::unknown; ++type) {
				if (type == stream_type::subpic) {
					continue;
				}
				const CStreamList& streams{ m_streams[type] };
				for (const auto& s : streams) {
					if (!verifyProgram(s)) {
						continue;
					}

					const SyncPoints& sps{ m_SyncPoints[s] };
					for (const auto& sps : sps) {
						if ((sps.rt > m_rtMax) && (sps.fp > posMax)) {
							m_rtMax	= sps.rt;
							posMax	= sps.fp;
						}
					}

					for (std::size_t i{ 0U }; (i < sps.size()) && (sps[i].fp < m_posMin); ++i) {
						if (std::llabs(rtMin - sps[i].rt) < maxStartDelta) {
							m_posMin = sps[i].fp;
						}
					}
				}
			}

			if (m_rtMax > m_rtMin) {
				m_rate = llMulDiv(posMax - posMin, UNITS, m_rtMax - m_rtMin, 0);
			}
		}
	}

	for (int type{ static_cast<int>(stream_type::video) }; type < stream_type::unknown; ++type) {
		const CStreamList& streams{ m_streams[type] };
		for (const auto& s : streams) {
			const SyncPoints& sps{ m_SyncPoints[s] };
			if (!sps.empty()) {
				auto& _streamData{ m_streamData[s] };
				_streamData.usePTS = TRUE;
				_streamData.rtStreamStart = sps[0].rt;
			}
		}
	}

	m_bOpeningCompleted = TRUE;

	if (m_SubEmptyPin) {
		// Add fake Subtitle stream ...
		if (m_type == MPEG_TYPES::mpeg_ts) {
			if (!m_streams[stream_type::video].empty()) {
				if (!m_ClipInfo.IsHdmv() && !m_streams[stream_type::subpic].empty()) {
					stream s;
					s.pid = NO_SUBTITLE_PID;
					s.mt.majortype	= m_streams[stream_type::subpic].front().mt.majortype;
					s.mt.subtype	= m_streams[stream_type::subpic].front().mt.subtype;
					s.mt.formattype	= m_streams[stream_type::subpic].front().mt.formattype;
					m_streams[stream_type::subpic].emplace_back(s);
				} else {
					AddHdmvPGStream(NO_SUBTITLE_PID, "---");
				}
			}
		} else {
			if (!m_streams[stream_type::video].empty()) {
				stream s;
				s.pid = NO_SUBTITLE_PID;
				if (m_streams[stream_type::subpic].empty()) {
					s.mt.majortype	= MEDIATYPE_Video;
					s.mt.subtype	= MEDIASUBTYPE_DVD_SUBPICTURE;
					s.mt.formattype	= FORMAT_None;
				} else {
					s.mt.majortype	= m_streams[stream_type::subpic].front().mt.majortype;
					s.mt.subtype	= m_streams[stream_type::subpic].front().mt.subtype;
					s.mt.formattype	= m_streams[stream_type::subpic].front().mt.formattype;
				}
				m_streams[stream_type::subpic].emplace_back(s);
			}
		}
	}

	m_pmt_streams.clear();
	m_ProgramData.clear();

	mpeg_streams.clear();
	avc_streams.clear();
	hevc_streams.clear();
	vvc_streams.clear();
	dtshd_streams.clear();

	m_SyncPoints.clear();

	Seek(m_posMin);

	return S_OK;
}

BOOL CMpegSplitterFile::CheckKeyFrame(std::vector<BYTE>& pData, const stream_codec codec)
{
	if (codec == stream_codec::H264) {
		CH264Nalu Nalu;
		Nalu.SetBuffer(pData.data(), pData.size());
		while (Nalu.ReadNext()) {
			const NALU_TYPE nalu_type{ Nalu.GetType() };
			if (nalu_type == NALU_TYPE_IDR) {
				// IDR Nalu
				return TRUE;
			}
		}

		return FALSE;
	} else if (codec == stream_codec::MPEG) {
		BYTE id{ 0U };

		CGolombBuffer gb(pData.data(), pData.size());
		while (!gb.IsEOF()) {
			if (!gb.NextMpegStartCode(id)) {
				break;
			}

			if ((id == 0x00) && gb.RemainingSize()) {
				const BYTE* const picture{ gb.GetBufferPos() };
				const BYTE pict_type{ static_cast<BYTE>((picture[1] >> 3) & 7) };
				if (pict_type == 1) {
					// Intra
					return TRUE;
				}
			}
		}

		return FALSE;
	}

	return TRUE;
}

REFERENCE_TIME CMpegSplitterFile::NextPTS(const DWORD TrackNum, const stream_codec codec, __int64& nextPos, const BOOL bKeyFrameOnly/* = FALSE*/, const REFERENCE_TIME rtLimit/* = _I64_MAX*/)
{
	REFERENCE_TIME rt{ INVALID_TIME };
	__int64 rtpos{ -1 };
	__int64 pos{ static_cast<__int64>(GetPos()) };
	nextPos				= pos + 1;

	auto rtMin{ m_rtMin };
	if (m_type != MPEG_TYPES::mpeg_ts) {
		if (const auto it{ m_streamData.find(TrackNum) }; (it != m_streamData.cend()) && (it->second.usePTS)) {
			rtMin = it->second.rtStreamStart;
		}
	}

	BYTE b;

	while (GetRemaining()) {
		if (m_type == MPEG_TYPES::mpeg_ps) {
			if (!NextMpegStartCode(b)) {
				ASSERT(0);
				break;
			}

			if (((b >= 0xbd) && (b < 0xf0)) || (b == 0xfd)) {
				const __int64 pos2{ static_cast<__int64>(GetPos() - 4) };

				peshdr h;
				if (!ReadPES(h, b) || !h.len) {
					continue;
				}

				const __int64 pos3{ static_cast<__int64>(GetPos()) };
				nextPos = pos3 + h.len;

				if (h.fpts && (b == (TrackNum >> 8)) && (AddStream(0, b, h.id_ext, h.len, FALSE) == TrackNum)) {
					if ((rtLimit != _I64_MAX) && ((h.pts - rtMin) > rtLimit)) {
						Seek(pos);
						return INVALID_TIME;
					}

					rt    = h.pts;
					rtpos = pos2;

					BOOL bKeyFrame{ static_cast<BOOL>(TRUE) };
					if (bKeyFrameOnly) {
						bKeyFrame = FALSE;
						const __int64 nBytes{ static_cast<__int64>(h.len - (GetPos() - pos2)) };
						if (nBytes > 0) {
							std::vector<BYTE> p(static_cast<std::size_t>(nBytes));
							ByteRead(p.data(), nBytes);

							bKeyFrame = CheckKeyFrame(p, codec);
						}
					}

					if (bKeyFrame) {
						break;
					}
				}

				Seek(pos3 + h.len);
			}
		} else if (m_type == MPEG_TYPES::mpeg_ts) {
			trhdr h;
			if (!ReadTR(h)) {
				continue;
			}

			__int64 packet_pos{ static_cast<__int64>(GetPos()) };
			nextPos = h.next;

			if ((h.pid == TrackNum) && h.payloadstart && NextMpegStartCode(b, 4)) {
				peshdr h2;
				if (ReadPES(h2, b, h.pid) && h2.fpts) {
					if ((rtLimit != _I64_MAX) && ((h2.pts - rtMin) > rtLimit)) {
						Seek(pos);
						return INVALID_TIME;
					}

					rt    = h2.pts;
					rtpos = h.hdrpos;

					BOOL bKeyFrame{ static_cast<BOOL>(TRUE) };
					if (bKeyFrameOnly) {
						if (!h.randomaccess) {
							bKeyFrame = FALSE;

							if (h.bytes > (GetPos() - packet_pos)) {
								std::size_t size{ static_cast<std::size_t>(h.bytes - (GetPos() - packet_pos)) };
								std::vector<BYTE> p(size);
								ByteRead(p.data(), size);

								// collect solid data packet
								{
									Seek(h.next);
									while (GetRemaining()) {
										const __int64 start_pos_2{ static_cast<__int64>(GetPos()) };

										trhdr trhdr_2;
										if (!ReadTR(trhdr_2)) {
											continue;
										}

										if (trhdr_2.payload && (trhdr_2.pid == TrackNum)) {
											packet_pos = GetPos();
											peshdr peshdr_2;
											if (trhdr_2.payloadstart &&
													(!NextMpegStartCode(b, 4) || !ReadPES(peshdr_2, b, trhdr_2.pid))) {
												Seek(trhdr_2.next);
												continue;
											}
											if (peshdr_2.fpts) {
												bKeyFrame = CheckKeyFrame(p, codec);
												nextPos = h.next = start_pos_2;
												break;
											}

											if (trhdr_2.bytes > (GetPos() - packet_pos)) {
												size = trhdr_2.bytes - (GetPos() - packet_pos);
												const std::size_t old_size{ static_cast<std::size_t>(p.size()) };
												p.resize(old_size + size);
												ByteRead(p.data() + old_size, size);
											}
										}

										Seek(trhdr_2.next);
									}
								}
							}
						}
					}

					if (bKeyFrame) {
						break;
					}
				}
			}

			Seek(h.next);
		} else if (m_type == MPEG_TYPES::mpeg_pva) {
			pvahdr h;
			if (!ReadPVA(h)) {
				continue;
			}

			nextPos = GetPos() + h.length;

			if (h.fpts) {
				if ((rtLimit != _I64_MAX) && ((h.pts - rtMin) > rtLimit)) {
					Seek(pos);
					return INVALID_TIME;
				}
				rt = h.pts;
				break;
			}
		}
	}

	if (rt != INVALID_TIME) {
		rt -= rtMin;
		if (rtpos >= 0) {
			pos = rtpos;
		}
	}

	Seek(pos);

	return rt;
}

void CMpegSplitterFile::SearchPrograms(const __int64 start, const __int64 stop) {
	if ((m_type != MPEG_TYPES::mpeg_ts) || m_ClipInfo.IsHdmv()) {
		return;
	}

	m_ProgramData.clear();

	Seek(start);

	while (GetPos() < stop) {
		trhdr h;
		if (!ReadTR(h)) {
			continue;
		}

		ReadPrograms(h);
		Seek(h.next);
	}
}

void CMpegSplitterFile::SearchStreams(const __int64 start, const __int64 stop, const DWORD msTimeOut/* = INFINITE*/)
{
	const ULONGLONG startTime{ static_cast<ULONGLONG>(GetPerfCounter()) };

	mpeg_streams.clear();
	avc_streams.clear();
	hevc_streams.clear();
	vvc_streams.clear();
	dtshd_streams.clear();

	Seek(start);

	for (;;) {
		if (!m_pmt_streams.empty()) {
			std::size_t streams_cnt{ 0U };
			for (const auto& stream : m_pmt_streams) {
				for (int type{ static_cast<int>(stream_type::video) }; type < stream_type::subpic; ++type) {
					if (m_streams[type].Find(stream.pid)) {
						const auto it{ m_SyncPoints.find(stream.pid) };
						if ((it != m_SyncPoints.cend()) && (it->second.size() > 1U)) {
							++streams_cnt;
							break;
						}
					}
				}
			}

			if (streams_cnt == m_pmt_streams.size()) {
				DLog(L"CMpegSplitterFile::SearchStreams() : all sreams from PMT is parsed, was used %I64d bytes, %llu ms", GetPos() - start, (GetPerfCounter() - startTime) / 10000ULL);
				break;
			}
		}

		if (msTimeOut != INFINITE) {
			const ULONGLONG endTime{ static_cast<ULONGLONG>(GetPerfCounter()) };
			const DWORD deltaTime{ static_cast<DWORD>((endTime - startTime) / 10000) };
			if (deltaTime >= msTimeOut) {
				break;
			}
		}

		if ((GetPos() >= stop)
				|| (!IsStreaming() && (GetPos() == GetLength()))) {
			break;
		}

		BYTE b{ 0U };
		if (m_type == MPEG_TYPES::mpeg_ps) {
			if (!NextMpegStartCode(b)) {
				continue;
			}

			if (b == 0xba) { // program stream header
				pshdr h;
				if (!ReadPS(h)) {
					continue;
				}
				m_rate = static_cast<int>(h.bitrate/8);
			} else if (b == 0xbc) { // program stream map
				UpdatePSM();
			} else if (b == 0xbb) { // program stream system header
				pssyshdr h;
				if (!ReadPSS(h)) {
					continue;
				}
			} else if (((b >= 0xbd) && (b < 0xf0)) || (b == 0xfd)) { // pes packet
				const __int64 packet_start_pos{ static_cast<__int64>(GetPos() - 4) };

				peshdr h;
				if (!ReadPES(h, b) || !h.len) {
					continue;
				}

				const __int64 pos{ static_cast<__int64>(GetPos()) };
				const DWORD TrackNum{ static_cast<DWORD>(AddStream(0, b, h.id_ext, h.len)) };

				if (h.fpts) {
					SyncPoints& sps{ m_SyncPoints[TrackNum] };
					sps.emplace_back(h.pts, packet_start_pos);
				}

				Seek(pos + h.len);
			}
		} else if (m_type == MPEG_TYPES::mpeg_ts) {
			trhdr h;
			if (!ReadTR(h)) {
				continue;
			}

			if (h.payload && ISVALIDPID(h.pid)) {
				const __int64 pos{ static_cast<__int64>(GetPos()) };
				peshdr h2;
				if (h.payloadstart
						&& (!NextMpegStartCode(b, 4) || !ReadPES(h2, b, h.pid))) {
					Seek(h.next);
					continue;
				}

				if (h.bytes > (GetPos() - pos)) {
					const DWORD TrackNum{ static_cast<DWORD>(AddStream(h.pid, b, h2.id_ext, h.bytes - (GetPos() - pos))) };

					if (h2.fpts) {
						SyncPoints& sps{ m_SyncPoints[TrackNum] };
						sps.emplace_back(h2.pts, h.hdrpos);
					}
				}
			}

			Seek(h.next);
		} else if (m_type == MPEG_TYPES::mpeg_pva) {
			pvahdr h;
			if (!ReadPVA(h)) {
				continue;
			}

			const __int64 pos{ static_cast<__int64>(GetPos()) };

			DWORD TrackNum{ 0U };
			if (h.streamid == 1) {
				TrackNum = AddStream(h.streamid, 0xe0, 0, h.length);
			} else if (h.streamid == 2) {
				TrackNum = AddStream(h.streamid, 0xc0, 0, h.length);
			}

			if (h.fpts && TrackNum) {
				SyncPoints& sps{ m_SyncPoints[TrackNum] };
				sps.emplace_back(h.pts, h.hdrpos);
			}

			Seek(pos + h.length);
		}
	}
}

#define MPEG_AUDIO        (1ULL << 0)
#define AAC_AUDIO         (1ULL << 1)
#define AC3_AUDIO         (1ULL << 2)
#define DTS_AUDIO         (1ULL << 3)
#define LPCM_AUDIO        (1ULL << 4)
#define MPEG2_VIDEO       (1ULL << 5)
#define H264_VIDEO        (1ULL << 6)
#define VC1_VIDEO         (1ULL << 7)
#define DIRAC_VIDEO       (1ULL << 8)
#define HEVC_VIDEO        (1ULL << 9)
#define PGS_SUB           (1ULL << 10)
#define DVB_SUB           (1ULL << 11)
#define TELETEXT_SUB      (1ULL << 12)
#define OPUS_AUDIO        (1ULL << 13)
#define DTS_EXPRESS_AUDIO (1ULL << 14)
#define MPEG4_VIDEO       (1ULL << 15)
#define AC4_AUDIO         (1ULL << 16)
#define AES3_AUDIO        (1ULL << 17)
#define AVS3_VIDEO        (1ULL << 18)
#define VVC_VIDEO         (1ULL << 19)
#define AV1_VIDEO         (1ULL << 20)

#define PES_STREAM_TYPE_ANY (MPEG_AUDIO | AAC_AUDIO | AC3_AUDIO | DTS_AUDIO/* | LPCM_AUDIO */| MPEG2_VIDEO | H264_VIDEO | DIRAC_VIDEO | HEVC_VIDEO/* | PGS_SUB*/ | DVB_SUB | TELETEXT_SUB | DTS_EXPRESS_AUDIO)

static const struct StreamType {
	PES_STREAM_TYPE pes_stream_type;
	ULONGLONG		stream_type;
};

static const std::array<StreamType, 35U> PES_types{{
	// MPEG Audio
	{ AUDIO_STREAM_MPEG1,					MPEG_AUDIO	},
	{ AUDIO_STREAM_MPEG2,					MPEG_AUDIO	},
	// AAC Audio
	{ AUDIO_STREAM_AAC,						AAC_AUDIO	},
	{ AUDIO_STREAM_AAC_LATM,				AAC_AUDIO	},
	// AC3/TrueHD Audio
	{ AUDIO_STREAM_AC3,						AC3_AUDIO	},
	{ AUDIO_STREAM_AC3_PLUS,				AC3_AUDIO	},
	{ AUDIO_STREAM_AC3_TRUE_HD,				AC3_AUDIO	},
	{ AUDIO_STREAM_EAC3,					AC3_AUDIO	},
	{ SECONDARY_AUDIO_AC3_PLUS,				AC3_AUDIO	},
	{ PES_PRIVATE,							AC3_AUDIO	},
	// DTS Audio
	{ AUDIO_STREAM_DTS,						DTS_AUDIO	},
	{ AUDIO_STREAM_DTS_HD,					DTS_AUDIO	},
	{ AUDIO_STREAM_DTS_HD_MASTER_AUDIO,		DTS_AUDIO	},
	{ PES_PRIVATE,							DTS_AUDIO	},
	// DTS Express
	{ SECONDARY_AUDIO_DTS_HD,				DTS_EXPRESS_AUDIO },
	// LPCM Audio
	{ AUDIO_STREAM_LPCM,					LPCM_AUDIO	},
	// Opus Audio
	{ PES_PRIVATE,							OPUS_AUDIO	},
	// AC-4 Audio
	{ PES_PRIVATE,							AC4_AUDIO   },
	// AES3 (SMPTE 302M)
	{ PES_PRIVATE,							AES3_AUDIO  },
	// MPEG2 Video
	{ VIDEO_STREAM_MPEG2,					MPEG2_VIDEO	},
	{ VIDEO_STREAM_MPEG2_ADDITIONAL_VIEW,	MPEG2_VIDEO	},
	// H.264/AVC1 Video
	{ VIDEO_STREAM_H264,					H264_VIDEO	},
	{ VIDEO_STREAM_H264_ADDITIONAL_VIEW,	H264_VIDEO	},
	{ VIDEO_STREAM_H264_MVC,				H264_VIDEO	},
	// VC-1 Video
	{ VIDEO_STREAM_VC1,						VC1_VIDEO	},
	// Dirac Video
	{ VIDEO_STREAM_DIRAC,					DIRAC_VIDEO	},
	// H.265/HEVC Video
	{ VIDEO_STREAM_HEVC,					HEVC_VIDEO	},
	{ PES_PRIVATE,							HEVC_VIDEO	},
	// PGS Subtitle
	{ PRESENTATION_GRAPHICS_STREAM,			PGS_SUB		},
	// DVB Subtitle
	{ PES_PRIVATE,							DVB_SUB		},
	// Teletext Subtitle
	{ PES_PRIVATE,							TELETEXT_SUB},
	// MPEG4 Video
	{ VIDEO_STREAM_MPEG4,					MPEG4_VIDEO },
	// AES3 Video
	{ VIDEO_STREAM_AVS3,					AVS3_VIDEO  },
	// VVC Video
	{ VIDEO_STREAM_VVC,						VVC_VIDEO   },
	// AV1 Video
	{ PES_PRIVATE,							AV1_VIDEO   },
}};

static const struct StreamDesc_t {
	DWORD                           codec_tag;
	CMpegSplitterFile::stream_codec codec;
	ULONGLONG                       stream_type;
};

static const std::array<StreamDesc_t, 11U> StreamDesc{{
	{ 'drac', CMpegSplitterFile::stream_codec::DIRAC, DIRAC_VIDEO },
	{ 'AC-3', CMpegSplitterFile::stream_codec::AC3,   AC3_AUDIO   },
	{ 'DTS1', CMpegSplitterFile::stream_codec::DTS,   DTS_AUDIO   },
	{ 'DTS2', CMpegSplitterFile::stream_codec::DTS,   DTS_AUDIO   },
	{ 'DTS3', CMpegSplitterFile::stream_codec::DTS,   DTS_AUDIO   },
	{ 'EAC3', CMpegSplitterFile::stream_codec::EAC3,  AC3_AUDIO   },
	{ 'HEVC', CMpegSplitterFile::stream_codec::HEVC,  HEVC_VIDEO  },
	{ 'VC-1', CMpegSplitterFile::stream_codec::VC1,   VC1_VIDEO   },
	{ 'Opus', CMpegSplitterFile::stream_codec::OPUS,  OPUS_AUDIO  },
	{ 'BSSD', CMpegSplitterFile::stream_codec::AES3,  AES3_AUDIO  },
	{ 'AC-4', CMpegSplitterFile::stream_codec::AC4,   AC4_AUDIO   }
}};

DWORD CMpegSplitterFile::AddStream(const WORD pid, const BYTE pesid, const BYTE ext_id, const DWORD len, const BOOL bAddStream/* = TRUE*/)
{
	BYTE pesidValue{ pesid };
	if (pid) {
		if (pesidValue) {
			m_pid2pes[pid] = pesidValue;
		} else {
			const auto it{ m_pid2pes.find(pid) };
			if (it != m_pid2pes.end()) {
				pesidValue = it->second;
			}
		}
	}

	stream s;
	s.pid   = pid;
	s.pesid = pesidValue;
	if (m_type != MPEG_TYPES::mpeg_ts) {
		s.ps1id = ext_id;
	}

	if ((pesidValue == 0xbe) || (pesidValue == 0xbf)) {
		// padding
		// private stream 2
		return s;
	}

	// ignore pids
	if (std::find(m_ignore_pids.cbegin(), m_ignore_pids.cend(), pid) != m_ignore_pids.cend()) {
		return s;
	}

	constexpr WORD DV_SECONDARY_STREAM_PID_START{ 4117U };

	if (m_ClipInfo.IsHdmv() && (s.pid < DV_SECONDARY_STREAM_PID_START) && !m_ClipInfo.FindStream(s.pid)) {
		return s;
	}

	__int64 start{ static_cast<__int64>(GetPos()) };
	enum stream_type type{ stream_type::unknown };

	ULONGLONG stream_type{ static_cast<ULONGLONG>(PES_STREAM_TYPE_ANY) };
	PES_STREAM_TYPE pes_stream_type{ INVALID };
	if (GetStreamType(s.pid ? s.pid : s.pesid, pes_stream_type)) {
		if (m_ClipInfo.IsHdmv() && (pes_stream_type == PRESENTATION_GRAPHICS_STREAM)) {
			return s;
		}

		stream_type = 0ULL;

		for (const auto& pes : PES_types) {
			if (pes.pes_stream_type == pes_stream_type) {
				stream_type |= pes.stream_type;
			}
		}
	}

	const auto& _streamData{ m_streamData[s] };
	if (_streamData.codec != stream_codec::NONE) {
		for (const auto& streamDesc : StreamDesc) {
			if (streamDesc.codec == _streamData.codec) {
				stream_type = streamDesc.stream_type;
				break;
			}
		}
	}

	if (!m_streams[stream_type::video].Find(s) && !m_streams[stream_type::audio].Find(s)
			&& ((!pesidValue && (pes_stream_type != INVALID))
				|| ((pesidValue >= 0xe0) && (pesidValue < 0xf0))
				|| (((pesidValue >= 0xfa) && (pesidValue <= 0xfe))
				&& (pesidValue != 0xfd)))) { // mpeg video/audio
		// MPEG2
		if (stream_type & MPEG2_VIDEO) {
			// Sequence/extension header can be split into multiple packets
			if (!m_streams[stream_type::video].Find(s)) {
				auto& h{ mpeg_streams[s] };
				if (h.data.size()) {
					if (h.data.size() < 512U) {
						const std::size_t size{ static_cast<std::size_t>(h.data.size()) };
						h.data.resize(size + static_cast<std::size_t>(len));
						ByteRead(h.data.data() + size, len);
					}
					if (h.data.size() >= 512U) {
						if (Read(h, h.data, &s.mt)) {
							s.codec = stream_codec::MPEG;
							type = stream_type::video;
						}
					}
				} else {
					CMediaType mt;
					if (Read(h, len, &mt)) {
						if (m_type == MPEG_TYPES::mpeg_ts) {
							Seek(start);
							h.data.resize(static_cast<std::size_t>(len));
							ByteRead(h.data.data(), len);
						} else {
							s.mt = mt;
							s.codec = stream_codec::MPEG;
							type = stream_type::video;
						}
					}
				}
			}
		}

		// AVC/H.264
		if ((type == stream_type::unknown) && (stream_type & H264_VIDEO)) {
			Seek(start);
			auto& avc{ avc_streams[s] };
			if (!m_streams[stream_type::video].Find(s) && !m_streams[stream_type::stereo].Find(s)
					&& Read(avc.h, len, avc.pData, &s.mt)) {
				if ((s.mt.subtype == MEDIASUBTYPE_AMVC) && !avc.h.bMixedMVC) {
					if (!m_bSupportMVCExtension) {
						m_ignore_pids.push_back(pid);
						return s;
					}
					s.codec = stream_codec::MVC;
					type = stream_type::stereo;
				} else {
					s.codec = stream_codec::H264;
					type = stream_type::video;
				}
			}
		}

		// HEVC/H.265
		if ((type == stream_type::unknown) && (stream_type & HEVC_VIDEO)) {
			Seek(start);
			auto& hevc{ hevc_streams[s] };
			if (!m_streams[stream_type::video].Find(s) && Read(hevc.h, len, hevc.pData, &s.mt)) {
				bool bIsDVStream{ false };
				if ((s.pid >= DV_SECONDARY_STREAM_PID_START) && (m_streams[stream_type::video].size() == 1U) && (m_streams[stream_type::video].front().codec == stream_codec::HEVC)) {
					CH265Nalu Nalu;
					Nalu.SetBuffer(hevc.pData.data(), hevc.pData.size());
					while (Nalu.ReadNext()) {
						const auto nalu_type{ Nalu.GetType() };
						if (nalu_type == NALU_TYPE_HEVC_UNSPEC62) {
							// Dolby Vision RPU
							bIsDVStream = true;
							break;
						}
					}

					if (!bIsDVStream && (hevc.pData.size() < MEGABYTE)) {
						return s;
					}
				}
				s.codec = bIsDVStream ? stream_codec::HEVC_DV_SECONDARY : stream_codec::HEVC;
				type = stream_type::video;
			}
		}

		// MPEG4 Video
		if ((type == stream_type::unknown) && (stream_type & MPEG4_VIDEO)) {
			Seek(start);
			mpeg4videohdr h;
			if (!m_streams[stream_type::video].Find(s) && Read(h, len, &s.mt)) {
				s.codec = stream_codec::MPEG4Video;
				type = stream_type::video;
			}
		}

		// AAC
		if ((type == stream_type::unknown) && (stream_type & AAC_AUDIO) && (m_type == MPEG_TYPES::mpeg_ts)) {
			Seek(start);
			aachdr h;
			if (!m_streams[stream_type::audio].Find(s) && Read(h, len, &s.mt, false)) {
				if ((h.channel_index == 0) && h.channels) {
					type = stream_type::audio;
				} else {
					m_aacValid[s].Handle(h);
					if (m_aacValid[s].IsValid()) {
						type = stream_type::audio;
					}
				}
			}
		}

		// AVS3 Video
		if ((type == stream_type::unknown) && (stream_type & AVS3_VIDEO) && (m_type == MPEG_TYPES::mpeg_ts)) {
			Seek(start);
			avs3_ts_hdr h;
			if (!m_streams[stream_type::video].Find(s) && Read(h, len, &s.mt)) {
				s.codec = stream_codec::AVS3;
				type = stream_type::video;

				m_pix_fmt = h.bitdepth == 10 ? AV_PIX_FMT_YUV420P10 : AV_PIX_FMT_YUV420P;
			}
		}

		// VVC Video
		if ((type == stream_type::unknown) && (stream_type & VVC_VIDEO) && (m_type == MPEG_TYPES::mpeg_ts)) {
			Seek(start);
			auto& vvc{ vvc_streams[s] };
			if (!m_streams[stream_type::video].Find(s) && Read(vvc.h, len, vvc.pData, &s.mt)) {
				s.codec = stream_codec::VVC;
				type = stream_type::video;
			}
		}

		// AV1 Video
		if ((type == stream_type::unknown) && (stream_type & AV1_VIDEO) && (m_type == MPEG_TYPES::mpeg_ts)) {
			Seek(start);

			std::vector<BYTE> buffer(len);
			ByteRead(buffer.data(), len);
			AV1Parser::AV1SequenceParameters seq_params;
			std::vector<std::uint8_t> obu_sequence_header;
			if (AV1Parser::ParseOBU(buffer.data(), buffer.size(), seq_params, obu_sequence_header)) {
				s.mt.SetTemporalCompression(TRUE);
				s.mt.SetVariableSize();
				s.mt.majortype = MEDIATYPE_Video;
				s.mt.subtype = MEDIASUBTYPE_AV01;
				s.mt.formattype = FORMAT_VIDEOINFO2;

				VIDEOINFOHEADER2* const vih2{ reinterpret_cast<VIDEOINFOHEADER2*>(const_cast<void*>(static_cast<const void*>(s.mt.AllocFormatBuffer(sizeof(VIDEOINFOHEADER2) + 4 + obu_sequence_header.size())))) };
				std::memset(vih2, 0, s.mt.FormatLength());
				vih2->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
				vih2->bmiHeader.biWidth = seq_params.width;
				vih2->bmiHeader.biHeight = seq_params.height;
				vih2->bmiHeader.biPlanes = 1;
				vih2->bmiHeader.biBitCount = 24;
				vih2->bmiHeader.biCompression = FCC('AV01');
				vih2->bmiHeader.biSizeImage = DIBSIZE(vih2->bmiHeader);
				vih2->dwInterlaceFlags = 0;
				vih2->rcSource = vih2->rcTarget = { 0, 0, static_cast<LONG>(seq_params.width), static_cast<LONG>(seq_params.height) };

				BYTE* const extra{ reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>((vih2 + 1)))) };

				CBitsWriter bw(extra, 4);
				bw.writeBits(1, 1); // marker
				bw.writeBits(7, 1); // version
				bw.writeBits(3, seq_params.profile);
				bw.writeBits(5, seq_params.level);
				bw.writeBits(1, seq_params.tier);
				bw.writeBits(1, seq_params.bitdepth > 8);
				bw.writeBits(1, seq_params.bitdepth == 12);
				bw.writeBits(1, seq_params.monochrome);
				bw.writeBits(1, seq_params.chroma_subsampling_x);
				bw.writeBits(1, seq_params.chroma_subsampling_y);
				bw.writeBits(2, seq_params.chroma_sample_position);
				bw.writeBits(8, 0); // padding

				std::memcpy(extra + 4, obu_sequence_header.data(), obu_sequence_header.size());

				s.codec = stream_codec::AV1;
				type = stream_type::video;
			}
		}
	}

	if ((type == stream_type::unknown)
			&& !m_streams[stream_type::audio].Find(s) && !m_streams[stream_type::video].Find(s)
			&& ((pes_stream_type != INVALID)
				|| ((pesidValue >= 0xc0) && (pesidValue < 0xe0)))) { // mpeg audio
		// AAC_LATM
		if ((type == stream_type::unknown) && (stream_type & AAC_AUDIO) && (m_type == MPEG_TYPES::mpeg_ts)) {
			Seek(start);
			latm_aachdr h;
			if (Read(h, len, &s.mt)) {
				m_aaclatmValid[s].Handle(h);
				if (m_aaclatmValid[s].IsValid()) {
					type = stream_type::audio;
				}
			}
		}

		// AAC
		if ((type == stream_type::unknown) && (stream_type & AAC_AUDIO)) {
			Seek(start);
			aachdr h;
			if (Read(h, len, &s.mt)) {
				if ((h.channel_index == 0) && h.channels) {
					type = stream_type::audio;
				} else {
					m_aacValid[s].Handle(h);
					if (m_aacValid[s].IsValid()) {
						type = stream_type::audio;
					}
				}
			}
		}

		// MPEG Audio
		if ((type == stream_type::unknown) && (stream_type & MPEG_AUDIO)) {
			Seek(start);
			mpahdr h;
			if (Read(h, len, &s.mt, false, true)) {
				m_mpaValid[s].Handle(h);
				if (m_mpaValid[s].IsValid()) {
					type = stream_type::audio;
				}
			}
		}

		// AC3
		if ((type == stream_type::unknown) && (stream_type & AC3_AUDIO)) {
			Seek(start);
			ac3hdr h;
			if (pes_stream_type == AUDIO_STREAM_AC3_TRUE_HD) {
				if (m_AC3CoreOnly) {
					if (Read(h, len, &s.mt)) { // AC3 sub-stream
						type = stream_type::audio;
					}
				} else {
					if (Read(h, len, &s.mt, false, false)) { // TrueHD core
						type = stream_type::audio;
					}
				}
			} else if (Read(h, len, &s.mt) && (h.frame_type == EAC3_FRAME_TYPE_INDEPENDENT)) {
				m_ac3Valid[s].Handle(h);
				if (m_ac3Valid[s].IsValid()) {
					type = stream_type::audio;
				}
			}
		}

		// ADX ADPCM
		if ((type == unknown) && (m_type == MPEG_TYPES::mpeg_ps)) {
			Seek(start);
			adx_adpcm_hdr h;
			if (Read(h, len, &s.mt)) {
				type = audio;
			}
		}

		if ((type == unknown) && (m_type == MPEG_TYPES::mpeg_ps)
				&& m_bIMKH_CCTV && (pesidValue == 0xc0)
				&& (stream_type != MPEG_AUDIO) && (stream_type != AAC_AUDIO)) {
			pcm_law_hdr h;
			if (pes_stream_type == 0x91) {
				// Mu-law PCM
				if (Read(h, false, &s.mt)) {
					type = audio;
				}
			}
			else if (len > 80) {
				// A-law PCM
				if (Read(h, true, &s.mt)) {
					type = audio;
				}
			}
		}
	}

	if ((type == stream_type::unknown)
			&& ((pesidValue == 0xbd) || (pesidValue == 0xfd))) { // private stream 1
		if (s.pid) {
			if (!m_streams[stream_type::video].Find(s) && !m_streams[stream_type::audio].Find(s) && !m_streams[stream_type::subpic].Find(s)) {
				// AC-4
				if ((type == stream_type::unknown) && (stream_type & AC4_AUDIO) && (m_type == MPEG_TYPES::mpeg_ts)) {
					Seek(start);
					ac4hdr h;
					if (Read(h, len, &s.mt)) {
						m_ac4Valid[s].Handle(h);
						if (m_ac4Valid[s].IsValid()) {
							if (h.objectCoding) {
								DLog(L"CMpegSplitterFile::AddStream() : AC4 stream (pid %hu) with object coding is not supported in the decoder, ignore it.", pid);
								m_ignore_pids.push_back(pid);
								return s;
							} else {
								type = stream_type::audio;
							}
						}
					}
				}

				// AAC_LATM
				if ((type == stream_type::unknown) && (stream_type & AAC_AUDIO) && (m_type == MPEG_TYPES::mpeg_ts)) {
					Seek(start);
					latm_aachdr h;
					if (Read(h, len, &s.mt)) {
						m_aaclatmValid[s].Handle(h);
						if (m_aaclatmValid[s].IsValid()) {
							type = stream_type::audio;
						}
					}
				}

				// AAC
				if ((type == stream_type::unknown) && (stream_type & AAC_AUDIO) && (m_type == MPEG_TYPES::mpeg_ts)) {
					Seek(start);
					aachdr h;
					if (Read(h, len, &s.mt)) {
						m_aacValid[s].Handle(h);
						if (m_aacValid[s].IsValid()) {
							type = stream_type::audio;
						}
					}
				}

				// AC3, E-AC3, TrueHD
				if ((type == stream_type::unknown) && (stream_type & AC3_AUDIO)) {
					Seek(start);
					ac3hdr h;
					if (pes_stream_type == AUDIO_STREAM_AC3_TRUE_HD) {
						if (m_AC3CoreOnly) {
							if (Read(h, len, &s.mt)) { // AC3 sub-stream
								type = stream_type::audio;
							}
						} else {
							if (Read(h, len, &s.mt, false, false)) { // TrueHD core
								type = stream_type::audio;
							}
						}
					} else if (Read(h, len, &s.mt) && (h.frame_type == EAC3_FRAME_TYPE_INDEPENDENT)) {
						s.codec = h.bsid <= 10 ? stream_codec::AC3 : stream_codec::EAC3;
						const auto wfe{ reinterpret_cast<WAVEFORMATEX*>(s.mt.pbFormat) };
						s.bParseEAC3SubStream = (wfe->nChannels == 6);
						type = stream_type::audio;
					}
				}

				// DTS, DTS HD, DTS HD MA
				if ((type == stream_type::unknown) && (stream_type & DTS_AUDIO)) {
					Seek(start);
					dtshdr h;
					if (Read(h, len, &s.mt, false)) {
						s.dts.bDTSCore = true;
						type = stream_type::audio;

						if ((pes_stream_type == AUDIO_STREAM_DTS_HD) || (pes_stream_type == AUDIO_STREAM_DTS_HD_MASTER_AUDIO)) {
							Seek(start);
							auto& h{ dtshd_streams[s] };
							h.pData.reserve(static_cast<std::size_t>(16)* KILOBYTE);
							h.pData.resize(static_cast<std::size_t>(len));
							ByteRead(h.pData.data(), len);
						}
					}
				}

				// DTS Express
				if ((type == stream_type::unknown) && (stream_type & DTS_EXPRESS_AUDIO)) {
					Seek(start);
					dtslbr_hdr h;
					if (Read(h, len, &s.mt)) {
						s.dts.bDTSHD = true;
						type = stream_type::audio;
					}
				}

				// OPUS
				if ((type == stream_type::unknown) && stream_type & OPUS_AUDIO) {
					Seek(start);
					opus_ts_hdr h;
					if (Read(h, len, _streamData.pmt.extraData, &s.mt)) {
						type = stream_type::audio;
					}
				}

				// VC1
				if ((type == stream_type::unknown) && (stream_type & VC1_VIDEO)) {
					Seek(start);
					vc1hdr h;
					if (Read(h, len, &s.mt)) {
						s.codec = stream_codec::VC1;
						type = stream_type::video;
					}
				}

				// DIRAC
				if ((type == stream_type::unknown) && (stream_type & DIRAC_VIDEO)) {
					Seek(start);
					dirachdr h;
					if (Read(h, len, &s.mt)) {
						type = stream_type::video;
					}
				}

				// DVB subtitles
				if ((type == stream_type::unknown) && (stream_type & DVB_SUB)) {
					Seek(start);
					dvbsubhdr h;
					if (Read(h, len, &s.mt, _streamData.pmt.iso_639_codes.data())) {
						s.codec = stream_codec::DVB;
						type = stream_type::subpic;
					}
				}

				// Teletext subtitles
				if ((type == stream_type::unknown) && (pesidValue == 0xbd) && (stream_type & TELETEXT_SUB)) {
					Seek(start);
					teletextsubhdr h;
					if (Read(h, len, &s.mt, _streamData.pmt.iso_639_codes.data())) {
						s.codec = stream_codec::TELETEXT;
						type = stream_type::subpic;
					}
				}

				// AES3
				if ((type == stream_type::unknown) && (stream_type == AES3_AUDIO)) {
					Seek(start);
					aes3_ts_hdr h;
					if (Read(h, len, &s.mt)) {
						type = stream_type::audio;
					}
				}

				// LPCM Audio
				if ((type == stream_type::unknown) && (stream_type & LPCM_AUDIO)) {
					Seek(start);
					if (ReadHDMVLPCMHdr(&s.mt)) {
						type = stream_type::audio;
					}
				}

				// PGS subtitles
				if ((type == stream_type::unknown) && (stream_type & PGS_SUB)) {
					Seek(start);

					int nProgram;
					const CHdmvClipInfo::Stream *pClipInfo;
					[[maybe_unused]] const program* const pProgram{ FindProgram(s.pid, &nProgram, &pClipInfo) };

					hdmvsubhdr h;
					if (Read(h, &s.mt, pClipInfo ? pClipInfo->m_LanguageCode.data() : _streamData.pmt.iso_639_codes.data())) {
						s.codec = stream_codec::PGS;
						type = stream_type::subpic;
					}
				}
			} else if (!m_bOpeningCompleted && (type == stream_type::unknown)) {
				if ((pes_stream_type == AUDIO_STREAM_DTS_HD) || (pes_stream_type == AUDIO_STREAM_DTS_HD_MASTER_AUDIO)) {
					stream* const source{ reinterpret_cast<stream*>(const_cast<void*>(static_cast<const void*>(m_streams[stream_type::audio].GetStream(s)))) };
					if (source && (source->dts.bDTSCore) && (!source->dts.bDTSHD) && (source->mt.pbFormat)) {
						auto& h{ dtshd_streams[s] };
						const auto size{ h.pData.size() };
						h.pData.resize(size + len);
						ByteRead(h.pData.data() + size, len);

						if (h.pData.size() >= static_cast<std::size_t>(16) * KILOBYTE) {
							BYTE* const start{ h.pData.data() };
							BYTE* const end{ start + h.pData.size() };
							audioframe_t aframe;
							const int size{ static_cast<int>(ParseDTSHeader(start, &aframe)) };
							if (size) {
								auto wfe{ reinterpret_cast<WAVEFORMATEX*>(source->mt.pbFormat) };
								if (aframe.samples) {
									wfe->nAvgBytesPerSec = size * aframe.samplerate / aframe.samples;
								}
								if (start + size + 40 <= end) {
									if (ParseDTSHDHeader(start + size, end - start - size, &aframe)) {
										wfe->nSamplesPerSec = aframe.samplerate;
										wfe->nChannels = aframe.channels;
										if (aframe.param1) {
											wfe->wBitsPerSample = aframe.param1;
										}
										wfe->nBlockAlign = wfe->nChannels * wfe->wBitsPerSample / 8;
										if ((aframe.param2 == DCA_PROFILE_HD_HRA) || (aframe.param2 == DCA_PROFILE_HD_HRA_X) || (aframe.param2 == DCA_PROFILE_HD_HRA_X_IMAX)) {
											wfe->nAvgBytesPerSec += CalcBitrate(aframe) / 8;
										} else {
											wfe->nAvgBytesPerSec = 0;
										}

										wfe = reinterpret_cast<WAVEFORMATEX*>(source->mt.ReallocFormatBuffer(sizeof(WAVEFORMATEX) + 1));
										wfe->cbSize = 1;
										(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>((wfe + 1)))))[0] = aframe.param2;
									}
								}
							}

							source->dts.bDTSHD = true;
						}
					}
				} else if ((pes_stream_type == AUDIO_STREAM_AC3) || (pes_stream_type == AUDIO_STREAM_AC3_PLUS) || (pes_stream_type == AUDIO_STREAM_EAC3) || (pes_stream_type == SECONDARY_AUDIO_AC3_PLUS)) {
					stream* const source{ reinterpret_cast<stream*>(const_cast<void*>(static_cast<const void*>(m_streams[stream_type::audio].GetStream(s)))) };
					if (source && (source->mt.pbFormat) && (source->bParseEAC3SubStream)) {
						Seek(start);
						ac3hdr h;
						CMediaType mt;
						if (Read(h, len, &mt) && (h.frame_type == EAC3_FRAME_TYPE_DEPENDENT)) {
							const WAVEFORMATEX* const wfeEAC3{ reinterpret_cast<WAVEFORMATEX*>(mt.pbFormat) };
							WAVEFORMATEX* wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(source->mt.pbFormat))) };
							if ((wfeEAC3->nSamplesPerSec == wfe->nSamplesPerSec) && (wfeEAC3->nChannels == 4)) {
								source->codec = stream_codec::EAC3;
								source->bParseEAC3SubStream = false;
								source->mt.subtype = MEDIASUBTYPE_DOLBY_DDPLUS;

								wfe->nChannels += wfeEAC3->nChannels - 2;
								wfe->nAvgBytesPerSec += wfeEAC3->nAvgBytesPerSec;

								// Atmos flag
								if (mt.cbFormat == sizeof(WAVEFORMATEX) + 1) {
									wfe = reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(source->mt.ReallocFormatBuffer(sizeof(WAVEFORMATEX) + 1))));
									wfe->cbSize = 1;
									(reinterpret_cast<BYTE*>(wfe + 1))[0] = (reinterpret_cast<const BYTE*>(wfeEAC3 + 1))[0];
								}
							}
						}
					}
				}
			}
		} else if (pesidValue == 0xfd) {
			vc1hdr h;
			if (!m_streams[stream_type::video].Find(s) && Read(h, len, &s.mt)) {
				s.codec = stream_codec::VC1;
				type = stream_type::video;
			}
		} else {
			const BYTE b{ static_cast<BYTE>(BitRead(8, true)) };
			WORD w{ static_cast<WORD>(BitRead(16, true)) };
			const DWORD dw{ static_cast<DWORD>(BitRead(32, true)) };

			if (((b >= 0x80) && (b < 0x88)) || (w == 0x0b77)) { // ac3
				s.ps1id = ((b >= 0x80) && (b < 0x88)) ? static_cast<BYTE>((BitRead(32) >> 24)): 0x80;

				ac3hdr h { 0 };
				if (!m_streams[stream_type::audio].Find(s)) {
					if (Read(h, len, &s.mt) && (h.frame_type == EAC3_FRAME_TYPE_INDEPENDENT)) {
						m_ac3Valid[s].Handle(h);
						if (m_ac3Valid[s].IsValid()) {
							type = stream_type::audio;
						}
					}
				}
			} else if (((b >= 0x88) && (b < 0x90)) || (dw == 0x7ffe8001)) { // dts
				s.ps1id = ((b >= 0x88) && (b < 0x90)) ? static_cast<BYTE>((BitRead(32) >> 24)): 0x88;

				dtshdr h;
				if (!m_streams[stream_type::audio].Find(s) && Read(h, len, &s.mt)) {
					type = stream_type::audio;
				}
			} else if ((b >= 0xa0) && (b < 0xa8)) { // lpcm
				s.ps1id = static_cast<BYTE>(BitRead(8));

				if (auto stream{ m_streams[stream_type::audio].GetStream(s) }) {
					switch (stream->codec) {
						case stream_codec::DVDAudio: {
								BitRead(8);
								const WORD headersize{ static_cast<WORD>(BitRead(16)) };
								Seek(start + 4 + headersize);
							}
							break;
						case stream_codec::MLP:
							Seek(start + 10);
							break;
						case stream_codec::DVDLPCM:
							Seek(start + 7);
							break;
					}
				} else {
					do {
						// DVD-Audio LPCM
						if (b == 0xa0) {
							BitRead(8); // Continuity Counter - counts from 0x00 to 0x1f and then wraps to 0x00.
							const DWORD headersize{ static_cast<DWORD>(BitRead(16)) }; // LPCM_header_length
							if ((headersize >= 8) && (headersize + 4 < len)) {
								if (ReadDVDALPCMHdr(&s.mt)) {
									Seek(start + 4 + headersize);
									s.codec = stream_codec::DVDAudio;
									type = stream_type::audio;
									break;
								}
							}
						}
						// DVD-Audio MLP
						else if ((b == 0xa1) && (len > 10)) {
							BitRead(8); // Continuity Counter: 0x00..0x1f or 0x20..0x3f or 0x40..0x5f or 0x80..0x9f
							BitRead(8); // some unknown data
							const BYTE headersize{ static_cast<BYTE>(BitRead(8)) }; // MLP_header_length (always equal 6?)
							BitRead(32); // some unknown data
							BitRead(16); // some unknown data
							if (headersize == 6) { // MLP?
								// MLP header may be missing in the first package
								mlphdr h;
								if (Read(h, len - 10, &s.mt, true)) {
									// This is exactly the MLP.
									s.codec = stream_codec::MLP;
									type = stream_type::audio;
								}

								Seek(start + 10);
								break;
							}
						}

						// DVD LPCM
						Seek(start + 4);
						if (ReadDVDLPCMHdr(&s.mt)) {
							s.codec = stream_codec::DVDLPCM;
							type = stream_type::audio;
						}
					} while (false);
				}
			} else if ((b >= 0x20) && (b < 0x40)) { // DVD subpic
				s.ps1id = static_cast<BYTE>(BitRead(8));

				dvdspuhdr h;
				if (!m_streams[stream_type::subpic].Find(s) && Read(h, &s.mt)) {
					type = stream_type::subpic;
				}
			} else if ((b >= 0x70) && (b < 0x80)) { // SVCD subpic
				s.ps1id = static_cast<BYTE>(BitRead(8));

				svcdspuhdr h;
				if (!m_streams[stream_type::subpic].Find(s) && Read(h, &s.mt)) {
					type = stream_type::subpic;
				}
			} else if ((b >= 0x00) && (b < 0x10)) { // CVD subpic
				s.ps1id = static_cast<BYTE>(BitRead(8));

				cvdspuhdr h;
				if (!m_streams[stream_type::subpic].Find(s) && Read(h, &s.mt)) {
					type = stream_type::subpic;
				}
			} else if ((w == 0xffa0) || (w == 0xffa1)) { // ps2-mpg audio
				s.ps1id = static_cast<BYTE>(BitRead(8));
				s.pid   = static_cast<WORD>(((BitRead(8) << 8) | BitRead(16))); // pid = 0xa000 | track id

				ps2audhdr h;
				if (!m_streams[stream_type::audio].Find(s) && Read(h, &s.mt)) {
					type = stream_type::audio;
				}
			} else if (w == 0xff90) { // ps2-mpg ac3 or subtitles
				s.ps1id = static_cast<BYTE>(BitRead(8));
				s.pid   = static_cast<WORD>(((BitRead(8) << 8) | BitRead(16))); // pid = 0x9000 | track id

				w = static_cast<WORD>(BitRead(16, true));

				if (w == 0x0b77) {
					ac3hdr h;
					if (!m_streams[stream_type::audio].Find(s) && Read(h, len, &s.mt, false) && (h.frame_type == EAC3_FRAME_TYPE_INDEPENDENT)) {
						type = stream_type::audio;
					}
				} else if (w == 0x0000) { // usually zero...
					ps2subhdr h;
					if (!m_streams[stream_type::subpic].Find(s) && Read(h, &s.mt)) {
						type = stream_type::subpic;
					}
				}
			} else if ((b >= 0xc0) && (b < 0xcf)) { // dolby digital/dolby digital +
				s.ps1id = static_cast<BYTE>(BitRead(8));
				// skip audio header - 3-byte
				BitRead(24);
				ac3hdr h;
				if (!m_streams[stream_type::audio].Find(s) && Read(h, len, &s.mt) && (h.frame_type == EAC3_FRAME_TYPE_INDEPENDENT)) {
					type = stream_type::audio;
				}
			} else if ((b >= 0xb0) && (b < 0xbf)) { // truehd
				s.ps1id = static_cast<BYTE>(BitRead(8));
				// TrueHD audio has a 4-byte header
				BitRead(32);
				ac3hdr h;
				if (!m_streams[stream_type::audio].Find(s) && Read(h, len, &s.mt, false, false)) {
					type = stream_type::audio;
				}
			}
		}
	}

	if (bAddStream && (type != stream_type::unknown) && !m_streams[type].Find(s)) {
		if (s.pid) {
			if (!s.iso_639_codes[0] && _streamData.pmt.iso_639_codes[0]) {
				::strcpy_s(s.iso_639_codes.data(), s.iso_639_codes.size(), _streamData.pmt.iso_639_codes.data());
			}

			for (int t{ static_cast<int>(stream_type::video) }; t < stream_type::unknown; ++t) {
				if (m_streams[t].Find(s)) {
					return s;
				}
			}
		}

		if ((type == stream_type::video) || (type == stream_type::stereo)) {
			REFERENCE_TIME rtAvgTimePerFrame{ 1 };
			ExtractAvgTimePerFrame(&s.mt, rtAvgTimePerFrame);

			if (rtAvgTimePerFrame < 50000) {
				const __int64 _pos{ static_cast<__int64>(GetPos()) };
				Seek(m_posMin);

				__int64 nextPos;
				REFERENCE_TIME rt{ NextPTS(s, s.codec, nextPos) };
				if (rt != INVALID_TIME) {
					const std::size_t timestamp_num{ 30U };
					std::vector<REFERENCE_TIME> timecodes;
					timecodes.reserve(timestamp_num);

					Seek(nextPos);
					[[maybe_unused]] const int count{ 0 };
					for (;;) {
						rt = NextPTS(s, s.codec, nextPos);
						if (rt == INVALID_TIME) {
							break;
						}

						timecodes.push_back(rt);
						if (timecodes.size() >= timestamp_num) {
							break;
						}

						Seek(nextPos);
					}

					rtAvgTimePerFrame = TimecodeAnalyzer::CalculateFrameTime(timecodes, 1, 10000);
					if (rtAvgTimePerFrame == 0) {
						rtAvgTimePerFrame = 333666; // 29.97 fps
					}

					if (s.mt.formattype == FORMAT_MPEG2_VIDEO) {
						(reinterpret_cast<MPEG2VIDEOINFO*>(s.mt.pbFormat))->hdr.AvgTimePerFrame = rtAvgTimePerFrame;
					} else if (s.mt.formattype == FORMAT_MPEGVideo) {
						(reinterpret_cast<MPEG1VIDEOINFO*>(s.mt.pbFormat))->hdr.AvgTimePerFrame = rtAvgTimePerFrame;
					} else if (s.mt.formattype == FORMAT_VIDEOINFO2) {
						(reinterpret_cast<VIDEOINFOHEADER2*>(s.mt.pbFormat))->AvgTimePerFrame   = rtAvgTimePerFrame;
					} else if (s.mt.formattype == FORMAT_VideoInfo) {
						(reinterpret_cast<VIDEOINFOHEADER*>(s.mt.pbFormat))->AvgTimePerFrame    = rtAvgTimePerFrame;
					}
				}

				Seek(_pos);
			}
		}

		if (m_bOpeningCompleted) {
			s.mts.push_back(s.mt);
		}

		if (!m_bOpeningCompleted || !m_streams[type].empty()) {
			BOOL bAdded{ static_cast<BOOL>(FALSE) };
			if ((_streamData.codec == stream_codec::TELETEXT) && !_streamData.pmt.tlxPages.empty()) {
				for (auto& tlxPage : _streamData.pmt.tlxPages) {
					if (tlxPage.bSubtitle && (tlxPage.page != 0x100)) {
						s.tlxPage = tlxPage.page;
						::strcpy_s(s.iso_639_codes.data(), s.iso_639_codes.size(), tlxPage.iso_639_codes.data());
						FreeMediaType(s.mt);
						s.mt.InitMediaType();

						teletextsubhdr hdr;
						Read(hdr, 0, &s.mt, tlxPage.iso_639_codes.data(), false);

						m_streams[type].Insert(s);
						bAdded = TRUE;
					}
				}
			}
			if (!bAdded) {
				m_streams[type].Insert(s);
			}
		}
	}

	return s;
}

void CMpegSplitterFile::AddHdmvPGStream(const WORD pid, const LPCSTR language_code) {
	stream s;
	s.pid   = pid;
	s.pesid = 0xbd;

	hdmvsubhdr h;
	if (!m_streams[stream_type::subpic].Find(s) && Read(h, &s.mt, language_code)) {
		m_streams[stream_type::subpic].Insert(s);
	}
}

[[nodiscard]] CMpegSplitterFile::CStreamList* CMpegSplitterFile::GetMasterStream() {
	return
		!m_streams[stream_type::video].empty()  ? &m_streams[stream_type::video]  :
		!m_streams[stream_type::audio].empty()  ? &m_streams[stream_type::audio]  :
		!m_streams[stream_type::subpic].empty() ? &m_streams[stream_type::subpic] :
		nullptr;
}

void CMpegSplitterFile::ReadPrograms(const trhdr& h) {
	if (h.bytes <= 9) {
		return;
	}

	auto it{ m_ProgramData.find(h.pid) };
	if ((it != m_ProgramData.end()) && (it->second.bFinished)) {
		return;
	}

	programData* ProgramData{ (it != m_ProgramData.end()) ? &it->second : nullptr };
	if (h.payload && h.payloadstart) {
		if (BitRead(24, true) == 0x000001) {
			return;
		}

		static std::array<BYTE, 184U> psiData{};
		ByteRead(psiData.data(), h.bytes);
		CGolombBuffer gb(psiData.data(), h.bytes);
		const BYTE pointer_field{ static_cast<BYTE>(gb.BitRead(8)) };
		gb.SkipBytes(pointer_field);

		while ((gb.RemainingSize() >= 3) && (gb.GetBufferPos()[0] != 0xFF)) {
			const BYTE table_id{ static_cast<BYTE>(gb.BitRead(8)) };
			const BYTE section_syntax_indicator{ static_cast<BYTE>(gb.BitRead(1)) };
			gb.BitRead(1); // private_bits
			gb.BitRead(2); // reserved1
			gb.BitRead(2); // section_length_unused
			WORD section_length{ static_cast<WORD>(gb.BitRead(10)) };
			if (section_syntax_indicator) {
				if (gb.RemainingSize() < 5) {
					break;
				}
				gb.SkipBytes(5);
				section_length -= 5;
			}

			const BYTE crc_size{ static_cast<BYTE>(section_syntax_indicator * 4) };
			if (section_length > 0 + crc_size) {
				bool bSkipTable{ false };
				switch (table_id) {
					case DVB_SI::SI_PAT:
						if (h.pid != MPEG2_PID::PID_PAT) {
							bSkipTable = true;
						}
						break;
					case DVB_SI::SI_SDT:
					case 0x46:
						if (m_programs.empty() || (h.pid != MPEG2_PID::PID_SDT)) {
							bSkipTable = true;
						}
						break;
					case 0xC8:
					case 0xC9:
					case 0xDA:
						if (m_programs.empty() || (h.pid != MPEG2_PID::PID_VCT)) {
							bSkipTable = true;
						}
						break;
					case DVB_SI::SI_PMT:
						break;
					default:
						bSkipTable = true;
				}

				const int max_len{ static_cast<int>(std::min(gb.RemainingSize(), static_cast<int>(section_length))) };
				if (max_len > 0) {
					if (bSkipTable) {
						gb.SkipBytes(max_len);
					} else {
						ProgramData = &m_ProgramData[h.pid];

						ProgramData->table_id       = table_id;
						ProgramData->section_length = section_length;
						ProgramData->crc_size       = crc_size;

						ProgramData->pData.resize(max_len);
						gb.ReadBuffer(ProgramData->pData.data(), max_len);
					}
				}
			}
		}
	} else if (ProgramData && (!ProgramData->pData.empty())) {
		const std::size_t data_len{ static_cast<std::size_t>(ProgramData->pData.size()) };
		const std::size_t max_len{ static_cast<std::size_t>(std::min(static_cast<std::size_t>(h.bytes), ProgramData->section_length - data_len)) };

		ProgramData->pData.resize(data_len + max_len);
		ByteRead(ProgramData->pData.data() + data_len, max_len);
	}

	if (ProgramData && (ProgramData->IsFull())) {
		if (ProgramData->crc_size) {
			ProgramData->pData.resize(ProgramData->pData.size() - ProgramData->crc_size); // exclude CRC32
		}
		switch (ProgramData->table_id) {
			case DVB_SI::SI_PAT:
				ReadPAT(ProgramData->pData);
				break;
			case DVB_SI::SI_PMT:
				ReadPMT(ProgramData->pData, h.pid);
				break;
			case DVB_SI::SI_SDT: // DVB - Service Description Table - actual_transport_stream
			case 0x46:           // DVB - Service Description Table - other_transport_stream
				ReadSDT(ProgramData->pData);
				break;
			case 0xC8: // ATSC - Terrestrial Virtual Channel Table (TVCT)
			case 0xC9: // ATSC - Cable Virtual Channel Table (CVCT) / Long-form Virtual Channel Table (L-VCT)
			case 0xDA: // ATSC - Satellite VCT (SVCT)
				ReadVCT(ProgramData->pData, ProgramData->table_id);
				break;
		}

		ProgramData->Finish();
	}
}

void CMpegSplitterFile::ReadPAT(std::vector<BYTE>& pData)
{
	CGolombBuffer gb(pData.data(), pData.size());
	const int len{ static_cast<int>(gb.GetSize()) };

	for (int i{ static_cast<int>(len/4) }; i > 0; --i) {
		const WORD program_number{ static_cast<WORD>(gb.BitRead(16)) };
		[[maybe_unused]] const BYTE reserved{ static_cast<BYTE>(gb.BitRead(3)) };
		const WORD pid{ static_cast<WORD>(gb.BitRead(13)) };
		if (program_number != 0) {
			m_programs[pid].program_number = program_number;
		}
	}
}

static const std::array<char, 4U> und{ 'u', 'n', 'd', '\0' };

// ISO 639 language descriptor
static void Descriptor_0A(CGolombBuffer& gb, const LPSTR ISO_639_codes) {
	const std::array<char, 4U> ch{};
	gb.ReadBuffer(reinterpret_cast<BYTE *>(const_cast<void*>(static_cast<const void*>(ch.data()))), 3); // ISO 639 language code
	gb.BitRead(8);                // audio type

	if (ch[0] && std::strncmp(ch.data(), und.data(), 3)) {
		::strcpy_s(ISO_639_codes, 4, ch.data());
	}
}

// Teletext descriptor
static void Descriptor_56(CGolombBuffer& gb, const int descriptor_length, const LPSTR ISO_639_codes, CMpegSplitterFile::teletextPages& tlxPages) {
	tlxPages.clear();

	const int section_len{ 5 };
	int pos{ 0 };
	while (pos <= descriptor_length - section_len) {
		const std::array<char, 4U> ch{};
		gb.ReadBuffer(reinterpret_cast<BYTE *>(const_cast<void*>(static_cast<const void*>(ch.data()))), 3); // ISO 639 language code
		const BYTE teletext_type{ static_cast<BYTE>(gb.BitRead(5)) };
		BYTE teletext_magazine_number{ static_cast<BYTE>(gb.BitRead(3)) };
		const BYTE teletext_page_number_1{ static_cast<BYTE>(gb.BitRead(4)) };
		const BYTE teletext_page_number_2{ static_cast<BYTE>(gb.BitRead(4)) };

		if (!ISO_639_codes[0] && ch[0] && std::strncmp(ch.data(), und.data(), 3)) {
			::strcpy_s(ISO_639_codes, 4, ch.data());
		}

		CMpegSplitterFile::teletextPage tlxPage;

		if (teletext_magazine_number == 0) { teletext_magazine_number = 8; }
		tlxPage.bSubtitle = ((teletext_type == 0x02) || (teletext_type == 0x05));
		tlxPage.page = (teletext_magazine_number << 8) | (teletext_page_number_1 << 4) | teletext_page_number_2;
		::strcpy_s(tlxPage.iso_639_codes.data(), tlxPage.iso_639_codes.size(), ch.data());

		if (std::find(tlxPages.cbegin(), tlxPages.cend(), tlxPage) == tlxPages.cend()) {
			tlxPages.emplace_back(tlxPage);
		}

		pos += section_len;
	}

#ifdef DEBUG_OR_LOG
	if (!tlxPages.empty()) {
		DLog(L"ReadPMT() : found %Iu teletext pages", tlxPages.size());
		for (auto& tlxPage : tlxPages) {
			DLog(L"    => 0x%03x - '%hs', %s", tlxPage.page, tlxPage.iso_639_codes.data(), tlxPage.bSubtitle ? L"subtitle" : L"teletext");
		}
	}
#endif
}

// Subtitling descriptor
static void Descriptor_59(CGolombBuffer& gb, const int descriptor_length, LPSTR const ISO_639_codes) {
	const int section_len{ 8 };
	int pos{ 0 };
	std::size_t offset{ 0U };
	while (pos <= descriptor_length - section_len) {
		const std::array<char, 4U> ch{};
		gb.ReadBuffer(reinterpret_cast<BYTE *>(const_cast<void*>(static_cast<const void*>(ch.data()))), 3); // ISO 639 language code
		gb.BitRead(8);                // subtitling type
		gb.BitRead(16);               // composition pageid
		gb.BitRead(16);               // ancillary page id

		if (ch[0] && std::strncmp(ch.data(), und.data(), 3)) {
			if (offset) {
				ISO_639_codes[offset] = ',';
				++offset;
			}
			::strcpy_s(ISO_639_codes + offset, 4, ch.data());
			offset += 3;
		}

		pos += section_len;
	}
}

static const std::array<BYTE, 30U> opus_default_extradata{
	'O', 'p', 'u', 's', 'H', 'e', 'a', 'd',
	1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

static const std::array<BYTE, 9U> opus_coupled_stream_cnt{
	1, 0, 1, 1, 2, 2, 2, 3, 3
};

static const std::array<BYTE, 9U> opus_stream_cnt{
	1, 1, 1, 2, 2, 3, 4, 4, 5,
};

static const std::array<std::array<BYTE, 8U>, 8U> opus_channel_map{{
	{{ 0 }},
	{{ 0,1 }},
	{{ 0,2,1 }},
	{{ 0,1,2,3 }},
	{{ 0,4,1,2,3 }},
	{{ 0,4,1,2,3,5 }},
	{{ 0,4,1,2,3,5,6 }},
	{{ 0,6,1,2,3,4,5,7 }},
}};

struct MP4Descr {
	WORD active_es_id{ 0U };
	std::map<WORD, std::vector<BYTE>> dec_config_descr;

	void Clear() {
		active_es_id = 0;
		dec_config_descr.clear();
	}
};

MP4Descr mp4_descr;

#define MP4ODescrTag           0x01
#define MP4IODescrTag          0x02
#define MP4ESDescrTag          0x03
#define MP4DecConfigDescrTag   0x04
#define MP4DecSpecificDescrTag 0x05
#define MP4SLDescrTag          0x06

[[nodiscard]] static int mp4_read_descr_len(CGolombBuffer& gb, int& len) {
	int descr_len{ 0 };
	int count{ 4 };
	while (count--) {
		const int c{ static_cast<int>(gb.BitRead(8)) }; --len;
		descr_len = (descr_len << 7) | (c & 0x7f);
		if (!(c & 0x80)) {
			break;
		}
	}

	return descr_len;
}

static void mp4_parse_es_descr(CGolombBuffer& gb, int& len, WORD& es_id) {
	es_id = gb.BitRead(16); len -= 2;
	const int flags{ static_cast<int>(gb.BitRead(8)) }; len -= 1;
	if (flags & 0x80) { // streamDependenceFlag
		gb.BitRead(16); len -= 2;
	}
	if (flags & 0x40) { // URL_Flag
		const int _len{ static_cast<int>(gb.BitRead(8)) }; len -= 1;
		gb.SkipBytes(_len); len -= _len;
	}
	if (flags & 0x20) { // OCRstreamFlag
		gb.BitRead(16); len -= 2;
	}
}

[[nodiscard]] static int mp4_read_descr(CGolombBuffer& gb, int& tag, int& len) {
	tag = gb.BitRead(8); --len;
	return mp4_read_descr_len(gb, len);
}

[[nodiscard]] static int parse_mp4_descr(CGolombBuffer& gb, int& len, const int target_tag);

[[nodiscard]] static int parse_mp4_descr_arr(CGolombBuffer& gb, int& len) {
	while (len > 0) {
		const int ret{ static_cast<int>(parse_mp4_descr(gb, len, 0)) };
		if (ret < 0)
			{ return ret; }
	}

	return 0;
}

[[nodiscard]] static int parse_MP4IODescrTag(CGolombBuffer& gb, int& len) {
	gb.SkipBytes(7); len -= 7;
	return parse_mp4_descr_arr(gb, len);
}

[[nodiscard]] static int parse_MP4ESDescrTag(CGolombBuffer& gb, int& len) {
	WORD es_id{ 0U };
	int ret{ 0 };
	mp4_parse_es_descr(gb, len, es_id);

	mp4_descr.active_es_id = es_id;

	if ((ret = parse_mp4_descr(gb, len, MP4DecConfigDescrTag)) < 0) {
		return ret;
	}
	if (len > 0) {
		ret = parse_mp4_descr(gb, len, MP4SLDescrTag);
	}

	return ret;
}

[[nodiscard]] static int parse_MP4DecConfigDescrTag(CGolombBuffer& gb, int& len) {
	std::vector<BYTE>& pData{ mp4_descr.dec_config_descr[mp4_descr.active_es_id] };
	pData.resize(len);
	gb.ReadBuffer(pData.data(), len);
	len = 0;

	return 0;
}

[[nodiscard]] static int parse_MP4SLDescrTag(CGolombBuffer& gb, int& len) {
	gb.SkipBytes(len);
	len = 0;

	return 0;
}

[[nodiscard]] static int parse_mp4_descr(CGolombBuffer& gb, int& len, const int target_tag) {
	int tag{ 0 };
	int tag_len{ static_cast<int>(mp4_read_descr(gb, tag, len)) };

	if ((len < 0) || (tag_len > len) || (tag_len <= 0)) {
		return -1;
	}

	if (target_tag && (target_tag != tag)) {
		return -1;
	}

	len -= tag_len;

	int ret{ 0 };
	switch (tag) {
		case MP4IODescrTag:
			ret = parse_MP4IODescrTag(gb, tag_len);
			break;
		case MP4ODescrTag:
			//ret = parse_MP4ODescrTag(gb, tag_len);
			break;
		case MP4ESDescrTag:
			ret = parse_MP4ESDescrTag(gb, tag_len);
			break;
		case MP4DecConfigDescrTag:
			ret = parse_MP4DecConfigDescrTag(gb, tag_len);
			break;
		case MP4SLDescrTag:
			ret = parse_MP4SLDescrTag(gb, tag_len);
			break;
	}

	return ret;
}

static int mp4_read_dec_config_descr(std::vector<BYTE>& dec_config_descr, CMpegSplitterFile::stream& s)
{
	CGolombBuffer gb(dec_config_descr.data(), dec_config_descr.size());

	const int object_type_id{ static_cast<int>(gb.BitRead(8)) };
	if ((object_type_id == 0x40) || (object_type_id == 0x66) || (object_type_id == 0x67) || (object_type_id == 0x68)) { // AAC codec
		gb.BitRead(8);  // stream type
		gb.BitRead(24); // buffer size db
		gb.BitRead(32); // max_rate
		gb.BitRead(32); // bit_rate

		int len{ static_cast<int>(gb.RemainingSize()) };
		int tag{ 0 };
		const int tag_len{ static_cast<int>(mp4_read_descr(gb, tag, len)) };
		if (len && tag_len && (tag_len <= len) && (tag == MP4DecSpecificDescrTag)) {
			const BYTE* const extra{ gb.GetBufferPos() };
			CMP4AudioDecoderConfig MP4AudioDecoderConfig;
			if (MP4AudioDecoderConfig.Parse(gb)) {
				s.codec = CMpegSplitterFile::stream_codec::AAC_RAW;

				CMediaType* const pmt{ &s.mt };

				pmt->majortype       = MEDIATYPE_Audio;
				pmt->subtype         = MEDIASUBTYPE_RAW_AAC1;
				pmt->formattype      = FORMAT_WaveFormatEx;

				WAVEFORMATEX* const wfe{ reinterpret_cast<WAVEFORMATEX*>(const_cast<void*>(static_cast<const void*>(DNew BYTE[sizeof(WAVEFORMATEX) + tag_len]))) };
				std::memset(wfe, 0, sizeof(WAVEFORMATEX));
				wfe->wFormatTag      = WAVE_FORMAT_RAW_AAC1;
				wfe->nChannels       = MP4AudioDecoderConfig.m_ChannelCount;
				wfe->nSamplesPerSec  = MP4AudioDecoderConfig.m_SamplingFrequency;
				wfe->nBlockAlign     = 1;
				wfe->nAvgBytesPerSec = 0;
				wfe->cbSize          = tag_len;
				std::memcpy(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>((wfe + 1)))), extra, tag_len);

				pmt->SetFormat(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(wfe))), sizeof(WAVEFORMATEX) + wfe->cbSize);

				delete [] wfe;

				return 0;
			}
		}
	}

	return -1;
}

void CMpegSplitterFile::ReadPMT(std::vector<BYTE>& pData, const WORD pid)
{
	mp4_descr.Clear();

	auto& pr{ m_programs[pid] };

	CGolombBuffer gb(pData.data(), pData.size());
	int len{ static_cast<int>(gb.GetSize()) };

	[[maybe_unused]] const BYTE reserved1{ static_cast<BYTE>(gb.BitRead(3)) };
	[[maybe_unused]] const WORD PCR_PID{ static_cast<WORD>(gb.BitRead(13)) };
	[[maybe_unused]] const BYTE reserved2{ static_cast<BYTE>(gb.BitRead(4)) };
	WORD program_info_length{ static_cast<WORD>(gb.BitRead(12)) };

	len -= (4 + program_info_length);
	if (len <= 0)
		{ return; }

	if (program_info_length) {
		const int end_pos{ static_cast<int>(gb.GetPos() + program_info_length) };
		while (program_info_length >= 2) {
			const int tag{ static_cast<int>(gb.BitRead(8)) };
			int len{ static_cast<int>(gb.BitRead(8)) };
			if (len > program_info_length - 2) {
				break;
			}
			program_info_length -= len + 2;

			if (tag == 0x1d) { // IOD descriptor
				gb.BitRead(8);
				gb.BitRead(8);
				len -= 2;

				parse_mp4_descr(gb, len, MP4IODescrTag);
			}

			gb.SkipBytes(len);
		}

		gb.Seek(end_pos);
	}

	while (len >= 5) {
		const PES_STREAM_TYPE stream_type{ static_cast<PES_STREAM_TYPE>(gb.BitRead(8)) };
		[[maybe_unused]] const BYTE nreserved1{ static_cast<BYTE>(gb.BitRead(3)) };
		const WORD pid{ static_cast<WORD>(gb.BitRead(13)) };
		[[maybe_unused]] const BYTE nreserved2{ static_cast<BYTE>(gb.BitRead(4)) };
		WORD ES_info_length{ static_cast<WORD>(gb.BitRead(12)) };

		len -= 5;
		if (ES_info_length > len) {
			break;
		}
		len -= ES_info_length;

		if ((stream_type != PES_STREAM_TYPE::INVALID) && !pr.streamFind(pid)) {
			program::stream s;
			s.pid  = pid;
			s.type = stream_type;

			pr.streams.push_back(s);
		}

		streamData& _streamData{ m_streamData[pid] };
		stream s_aac_mp4;

		while (ES_info_length >= 2) {
			const BYTE descriptor_tag{ static_cast<BYTE>(gb.BitRead(8)) };
			BYTE descriptor_length{ static_cast<BYTE>(gb.BitRead(8)) };
			ES_info_length -= 2;

			if (!descriptor_length) {
				continue;
			}
			if (descriptor_length > ES_info_length) {
				break;
			}
			ES_info_length -= descriptor_length;

			ISO_639_codes iso_639_codes{};
			teletextPages tlxPages;
			switch (descriptor_tag) {
				case 0x05: // registration descriptor
					{
						const DWORD codec_tag{ static_cast<DWORD>(gb.ReadDword()) }; descriptor_length -= 4;
						if (descriptor_length) {
							gb.SkipBytes(descriptor_length);
						}
						for (const auto& streamDesc : StreamDesc) {
							if (codec_tag == streamDesc.codec_tag) {
								_streamData.codec = streamDesc.codec;
								break;
							}
						}
					}
					break;
				case 0x0a: // ISO 639 language descriptor
					Descriptor_0A(gb, iso_639_codes.data());
					break;
				case 0x1E: // SL descriptor
				case 0x1F: // FMC descriptor
					{
						const WORD es_id{ static_cast<WORD>(gb.BitRead(16)) }; descriptor_length -= 2;
						if (descriptor_length) {
							gb.SkipBytes(descriptor_length);
						}
						if (es_id && !mp4_descr.dec_config_descr.empty()) {
							std::vector<BYTE>& dec_config_descr{ mp4_descr.dec_config_descr[es_id] };
							if (!dec_config_descr.empty()) {
								s_aac_mp4.pid = pid;
								if (!m_streams[stream_type::audio].Find(s_aac_mp4)) {
									if (mp4_read_dec_config_descr(dec_config_descr, s_aac_mp4) == 0) {
										_streamData.codec = stream_codec::AAC_RAW;
									}
								}
							}
						}
					}
					break;
				case 0x56: // Teletext descriptor
					Descriptor_56(gb, descriptor_length, iso_639_codes.data(), tlxPages);
					_streamData.codec = stream_codec::TELETEXT;
					break;
				case 0x59: // Subtitling descriptor
					Descriptor_59(gb, descriptor_length, iso_639_codes.data());
					_streamData.codec = stream_codec::DVB;
					break;
				case 0x7f: // DVB extension descriptor
					{
						const BYTE ext_desc_tag{ static_cast<BYTE>(gb.BitRead(8)) }; descriptor_length -= 1;
						switch (ext_desc_tag) {
							case 0x15:
								_streamData.codec = stream_codec::AC4;
								break;
							case 0x80:
								{
									const int channel_config_code{ static_cast<int>(gb.BitRead(8)) };
									descriptor_length -= 1;
									if ((channel_config_code >= 0) && (channel_config_code <= 0x8)) {
										std::vector<BYTE>& extradata{ _streamData.pmt.extraData };
										if (extradata.size() != sizeof(opus_default_extradata)) {
											extradata.assign(&opus_default_extradata[0], &opus_default_extradata[0] + sizeof(opus_default_extradata));

											const int channels{ static_cast<int>(channel_config_code ? channel_config_code : 2) };
											extradata[9]  = channels;
											extradata[18] = channel_config_code ? (channels > 2) : 255;
											extradata[19] = opus_stream_cnt[channel_config_code];
											extradata[20] = opus_coupled_stream_cnt[channel_config_code];
											std::memcpy(&extradata[21], opus_channel_map[channels - 1].data(), channels);

											_streamData.codec = stream_codec::OPUS;
										}
									}
								}
								break;
						}
						if (descriptor_length) {
							gb.SkipBytes(descriptor_length);
						}
					}
					break;
				case 0xfd: // Data Component descriptor
					{
						const SHORT data_component_id{ static_cast<SHORT>(gb.ReadShort()) }; descriptor_length -= 2;
						if (descriptor_length) {
							gb.SkipBytes(descriptor_length);
						}
						if (data_component_id == 0x0008) {
							// ARIB Subtitle
							_streamData.codec = stream_codec::ARIB;
						}
					}
					break;
				default:
					gb.SkipBytes(descriptor_length);
					break;
			}

			if (iso_639_codes[0]) {
				::strcpy_s(_streamData.pmt.iso_639_codes.data(), _streamData.pmt.iso_639_codes.size(), iso_639_codes.data());
			}
			if (!tlxPages.empty()) {
				_streamData.pmt.tlxPages = tlxPages;
			}
		}

		if (ES_info_length) {
			gb.SkipBytes(ES_info_length);
		}

		if (s_aac_mp4.codec == stream_codec::AAC_RAW) {
			if (_streamData.pmt.iso_639_codes[0]) {
				::strcpy_s(s_aac_mp4.iso_639_codes.data(), s_aac_mp4.iso_639_codes.size(), _streamData.pmt.iso_639_codes.data());
			}
			m_streams[stream_type::audio].Insert(s_aac_mp4);
		}

		if (m_ForcedSub) {
			if ((stream_type == PRESENTATION_GRAPHICS_STREAM)
					|| (_streamData.codec == stream_codec::DVB)
					|| (_streamData.codec == stream_codec::TELETEXT)) {
				stream s;
				s.pid = pid;

				if (!m_streams[stream_type::subpic].Find(s)) {
					s.codec = _streamData.codec;
					if (_streamData.pmt.iso_639_codes[0]) {
						::strcpy_s(s.iso_639_codes.data(), s.iso_639_codes.size(), _streamData.pmt.iso_639_codes.data());
					}

					if (stream_type == PRESENTATION_GRAPHICS_STREAM) {
						hdmvsubhdr hdr;
						if (Read(hdr, &s.mt, _streamData.pmt.iso_639_codes.data())) {
							m_streams[stream_type::subpic].Insert(s);
							s.codec = _streamData.codec = stream_codec::PGS;
						}
					} else if (_streamData.codec == stream_codec::DVB) {
						dvbsubhdr hdr;
						if (Read(hdr, 0, &s.mt, _streamData.pmt.iso_639_codes.data(), false)) {
							m_streams[stream_type::subpic].Insert(s);
						}
					} else if (_streamData.codec == stream_codec::TELETEXT) {
						BOOL bAdded{ static_cast<BOOL>(FALSE) };
						teletextsubhdr hdr;
						if (!_streamData.pmt.tlxPages.empty()) {
							for (auto& tlxPage : _streamData.pmt.tlxPages) {
								if (tlxPage.bSubtitle && (tlxPage.page != 0x100)) {
									s.tlxPage = tlxPage.page;
									::strcpy_s(s.iso_639_codes.data(), s.iso_639_codes.size(), tlxPage.iso_639_codes.data());
									FreeMediaType(s.mt);
									s.mt.InitMediaType();

									Read(hdr, 0, &s.mt, _streamData.pmt.iso_639_codes.data(), false);
									m_streams[stream_type::subpic].Insert(s);

									bAdded = TRUE;
								}
							}
						}
						if (!bAdded) {
							Read(hdr, 0, &s.mt, _streamData.pmt.iso_639_codes.data(), false);
							m_streams[stream_type::subpic].Insert(s);
						}
					}
				}
			}
		}
	}

	mp4_descr.Clear();
}

[[nodiscard]] CString ConvertDVBString(const BYTE* const pBuffer, const int nLength){
	const BYTE* buffer{ pBuffer };
	int remaining{ nLength };
	static const std::array<UINT16, 0x20> codepages{
		28591, // 00 - ISO 8859-1 Latin I
		28595, // 01 - ISO 8859-5 Cyrillic
		28596, // 02 - ISO 8859-6 Arabic
		28597, // 03 - ISO 8859-7 Greek
		28598, // 04 - ISO 8859-8 Hebrew
		28599, // 05 - ISO 8859-9 Latin 5
		28591, // 06 - ??? - ISO/IEC 8859-10 - Latin alphabet No. 6
		28591, // 07 - ??? - ISO/IEC 8859-11 - Latin/Thai (draft only)
		28591, // 08 - reserved
		28603, // 09 - ISO 8859-13 - Estonian
		28591, // 0a - ??? - ISO/IEC 8859-14 - Latin alphabet No. 8 (Celtic)
		28605, // 0b - ISO 8859-15 Latin 9
		28591, // 0c - reserved
		28591, // 0d - reserved
		28591, // 0e - reserved
		28591, // 0f - reserved
		0,     // 10 - See codepages10 array
		28591, // 11 - ??? - ISO/IEC 10646 - Basic Multilingual Plane (BMP)
		28591, // 12 - ??? - KSX1001-2004 - Korean Character Set
		20936, // 13 - Chinese Simplified (GB2312-80)
		950,   // 14 - Chinese Traditional (Big5)
		65001, // 15 - ??? - UTF-8 encoding of ISO/IEC 10646 - Basic Multilingual Plane (BMP)
		28591, // 16 - reserved
		28591, // 17 - reserved
		28591, // 18 - reserved
		28591, // 19 - reserved
		28591, // 1a - reserved
		28591, // 1b - reserved
		28591, // 1c - reserved
		28591, // 1d - reserved
		28591, // 1e - reserved
		28591  // 1f - TODO!
	};

	static const std::array<UINT16, 0x10> codepages10{
		28591, // 00 - reserved
		28591, // 01 - ISO 8859-1 Western European
		28592, // 02 - ISO 8859-2 Central European
		28593, // 03 - ISO 8859-3 Latin 3
		28594, // 04 - ISO 8859-4 Baltic
		28595, // 05 - ISO 8859-5 Cyrillic
		28596, // 06 - ISO 8859-6 Arabic
		28597, // 07 - ISO 8859-7 Greek
		28598, // 08 - ISO 8859-8 Hebrew
		28599, // 09 - ISO 8859-9 Turkish
		28591, // 0a - ??? - ISO/IEC 8859-10
		28591, // 0b - ??? - ISO/IEC 8859-11
		28591, // 0c - ??? - ISO/IEC 8859-12
		28603, // 0d - ISO 8859-13 Estonian
		28591, // 0e - ??? - ISO/IEC 8859-14
		28605, // 0f - ISO 8859-15 Latin 9

		// 0x10 to 0xFF - reserved for future use
	};

	CString strResult;
	if (remaining > 0) {
		UINT cp{ static_cast<UINT>(CP_ACP) };

		if (buffer[0] == 0x10) {
			++buffer;
			--remaining;
			if (buffer[0] == 0x00) {
				cp = codepages10[buffer[1]];
			} else { // if (buffer[0] > 0x00)
				// reserved for future use, use default codepage
				cp = codepages[0];
			}
			buffer += 2;
			remaining -= 2;
		} else if (buffer[0] < 0x20) {
			cp = codepages[buffer[0]];
			++buffer;
			--remaining;
		} else { // No code page indication, use the default
			cp = codepages[0];
		}

		const int nDestSize{ static_cast<int>(::MultiByteToWideChar(cp, MB_PRECOMPOSED, reinterpret_cast<LPCSTR>(const_cast<void*>(static_cast<const void*>(buffer))), remaining, nullptr, 0)) };
		if (nDestSize > 0) {
			::MultiByteToWideChar(cp, MB_PRECOMPOSED, reinterpret_cast<LPCSTR>(const_cast<void*>(static_cast<const void*>(buffer))), remaining, strResult.GetBuffer(remaining), nDestSize);
			strResult.ReleaseBuffer(nDestSize);
		}
	}

	return strResult;
}

void CMpegSplitterFile::ReadSDT(std::vector<BYTE>& pData)
{
	if (pData.size() < 3U) {
		return;
	}

	CGolombBuffer gb(pData.data(), pData.size());

	gb.BitRead(16); // original_network_id
	gb.BitRead(8);  // reserved_future_use

	while (gb.RemainingSize() >= 5) {
		const WORD program_number{ static_cast<WORD>(gb.BitRead(16)) };
		gb.BitRead(6); // reserved_future_use
		gb.BitRead(1); // EIT_schedule_flag
		gb.BitRead(1); // EIT_present_following_flag
		gb.BitRead(3); // running_status
		gb.BitRead(1); // free_CA_mode
		int descriptors_size{ static_cast<int>(gb.BitRead(12)) };

		while (descriptors_size >= 2) {
			const BYTE descriptor_tag{ static_cast<BYTE>(gb.ReadByte()) };
			BYTE descriptor_len{ static_cast<BYTE>(gb.ReadByte()) };
			descriptors_size -= 2;
			if (descriptor_len > descriptors_size) {
				return;
			}
			descriptors_size -= descriptor_len;

			switch (descriptor_tag) {
				case MPEG2_DESCRIPTOR::DT_SERVICE: {
						gb.ReadByte(); // service_type
						const BYTE service_provider_name_length{ static_cast<BYTE>(gb.ReadByte()) };
						--descriptor_len;
						if (service_provider_name_length >= descriptor_len) {
							return;
						}
						gb.SkipBytes(service_provider_name_length);
						descriptor_len -= service_provider_name_length;

						const BYTE service_name_length{ static_cast<BYTE>(gb.ReadByte()) };
						--descriptor_len;
						if (service_name_length > descriptor_len) {
							return;
						}

						std::array<BYTE, 256U> pBuffer{};
						gb.ReadBuffer(pBuffer.data(), service_name_length);
						const CString service_name{ ConvertDVBString(pBuffer.data(), service_name_length) };

						if (!service_name.IsEmpty()) {
							if (auto p{ m_programs.FindProgram(program_number) }) {
								p->name = service_name;
							}
						}
					}
					break;
				default:
					gb.SkipBytes(descriptor_len);
			}
		}
	}
}

// ATSC - service location
static void Descriptor_A1(CGolombBuffer& gb, const int descriptor_length, std::map<WORD, CMpegSplitterFile::ISO_639_codes>& ISO_639_codes)
{
	[[maybe_unused]] const BYTE reserved{ static_cast<BYTE>(gb.BitRead(3)) };
	[[maybe_unused]] const WORD PCR_PID{ static_cast<WORD>(gb.BitRead(13)) };
	const BYTE number_elements{ static_cast<BYTE>(gb.BitRead(8)) };

	int remaining{ descriptor_length - 3 };

	for (BYTE cnt{ 0U }; (cnt < number_elements) && (remaining >= 6); ++cnt) {
		gb.BitRead(8);                   // stream_type
		gb.BitRead(3);                   // reserved

		const WORD pid{ static_cast<WORD>(gb.BitRead(13)) }; // elementary_PID
		const std::array<char, 4U> ch{};
		gb.ReadBuffer(reinterpret_cast<BYTE *>(const_cast<void*>(static_cast<const void*>(ch.data()))), 3);    // ISO 639 language code
		if (ch[0] && std::strncmp(ch.data(), und.data(), 3)) {
			::strcpy_s(ISO_639_codes[pid].data(), ISO_639_codes[pid].size(), ch.data());
		}

		remaining -= 6;
	}

	if (remaining > 0) {
		gb.SkipBytes(remaining);
	}
}

void CMpegSplitterFile::ReadVCT(std::vector<BYTE>& pData, const BYTE table_id)
{
	CGolombBuffer gb(pData.data(), pData.size());

	gb.BitRead(8); // protocol_version
	const BYTE num_channels_in_section{ static_cast<BYTE>(gb.BitRead(8)) };
	for (BYTE cnt{ 0U }; cnt < num_channels_in_section; ++cnt) {
		// name stored in UTF16BE encoding
		const int nLength{ static_cast<int>(table_id == 0xDA ? 8 : 7) };
		CString short_name;
		gb.ReadBuffer(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(short_name.GetBufferSetLength(nLength)))), nLength * 2);
		for (int i{ 0 }, j{ short_name.GetLength() }; i < j; ++i) {
			short_name.SetAt(i, (short_name[i] << 8) | (short_name[i] >> 8));
		}

		gb.BitRead(4);  // reserved
		gb.BitRead(10); // major_channel_number
		gb.BitRead(10); // minor_channel_number

		if (table_id == 0xDA) {
			gb.BitRead(6);  // modulation_mode
			gb.BitRead(32); // carrier_frequency
			gb.BitRead(32); // carrier_symbol_rate
			gb.BitRead(2);  // polarization
			gb.BitRead(8);  // FEC_Inner
		} else {
			gb.BitRead(8);  // modulation_mode
			gb.BitRead(32); // carrier_frequency
		}

		gb.BitRead(16); // channel_TSID

		const WORD program_number{ static_cast<WORD>(gb.BitRead(16)) };
		if ((program_number > 0) && (program_number < 0x2000)) {
			if (auto p{ m_programs.FindProgram(program_number) }) {
				p->name = short_name;
			}
		}

		gb.BitRead(2); // ETM_location
		gb.BitRead(1); // reserved/access_controlled
		gb.BitRead(1); // hidden

		gb.BitRead(2); // path_select + out_of_band/reserved

		gb.BitRead(1); // hide_guide
		gb.BitRead(3); // reserved
		gb.BitRead(6); // service_type

		gb.BitRead(16); // source_id

		if (table_id == 0xDA) {
			gb.BitRead(8); // feed_id
		}

		gb.BitRead(6); // reserved
		int descriptors_size{ static_cast<int>(gb.BitRead(10)) };
		if (descriptors_size) {
			while (descriptors_size > 0) {
				const BYTE descriptor_tag{ static_cast<BYTE>(gb.BitRead(8)) };
				const BYTE descriptor_length{ static_cast<BYTE>(gb.BitRead(8)) };
				descriptors_size         -= (2 + descriptor_length);
				if (descriptors_size < 0) {
					break;
				}

				std::map<WORD, ISO_639_codes> iso_639_codes;

				switch (descriptor_tag) {
					case 0xA1: // ATSC - service location
						Descriptor_A1(gb, descriptor_length, iso_639_codes);
						break;
					default:
						gb.SkipBytes(descriptor_length);
						break;
				}

				for (const auto [pid, codes] : iso_639_codes) {
					if (!m_streamData[pid].pmt.iso_639_codes[0]) {
						::strcpy_s(m_streamData[pid].pmt.iso_639_codes.data(), m_streamData[pid].pmt.iso_639_codes.size(), codes.data());
					}
				}
			}
		}
	}
}

const CMpegSplitterFile::program* CMpegSplitterFile::FindProgram(const WORD pid, int* const pStream/* = nullptr*/, const CHdmvClipInfo::Stream** const ppClipInfo/* = nullptr*/) const
{
	if (pStream) {
		*pStream = -1;
	}
	if (ppClipInfo) {
		*ppClipInfo = nullptr;
	}

	if (m_type == MPEG_TYPES::mpeg_ts) {
		if (ppClipInfo) {
			*ppClipInfo = m_ClipInfo.FindStream(pid);
		}

		for (const auto& programs : m_programs) {
			const auto p{ &programs.second };
			if (p->streamFind(pid, pStream)) {
				return p;
			}
		}
	}

	return nullptr;
}

[[nodiscard]] bool CMpegSplitterFile::GetStreamType(const WORD pid, PES_STREAM_TYPE& stream_type) const {
	if (ISVALIDPID(pid)) {
		if (m_type == MPEG_TYPES::mpeg_ts) {
			int nStream;
			const CHdmvClipInfo::Stream *pClipInfo;
			const program* const pProgram{ FindProgram(pid, &nStream, &pClipInfo) };
			if (pClipInfo) {
				stream_type = pClipInfo->m_Type;
			} else if (pProgram) {
				stream_type = pProgram->streams[nStream].type;
			}

			if (stream_type != INVALID) {
				return true;
			}
		} else if (m_type == MPEG_TYPES::mpeg_ps) {
			if ((pid < std::size(m_psm)) && (m_psm[pid] != INVALID)) {
				stream_type = m_psm[pid];
				return true;
			}
		}
	}

	return false;
}

void CMpegSplitterFile::UpdatePSM() {
	[[maybe_unused]] const WORD psm_length{ static_cast<WORD>(BitRead(16)) };
	BitRead(8);
	BitRead(8);
	const WORD ps_info_length{ static_cast<WORD>(BitRead(16)) };
	Skip(ps_info_length);

	WORD es_map_length{ static_cast<WORD>(BitRead(16)) };
	if (es_map_length <= std::size(m_psm) * 4) {
		while (es_map_length > 4) {
			const BYTE type{ static_cast<BYTE>(BitRead(8)) };
			const BYTE es_id{ static_cast<BYTE>(BitRead(8)) };
			const WORD es_info_length{ static_cast<WORD>(BitRead(16)) };

			m_psm[es_id]		= static_cast<PES_STREAM_TYPE>(type);

			es_map_length		-= 4 + es_info_length;

			Skip(es_info_length);
		}

		BitRead(32);
	}
}

[[nodiscard]] static UINT64 ReadPTS(CBaseSplitterFile* const pFile){
#define MARKER(f) if (f->BitRead(1) != 1) { DEBUG_ASSERT(FALSE); };

	UINT64 pts{ static_cast<UINT64>(pFile->BitRead(3) << 30) };
	MARKER(pFile) // 32..30
	pts |= pFile->BitRead(15) << 15;
	MARKER(pFile) // 29..15
	pts |= pFile->BitRead(15);
	MARKER(pFile) // 14..0

#undef MARKER

	return pts;
}

#define MARKER if (BitRead(1) != 1) { DEBUG_ASSERT(FALSE); /*return false;*/} // TODO
bool CMpegSplitterFile::ReadPS(pshdr& h)
{
	std::memset(&h, 0, sizeof(h));

	const BYTE b{ static_cast<BYTE>(BitRead(8, true)) };

	if ((b & 0xf1) == 0x21) {
		h.type = mpeg1;

		EXECUTE_ASSERT(BitRead(4) == 2);

		h.scr = ReadPTS(this);
		MARKER;
		h.bitrate = BitRead(22);
		MARKER;
	} else if ((b & 0xc4) == 0x44) {
		h.type = mpeg2;

		EXECUTE_ASSERT(BitRead(2) == 1);

		h.scr = ReadPTS(this);
		h.scr = (h.scr * 300 + BitRead(9)) * 10 / 27;
		MARKER;
		h.bitrate = BitRead(22);
		MARKER;
		MARKER;
		BitRead(5); // reserved
		const UINT64 stuffing{ static_cast<UINT64>(BitRead(3)) };
		Skip(stuffing);
		/*
		while (stuffing-- > 0) {
			EXECUTE_ASSERT(BitRead(8) == 0xff);
		}
		*/
	} else {
		return false;
	}

	h.bitrate *= 400;

	return true;
}

bool CMpegSplitterFile::ReadPSS(pssyshdr& h)
{
	std::memset(&h, 0, sizeof(h));

	WORD len{ static_cast<WORD>(BitRead(16)) };
	MARKER;
	h.rate_bound = static_cast<DWORD>(BitRead(22));
	MARKER;
	h.audio_bound = static_cast<BYTE>(BitRead(6));
	h.fixed_rate = !!BitRead(1);
	h.csps = !!BitRead(1);
	h.sys_audio_loc_flag = !!BitRead(1);
	h.sys_video_loc_flag = !!BitRead(1);
	MARKER;
	h.video_bound = static_cast<BYTE>(BitRead(5));

	EXECUTE_ASSERT((BitRead(8) & 0x7f) == 0x7f); // reserved (should be 0xff, but not in reality)

	for (len -= 6; len > 3; len -= 3) { // TODO: also store these, somewhere, if needed
		[[maybe_unused]] const UINT64 stream_id{ static_cast<UINT64>(BitRead(8)) };
		EXECUTE_ASSERT(BitRead(2) == 3);
		[[maybe_unused]] const UINT64 p_std_buff_size_bound{ static_cast<UINT64>((BitRead(1) ? 1024 : 128) * BitRead(13)) };
	}

	return true;
}

#define PTS(pts) (llMulDiv(pts, 10000, 90, 0) + m_rtPTSOffset)
bool CMpegSplitterFile::ReadPES(peshdr& h, const BYTE code, const WORD pid)
{
	std::memset(&h, 0, sizeof(h));

	if (!(((code >= 0xbd) && (code < 0xf0)) || ((code >= 0xfa) && (code <= 0xfe)))) { // 0xfd => blu-ray (.m2ts)
		PES_STREAM_TYPE pes_stream_type{ INVALID };
		if (pid) {
			GetStreamType(pid, pes_stream_type);
		}

		if (pes_stream_type == INVALID) {
			return false;
		}
	}

	h.len = static_cast<WORD>(BitRead(16));

	if ((code == 0xbe) || (code == 0xbf)) {
		// padding
		// private stream 2
		return true;
	}

	// mpeg1 stuffing (ff ff .. , max 16x)
	for (int i{ 0 }; (i < 16) && (BitRead(8, true) == 0xff); ++i) {
		BitRead(8);
		if (h.len) {
			--h.len;
		}
	}

	h.type = static_cast<BYTE>(BitRead(2, true)) == mpeg2 ? mpeg2 : mpeg1;

	if (h.type == mpeg1) {
		BYTE b{ static_cast<BYTE>(BitRead(2)) };

		if (b == 1) {
			h.std_buff_size = (BitRead(1) ? 1024 : 128) * BitRead(13);
			if (h.len) {
				h.len -= 2;
			}
			b = static_cast<BYTE>(BitRead(2));
		}

		if (b == 0) {
			h.fpts = static_cast<BYTE>(BitRead(1));
			h.fdts = static_cast<BYTE>(BitRead(1));
		}
	} else {
		EXECUTE_ASSERT(BitRead(2) == mpeg2);
		h.scrambling = static_cast<BYTE>(BitRead(2));
		h.priority = static_cast<BYTE>(BitRead(1));
		h.alignment = static_cast<BYTE>(BitRead(1));
		h.copyright = static_cast<BYTE>(BitRead(1));
		h.original = static_cast<BYTE>(BitRead(1));
		h.fpts = static_cast<BYTE>(BitRead(1));
		h.fdts = static_cast<BYTE>(BitRead(1));
		h.escr = static_cast<BYTE>(BitRead(1));
		h.esrate = static_cast<BYTE>(BitRead(1));
		h.dsmtrickmode = static_cast<BYTE>(BitRead(1));
		h.morecopyright = static_cast<BYTE>(BitRead(1));
		h.crc = static_cast<BYTE>(BitRead(1));
		h.extension = static_cast<BYTE>(BitRead(1));
		h.hdrlen = static_cast<BYTE>(BitRead(8));
	}

	if (h.fpts) {
		if (h.type == mpeg2) {
			if (h.fdts != (static_cast<BYTE>(BitRead(4)) & 0x01)) { DEBUG_ASSERT(FALSE); /*goto error;*/} // TODO
		}

		h.pts = PTS(ReadPTS(this));
	}

	if (h.fdts) {
		if (BitRead(4) != 0x01) { DEBUG_ASSERT(FALSE); /*goto error;*/} // TODO

		h.dts = PTS(ReadPTS(this));
	}

	if (h.type == mpeg1) {
		if (!h.fpts && !h.fdts && (BitRead(4) != 0xf)) { DEBUG_ASSERT(FALSE); /* goto error;*/} // TODO

		if (h.len) {
			--h.len;
			if (h.fpts) {
				h.len -= 4;
			}
			if (h.fdts) {
				h.len -= 5;
			}
		}
	}

	if (h.type == mpeg2) {
		if (h.len) {
			h.len -= 3 + h.hdrlen;
		}

		int left{ static_cast<int>(h.hdrlen) };
		if (h.fpts) {
			left -= 5;
		}
		if (h.fdts) {
			left -= 5;
		}

		if (h.extension) { /* PES extension */
			BYTE pes_ext{ static_cast<BYTE>(BitRead(8)) };
			--left;
			BYTE skip{ static_cast<BYTE>((pes_ext >> 4) & 0xb) };
			skip += skip & 0x9;
			if (pes_ext & 0x40 || (skip > left)) {
				DLog(L"peshdr read - pes_ext %X is invalid", pes_ext);
				pes_ext = skip = 0;
			}
			Skip(skip);
			left -= skip;
			if (pes_ext & 0x01) { /* PES extension 2 */
				const BYTE ext2_len{ static_cast<BYTE>(BitRead(8)) };
				--left;
				if ((ext2_len & 0x7f) > 0) {
					const BYTE id_ext{ static_cast<BYTE>(BitRead(8)) };
					if ((id_ext & 0x80) == 0) {
						h.id_ext = id_ext;
					}
					--left;
				}
			}
		}

		if (left < 0) {
			goto error;
		}

		Skip(left);

		/*
		if (h.scrambling) {
			goto error;
		}
		*/
	}

	return true;

error:
	std::memset(&h, 0, sizeof(h));
	return false;
}

bool CMpegSplitterFile::ReadPVA(pvahdr& h, const bool fSync)
{
	std::memset(&h, 0, sizeof(h));

	BitByteAlign();

	if (fSync) {
		for (int i{ 0 }; i < 65536; ++i) {
			if ((BitRead(64, true) & 0xfffffc00ffe00000i64) == 0x4156000055000000i64) {
				break;
			}
			BitRead(8);
		}
	}

	if ((BitRead(64, true) & 0xfffffc00ffe00000i64) != 0x4156000055000000i64) {
		return false;
	}

	h.hdrpos = GetPos();

	h.sync = static_cast<WORD>(BitRead(16));
	h.streamid = static_cast<BYTE>(BitRead(8));
	h.counter = static_cast<BYTE>(BitRead(8));
	h.res1 = static_cast<BYTE>(BitRead(8));
	h.res2 = BitRead(3);
	h.fpts = BitRead(1);
	h.postbytes = BitRead(2);
	h.prebytes = BitRead(2);
	h.length = static_cast<WORD>(BitRead(16));

	if (h.length > 6136) {
		return false;
	}

	const __int64 pos{ static_cast<__int64>(GetPos()) };

	if ((h.streamid == 1) && h.fpts) {
		h.pts = PTS(BitRead(32));
	} else if ((h.streamid == 2) && (h.fpts || ((BitRead(32, true) & 0xffffffe0) == 0x000001c0))) {
		BYTE b;
		if (!NextMpegStartCode(b, 4)) {
			return false;
		}
		peshdr h2;
		if (!ReadPES(h2, b)) {
			return false;
		}
		// Maybe bug, code before: if (h.fpts = h2.fpts) h.pts = h2.pts;
		h.fpts = h2.fpts;
		if (h.fpts) {
			h.pts = h2.pts;
		}
	}

	BitRead(8 * h.prebytes);

	h.length -= static_cast<WORD>((GetPos() - pos));

	return true;
}

bool CMpegSplitterFile::ReadTR(trhdr& h, const bool fSync)
{
	std::memset(&h, 0, sizeof(h));

	BitByteAlign();

	if (m_tslen == 0) {
		const __int64 pos{ static_cast<__int64>(GetPos()) };
		int count{ 0 };

		for (int i{ 0 }; i < 192; ++i) {
			if (BitRead(8, true) == 0x47) {
				const __int64 pos{ static_cast<__int64>(GetPos()) };
				Seek(pos + 188);
				if (BitRead(8, true) == 0x47) {
					if (m_tslen != 188) {
						count = 0;
					}
					m_tslen = 188;    // TS stream
					if (count > 1) {
						break;
					}
					++count;
				} else {
					Seek(pos + 192);
					if (BitRead(8, true) == 0x47) {
						if (m_tslen != 192) {
							count = 0;
						}
						m_tslen = 192;    // M2TS stream
						if (count > 1) {
							break;
						}
						++count;
					}
				}
			} else {
				BitRead(8);
			}
		}

		Seek(pos);

		if (m_tslen == 0) {
			return false;
		}
	}

	if (fSync) {
		for (int i{ 0 }; i < m_tslen; ++i) {
			if (BitRead(8, true) == 0x47) {
				if (i == 0) {
					break;
				}

				const auto save_pos{ GetPos() };
				Seek(save_pos + m_tslen);
				if (BitRead(8, true) == 0x47) {
					Seek(save_pos);
					break;
				}

				Seek(save_pos);
			}

			Skip(1);

			if (i == m_tslen - 1) {
				return false;
			}
		}
	}

	if (BitRead(8, true) != 0x47) {
		return false;
	}

	h.hdrpos = GetPos();

	h.next = GetPos() + m_tslen;

	h.sync = static_cast<BYTE>(BitRead(8));
	h.error = BitRead(1);
	h.payloadstart = BitRead(1);
	h.transportpriority = BitRead(1);
	h.pid = BitRead(13);
	h.scrambling = BitRead(2);
	h.adapfield = BitRead(1);
	h.payload = BitRead(1);
	h.counter = BitRead(4);

	h.bytes = 188 - 4;

	if (h.adapfield) {
		h.length = static_cast<BYTE>(BitRead(8));

		if (h.length > 0) {
			h.discontinuity = BitRead(1);
			h.randomaccess = BitRead(1);
			h.priority = BitRead(1);
			h.fPCR = BitRead(1);
			h.OPCR = BitRead(1);
			h.splicingpoint = BitRead(1);
			h.privatedata = BitRead(1);
			h.extension = BitRead(1);

			int i{ 1 };

			if (h.fPCR && (h.length > 6)) {
				h.PCR = BitRead(33);
				BitRead(6);
				const UINT64 PCRExt{ static_cast<UINT64>(BitRead(9)) };
				h.PCR = (h.PCR * 300 + PCRExt) * 10 / 27;
				i += 6;
			}

			h.length = static_cast<BYTE>(std::min(static_cast<int>(h.length), h.bytes-1));
			for (; i < h.length; ++i) {
				BitRead(8);
			}
		}

		h.bytes -= h.length + 1;

		if (h.bytes < 0) {
			ASSERT(0);
			return false;
		}
	}

	return true;
}
