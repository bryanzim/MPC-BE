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
#include <cstddef>

#include "DSUtil/DSUtil.h"
#include "DSUtil/GolombBuffer.h"

#include "IfoFile.h"

#define IFO_HEADER_SIZE			12
#define VIDEO_TS_HEADER			"DVDVIDEO-VMG"
#define VTS_HEADER				"DVDVIDEO-VTS"
#define ATS_HEADER				"DVDAUDIO-ATS"

#define PCM_STREAM_ID 0xa0
#define MLP_STREAM_ID 0xa1


[[nodiscard]] static short GetFrames( const BYTE val) {
	const int byte0_high{ static_cast<int>(val >> 4) };
	const int byte0_low{ static_cast<int>(val & 0x0F) };
	if (byte0_high > 11) {
		return static_cast<short>((((byte0_high - 12) * 10) + byte0_low));
	}
	if ((byte0_high <= 3) || (byte0_high >= 8)) {
		return 0;
	}
	return static_cast<short>((((byte0_high - 4) * 10) + byte0_low));
}

[[nodiscard]] constexpr int BCD2Dec(const int BCD) {
	return (BCD / 0x10) * 10 + (BCD % 0x10);
}

[[nodiscard]] static REFERENCE_TIME FormatTime(BYTE * const bytes) {
	const short frames{ static_cast<short>(GetFrames(bytes[3])) };
	const int fpsMask{ static_cast<int>(bytes[3] >> 6) };
	const double fps{ static_cast<double>(fpsMask == 0x01 ? 25 : fpsMask == 0x03 ? (30 / 1.001): 0) };
	const int hours{ static_cast<int>(BCD2Dec(bytes[0])) };
	const int minutes{ static_cast<int>(BCD2Dec(bytes[1])) };
	const int seconds{ static_cast<int>(BCD2Dec(bytes[2])) };
	int mmseconds{ 0 };
	if (fps != 0){
		mmseconds = static_cast<int>((1000 * frames / fps));
	}

	return static_cast<REFERENCE_TIME>(10000i64 * (((hours*60 + minutes)*60 + seconds)*1000 + mmseconds));
}

static const std::array<fraction_t, 4U> IFO_Aspect{{
	{4,  3},
	{0,  0},
	{0,  0},
	{16, 9}
}};

struct stream_t {
	BYTE format;
	BYTE snum;
	std::array<char, 3U> lang;
};

struct cell_info_t {
	REFERENCE_TIME duration;
	UINT32 first_sector;
	UINT32 last_sector;
	int VOB_id;
	int Cell_id;
};

struct pgc_t {
	REFERENCE_TIME duration;
	std::array<stream_t, 8U> audios{};
	std::array<stream_t, 32U> subtitles{};
	std::vector<cell_info_t> chapters;

	explicit pgc_t() {
		duration = 0;
		std::memset(audios.data(), 0, sizeof(audios));
		std::memset(subtitles.data(), 0, sizeof(subtitles));
	}
};


//
// CIfoFile
//

CIfoFile::CIfoFile() = default;

bool CIfoFile::OpenIFO(const LPCWSTR fn, const ULONG nProgNum /*= 0*/)
{
	m_ifoFilename.SetString(fn);

	if (m_ifoFilename.Right(6).MakeUpper() != L"_0.IFO") {
		return false;
	}
	if (!m_ifoFile.Open(m_ifoFilename, CFile::modeRead | CFile::typeBinary | CFile::shareDenyNone)) {
		return false;
	}

	m_bAOB = false;
	m_pStream_Lang.clear();
	m_pChapters.clear();
	m_rtDuration = 0;
	m_Aspect = std::remove_reference_t<decltype(m_Aspect)>{};

	std::array<char, IFO_HEADER_SIZE + 1> hdr{};
	m_ifoFile.Read(hdr.data(), IFO_HEADER_SIZE);

	// DVD-Video
	if (std::strcmp(hdr.data(), VTS_HEADER) == 0) {
		// http://dvdnav.mplayerhq.hu/dvdinfo/index.html
		// http://dvd.sourceforge.net/dvdinfo/index.html

		std::array<BYTE, 8U> buf{};

		std::vector<pgc_t> programs;
		programs.emplace_back();

		// Video Attributes (0x0200)
		m_ifoFile.Seek(0x200, CFile::begin);
		m_ifoFile.Read(buf.data(), 2);
		const BYTE aspect{ static_cast<BYTE>((buf[0] & 0xC) >> 2) }; // Aspect ratio
		m_Aspect = IFO_Aspect[aspect];

		int nb_audstreams{ static_cast<int>(ReadWord()) };
		if (nb_audstreams > 8) { nb_audstreams = 8; }
		// Audio Attributes (0x0204)
		for (int i{ 0 }; i < nb_audstreams; ++i) {
			m_ifoFile.Read(buf.data(), 8);

			const BYTE Coding_mode{ static_cast<BYTE>(buf[0] >> 5) };
			switch (Coding_mode) {
				case 0: programs[0].audios[i].format = 0x80; break;
				case 4: programs[0].audios[i].format = 0xA0; break;
				case 6: programs[0].audios[i].format = 0x88; break;
			}

			if (programs[0].audios[i].format) {
				programs[0].audios[i].lang[0] = buf[2];
				programs[0].audios[i].lang[1] = buf[3];
			}
		}

		m_ifoFile.Seek(0x254, CFile::begin);
		int nb_substreams{ static_cast<int>(ReadWord()) };
		if (nb_substreams > 32) { nb_substreams = 32; }
		// Subpicture Attributes (0x0256)
		for (int i{ 0 }; i < nb_substreams; ++i) {
			m_ifoFile.Read(buf.data(), 6);

			programs[0].subtitles[i].format = 0x20;
			programs[0].subtitles[i].lang[0] = buf[2];
			programs[0].subtitles[i].lang[1] = buf[3];
		}

		// VTS_C_ADT (0x00E0)
		m_ifoFile.Seek(0xE0, CFile::begin);
		const DWORD posCADT{ static_cast<DWORD>(ReadDword() * 2048) };
		m_ifoFile.Seek(posCADT, CFile::begin);
		int nb_cells{ static_cast<int>(ReadWord()) }; // sometimes it is less than the actual value.
		ReadWord();
		nb_cells = (ReadDword() - 7) / 12; // actual number of cells
		m_ifoFile.Seek(posCADT + 8, CFile::begin);
		for (int i{ 0 }; i < nb_cells; ++i) {
			auto& cell_info{ programs[0].chapters.emplace_back() };

			cell_info.VOB_id = ReadWord();
			cell_info.Cell_id = ReadByte();
			ReadByte();
			cell_info.first_sector = ReadDword();
			cell_info.last_sector = ReadDword();
		}

		// Chapters & duration ...
		m_ifoFile.Seek(0xCC, CFile::begin); //Get VTS_PGCI adress
		const DWORD posPGCI{ static_cast<DWORD>(ReadDword() * 2048) };
		m_ifoFile.Seek(posPGCI, CFile::begin);
		const WORD nb_PGC{ static_cast<WORD>(ReadWord()) };

		for (int prog{ 1 }; prog <= nb_PGC; ++prog) {
			m_ifoFile.Seek(posPGCI + 4 + 8 * prog, CFile::begin);
			const DWORD offsetPGC{ static_cast<DWORD>(ReadDword()) };
			m_ifoFile.Seek(posPGCI + offsetPGC, CFile::begin);

			programs.emplace_back();

			// PGC header
			m_ifoFile.Seek(2, CFile::current);
			const int nb_programs{ static_cast<int>(ReadByte()) };
			const int nb_pgccells{ static_cast<int>(ReadByte()) };
			m_ifoFile.Read(buf.data(), 4);
			[[maybe_unused]] const REFERENCE_TIME playback_time{ FormatTime(buf.data()) };

			// PGC_AST_CTL
			m_ifoFile.Seek(posPGCI + offsetPGC + 0x0C, CFile::begin);
			for (int i{ 0 }; i < nb_audstreams; ++i) {
				m_ifoFile.Read(buf.data(), 2);
				const BYTE avail{ static_cast<BYTE>(buf[0] >> 7) };	// stream available
				const BYTE snum{ static_cast<BYTE>(buf[0] & 0x07) };	// Stream number (MPEG audio) or Substream number (all others)

				if (avail && programs[0].audios[i].format) {
					programs[0].audios[i].snum = snum;
					std::memcpy(&programs[prog].audios[i], &programs[0].audios[i], sizeof(stream_t));
				}
			}

			// PGC_SPST_CTL
			m_ifoFile.Seek(posPGCI + offsetPGC + 0x1C, CFile::begin);
			for (int i{ 0 }; i < nb_substreams; ++i) {
				m_ifoFile.Read(buf.data(), 4);
				const BYTE avail{ static_cast<BYTE>(buf[0] >> 7) };	// stream available
				const BYTE snum{ static_cast<BYTE>(buf[1] & 0x1f) };	// Stream number for wide (hmm?)

				if (avail && programs[0].subtitles[i].format) {
					programs[0].subtitles[i].snum = snum;
					std::memcpy(&programs[prog].subtitles[i], &programs[0].subtitles[i], sizeof(stream_t));
				}
			}

			m_ifoFile.Seek(posPGCI + offsetPGC + 0xE6, CFile::begin);
			const int offsetProgramMap{ static_cast<int>(ReadWord()) };
			const int offsetCellPlaybackInfoTable{ static_cast<int>(ReadWord()) };
			const int offsetCellPositionInfoTable{ static_cast<int>(ReadWord()) };

			for (int chap{ 0 }; chap < nb_programs; ++chap) {
				m_ifoFile.Seek(posPGCI + offsetPGC + offsetProgramMap + chap, CFile::begin);
				const BYTE entryCell{ static_cast<BYTE>(ReadByte()) };
				BYTE exitCell{ static_cast<BYTE>(nb_pgccells) };
				if (chap < (nb_programs - 1)) {
					m_ifoFile.Seek(posPGCI + offsetPGC + offsetProgramMap + (chap + 1), CFile::begin);
					exitCell = ReadByte() - 1;
				}

				cell_info_t chapter;
				chapter.first_sector = UINT32_MAX;
				chapter.last_sector = 0;
				chapter.duration = 0;

				for (int cell{ static_cast<int>(entryCell) }; cell <= exitCell; ++cell) {
					REFERENCE_TIME duration{ 0 };

					// cell playback time
					m_ifoFile.Seek(posPGCI + offsetPGC + offsetCellPlaybackInfoTable + (cell - 1)*0x18, CFile::begin);
					m_ifoFile.Read(buf.data(), 4);
					const int cellType{ static_cast<int>(buf[0] >> 6) };
					if ((cellType == 0x00) || (cellType == 0x01)) {
						m_ifoFile.Read(buf.data(), 4);
						duration = FormatTime(buf.data());
					}

					const DWORD firstVOBUStartSector{ static_cast<DWORD>(ReadDword()) }; // first VOBU start sector
					m_ifoFile.Seek(8, CFile::current);
					const DWORD lastVOBUEndSector{ static_cast<DWORD>(ReadDword()) }; // last VOBU end sector

					m_ifoFile.Seek(posPGCI + offsetPGC + offsetCellPositionInfoTable + (cell - 1)*4, CFile::begin);
					chapter.VOB_id = ReadWord();
					ReadByte();
					chapter.Cell_id = ReadByte();

					DLog(L"CVobFile::OpenIFO() - PGS : %2d, Pg : %2d, Cell : %2d, VOB id : %2d, Cell id : %2d, first sector : %10lu, last sector : %10lu, duration = %s",
							prog, chap, cell, chapter.VOB_id, chapter.Cell_id, firstVOBUStartSector, lastVOBUEndSector, ReftimeToString(duration));

					for (std::size_t i{ 0U }; i < programs[0].chapters.size(); ++i) {
						if ((chapter.VOB_id == programs[0].chapters[i].VOB_id) && (chapter.Cell_id == programs[0].chapters[i].Cell_id)) {
							if (programs[0].chapters[i].duration == 0) {
								programs[0].chapters[i].duration = duration;
							}
#if 0
							ASSERT(programs[0].chapters[i].first_sector == firstVOBUStartSector);
							ASSERT(programs[0].chapters[i].last_sector == lastVOBUEndSector);
#endif
							break;
						}
					}

					chapter.duration += duration;
					if (chapter.first_sector > firstVOBUStartSector) {
						chapter.first_sector = firstVOBUStartSector;
					}
					if (chapter.last_sector < lastVOBUEndSector) {
						chapter.last_sector = lastVOBUEndSector;
					}
				}

				programs[prog].chapters.push_back(chapter);
				programs[prog].duration += chapter.duration;
			}
		}

		for (std::size_t i{ 0U }; i < programs[0].chapters.size(); ++i) {
			if (programs[0].chapters[i].duration == 0) {
				programs[0].chapters[i].duration = 10000000i64;
			}
			programs[0].duration += programs[0].chapters[i].duration;
		}

		int selected_prog{ 0 };
		if (nProgNum < programs.size()) {
			selected_prog = nProgNum;
		}

		for (int i{ 0 }; i < nb_audstreams; ++i) {
			stream_t& audio{ programs[selected_prog].audios[i] };
			if (audio.format) {
				m_pStream_Lang[audio.format + audio.snum] = ISO6391ToLanguage(audio.lang.data());
			}
		}
		for (int i{ 0 }; i < nb_substreams; ++i) {
			stream_t& subtitle{ programs[selected_prog].subtitles[i] };
			if (subtitle.format) {
				m_pStream_Lang[subtitle.format + subtitle.snum] = ISO6391ToLanguage(subtitle.lang.data());
			}
		}

		m_rtDuration = programs[selected_prog].duration;

		auto& chapters{ programs[selected_prog].chapters };
		REFERENCE_TIME time{ 0 };

		for (std::size_t i{ 0U }; i < chapters.size(); ++i) {
			chapter_t chapter;
			chapter.first_sector = chapters[i].first_sector;
			chapter.last_sector = chapters[i].last_sector;
			chapter.title = chapter.track = 0;
			chapter.rtime = time;

			if (chapters[i].duration > 10000000) {
				// only full-length chapters, ignoring program jumps
				m_pChapters.push_back(chapter);
			}
			time += chapters[i].duration;
		}
		ASSERT(time == m_rtDuration);
	}
	// DVD-Audio
	else if ((m_ifoFile.GetLength() >= 4096) && (std::strcmp(hdr.data(), ATS_HEADER) == 0)) {

		m_ifoFile.Seek(256, CFile::begin);
		struct audio_fmt_t {
			UINT16 type;
			UINT32 format;
		} audio_formats[8];

		for (int i{ 0 }; i < 8; ++i) {
			audio_formats[i].type = ReadWord();
			audio_formats[i].format = ReadDword();
			m_ifoFile.Seek(10, CFile::current);
		}

		std::array<BYTE, 2048U> buffer{};
		m_ifoFile.Seek(2048, CFile::begin);
		m_ifoFile.Read(buffer.data(), 2048);
		CGolombBuffer gb(buffer.data(), 2048);

		const int nb_titles{ static_cast<int>(gb.BitRead(16)) };
		gb.SkipBytes(2);
		[[maybe_unused]] const int last_byte{ static_cast<int>(gb.BitRead(32)) };

		struct track_info_t {
			UINT32 first_PTS;
			UINT32 length_PTS;
			UINT32 first_sector;
			UINT32 last_sector;
		};

		struct title_info_t {
			UINT32 info_offset;
			int nb_tracks;
			UINT32 length_PTS;
			std::vector<track_info_t> tracks_info;
		};

		std::vector<title_info_t> titles_info;
		titles_info.resize(nb_titles);
		for (int i{ 0 }; i < nb_titles; ++i) {
			[[maybe_unused]] const int title_idx{ static_cast<int>(gb.BitRead(8) - 0x81) };
			//ASSERT(i == title_idx);
			gb.SkipBytes(3);
			titles_info[i].info_offset = gb.BitRead(32);
		}

		int nb_chapters{ 0 };
		for (int i{ 0 }; i < nb_titles; ++i) {
			title_info_t& title{ titles_info[i] };

			gb.Seek(title.info_offset);
			gb.SkipBytes(2);
			title.nb_tracks = gb.BitRead(8);
			title.tracks_info.resize(title.nb_tracks);
			gb.SkipBytes(1);
			title.length_PTS = gb.BitRead(32);
			DLog(L"ATS_XX_0.IFO paser: Title #%d, %u seconds (%u PTS)", i, title.length_PTS / 90000, title.length_PTS);
			gb.SkipBytes(8);

			for (int j{ 0 }; j < title.nb_tracks; ++j) {
				track_info_t& track{ title.tracks_info[j] };

				gb.SkipBytes(4);
				[[maybe_unused]] const int track_num{ static_cast<int>(gb.BitRead(8)) };
				gb.SkipBytes(1);
				track.first_PTS = gb.BitRead(32);
				track.length_PTS = gb.BitRead(32);
				gb.SkipBytes(6);
				DLog(L"ATS_XX_0.IFO paser: Title #%d, track %d, %u seconds (%u PTS), start from %u PTS", i, j, track.length_PTS / 90000, track.length_PTS, track.first_PTS);
				++nb_chapters;
			}

			for (int j{ 0 }; j < title.nb_tracks; ++j) {
				track_info_t& track{ title.tracks_info[j] };

				gb.SkipBytes(4);
				track.first_sector = gb.BitRead(32);
				track.last_sector = gb.BitRead(32);
				DLog(L"ATS_XX_0.IFO paser: Title #%d, track %d, first sector %u, last_sector %u", i, j, track.first_sector, track.last_sector);
			}
		}

		m_pChapters.resize(nb_chapters);
		int chapter_idx{ 0 };
		__int64 pts{ 0 };

		for (int i{ 0 }; i < nb_titles; ++i) {
			title_info_t& title{ titles_info[i] };
			if (title.nb_tracks == 0) {
				continue;
			}
			m_pChapters[chapter_idx].title = i;

			for (int j{ 0 }; j < title.nb_tracks; ++j) {
				track_info_t& track{ title.tracks_info[j] };
				m_pChapters[chapter_idx].track = j;

				m_pChapters[chapter_idx].rtime = static_cast<__int64>(pts) * 1000 / 9;
				m_pChapters[chapter_idx].first_sector = track.first_sector;
				m_pChapters[chapter_idx].last_sector = track.last_sector;

				pts += track.length_PTS;
				++chapter_idx;
			}
		}

		m_rtDuration = static_cast<__int64>(pts) * 1000 / 9;
		m_pStream_Lang[0] = L"undefined";
		m_bAOB = true;
	}

	m_ifoFile.Close();

	return !m_pChapters.empty();
}

[[nodiscard]] bool CIfoFile::OpenVOB(CVobFile* const vobfile) {
	if (!vobfile) {
		return false;
	}

	const CStringW fn{ m_ifoFilename.Left(m_ifoFilename.GetLength() - 5) };
	std::vector<CStringW> vobs;
	for (int i{ 1 }; i < 9; ++i) { // skip VTS_xx_0.VOB
		CStringW vob;
		if (m_bAOB) {
			vob.Format(L"%s%d.aob", fn, i);
		} else {
			vob.Format(L"%s%d.vob", fn, i);
		}

		CFileStatus status;
		if (!CFile::GetStatus(vob, status)) {
			break;
		}

		if (status.m_size & 0x7ff) {
			vobs.clear();
			break;
		}

		if (status.m_size > 0) {
			vobs.push_back(vob);
		}
	}

	if (!vobfile->OpenVOBs(vobs)) {
		return false;
	}

	if (m_bAOB) {
		std::size_t i{ 0U };
		alignas(4) std::array<BYTE, 2048U> data;
		int first_substreamID{ 0 };
		int first_channelgroup{ 0 };

		for (; i < m_pChapters.size(); ++i) {
			if (m_pChapters[i].track == 0) { // optimization. check only the beginning Title, not all the tracks.
				const int pos{ static_cast<int>(vobfile->Seek(m_pChapters[i].first_sector)) };

				if ((pos != m_pChapters[i].first_sector) || (!vobfile->Read(data.data()))) {
					break;
				}

				if (*reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>((data.data()))))!= 0xba010000) { // pack hdr
					break;
				}
				int offset{ static_cast<int>(14 + (data[13] & 0x7)) }; // stuffing_length
				if (*reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>((data.data() + offset))))== 0xbb010000) { // system header
					offset += 4;
					offset += (data[offset] << 8) + data[offset + 1] + 2;
				}
				// pes private1
				offset += 3;
				if ((data[offset] != 0xBD) || ((data[offset + 1] << 8) + data[offset + 2] < 8)) {
					break;
				}
				offset += 3 + 2;
				offset += data[offset] + 1;

				const int substreamID{ static_cast<int>(data[offset]) };
				int channelgroup{ 0 };
				if (substreamID == PCM_STREAM_ID) {
					channelgroup = data[offset + 10];
				}
				else if (substreamID == MLP_STREAM_ID) {
					offset += 4;
					for (; offset < 2048 - 14; ++offset) {
						if (*reinterpret_cast<DWORD*>(const_cast<void*>(static_cast<const void*>((data.data() + offset))))== 0xBB6F72F8) { // MLP signature
							channelgroup = data[offset + 7];
							break;
						}
					}
				}
				else {
					break;
				}

				if (!first_substreamID) {
					first_substreamID = substreamID;
					first_channelgroup = channelgroup;
				}
				else if ((first_substreamID != substreamID) || (first_channelgroup != channelgroup)) {
					break;
				}
			}
		}

		if (i < m_pChapters.size()) {
			m_rtDuration = m_pChapters[i].rtime;
			m_pChapters.resize(i);
		}
	}

	const int start_sector{ static_cast<int>(m_pChapters[0].first_sector) };
	const int end_sector{ static_cast<int>(m_pChapters[m_pChapters.size() - 1].last_sector) };
	vobfile->SetOffsets(start_sector, end_sector);

	return true;
}

[[nodiscard]] BSTR CIfoFile::GetTrackName(const UINT aTrackIdx) const   {
	CStringW TrackName;
	const auto it{ m_pStream_Lang.find(aTrackIdx) };
	if (it != m_pStream_Lang.cend()) {
		TrackName = (*it).second;
	}
	return TrackName.AllocSysString();
}

[[nodiscard]] REFERENCE_TIME CIfoFile::GetChapterTime(const UINT ChapterNumber) const   {
	if (ChapterNumber >= m_pChapters.size()) {
		return 0;
	}

	return m_pChapters[ChapterNumber].rtime;
}

[[nodiscard]] __int64 CIfoFile::GetChapterPos(const UINT ChapterNumber) const   {
	if (ChapterNumber >= m_pChapters.size()) {
		return 0;
	}

	return 2048i64 * (m_pChapters[ChapterNumber].first_sector - m_pChapters[0].first_sector);
}

[[nodiscard]] bool CIfoFile::GetTitleInfo(const LPCWSTR fn, const ULONG nTitleNum, ULONG& VTSN, ULONG& TTN) {
	CFile ifoFile;
	if (!ifoFile.Open(fn, CFile::modeRead | CFile::typeBinary | CFile::shareDenyNone)) {
		return false;
	}

	std::array<char, IFO_HEADER_SIZE + 1> hdr{};
	ifoFile.Read(hdr.data(), IFO_HEADER_SIZE);
	if (std::strcmp(hdr.data(), VIDEO_TS_HEADER)) {
		return false;
	}

	ifoFile.Seek(0xC4, CFile::begin);
	DWORD TT_SRPTPosition; // Read a 32-bit unsigned big-endian integer
	ifoFile.Read(&TT_SRPTPosition, sizeof(TT_SRPTPosition));
	TT_SRPTPosition = _byteswap_ulong(TT_SRPTPosition);
	TT_SRPTPosition *= 2048;
	ifoFile.Seek(TT_SRPTPosition + 8 + (nTitleNum - 1) * 12 + 6, CFile::begin);
	BYTE tmp;
	ifoFile.Read(&tmp, sizeof(tmp));
	VTSN = tmp;
	ifoFile.Read(&tmp, sizeof(tmp));
	TTN = tmp;

	ifoFile.Close();

	return true;
}

[[nodiscard]] BYTE CIfoFile::ReadByte() {
	BYTE value;
	m_ifoFile.Read(&value, sizeof(value));
	return value;
}

[[nodiscard]] WORD CIfoFile::ReadWord() {
	WORD value;
	m_ifoFile.Read(&value, sizeof(value));
	return _byteswap_ushort(value);
}

[[nodiscard]] DWORD CIfoFile::ReadDword() {
	DWORD value;
	m_ifoFile.Read(&value, sizeof(value));
	return _byteswap_ulong(value);
}
