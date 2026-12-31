/*
 * (C) 2006-2025 see Authors.txt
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
#include <cstdint>
#include <cstddef>

#include "HdmvClipInfo.h"
#include "DSUtil.h"
#include "GolombBuffer.h"
#include "FileHandle.h"
#include <sys\stat.h>
#include <regex>

[[nodiscard]] extern LCID ISO6392ToLcid(const LPCSTR code);

CHdmvClipInfo::CHdmvClipInfo() = default;

CHdmvClipInfo::~CHdmvClipInfo()
{
	CloseFile(S_OK);
}

[[nodiscard]] HRESULT CHdmvClipInfo::CloseFile(const HRESULT hr) {
	if (m_hFile != INVALID_HANDLE_VALUE) {
		::CloseHandle(m_hFile);
		m_hFile = INVALID_HANDLE_VALUE;
	}

	return hr;
}

void CHdmvClipInfo::ReadBuffer(void* const pBuff, const DWORD nLen){
	DWORD dwRead;
	::ReadFile(m_hFile, pBuff, nLen, &dwRead, nullptr);
}

[[nodiscard]] DWORD CHdmvClipInfo::ReadDword() {
	DWORD value;
	ReadBuffer(&value, sizeof(value));

	return _byteswap_ulong(value);
}

[[nodiscard]] SHORT CHdmvClipInfo::ReadShort() {
	WORD value;
	ReadBuffer(&value, sizeof(value));

	return _byteswap_ushort(value);
}

[[nodiscard]] BYTE CHdmvClipInfo::ReadByte() {
	BYTE value;
	ReadBuffer(&value, sizeof(value));

	return value;
}

[[nodiscard]] BOOL CHdmvClipInfo::Skip(const LONGLONG nLen) {
	LARGE_INTEGER newPos{};
	newPos.QuadPart = nLen;
	return ::SetFilePointerEx(m_hFile, newPos, nullptr, FILE_CURRENT);
}

[[nodiscard]] BOOL CHdmvClipInfo::GetPos(LONGLONG& Pos) const {
	LARGE_INTEGER curPos{};
	const BOOL bRet{ static_cast<BOOL>(::SetFilePointerEx(m_hFile, curPos, &curPos, FILE_CURRENT)) };
	Pos = curPos.QuadPart;

	return bRet;
}
BOOL CHdmvClipInfo::SetPos(const LONGLONG Pos, const DWORD dwMoveMethod/* = FILE_BEGIN*/)
{
	LARGE_INTEGER newPos{};
	newPos.QuadPart = Pos;
	return ::SetFilePointerEx(m_hFile, newPos, nullptr, dwMoveMethod);
}

[[nodiscard]] HRESULT CHdmvClipInfo::ReadLang(Stream& s) {
	ReadBuffer(s.m_LanguageCode.data(), 3);
	s.m_LCID = ISO6392ToLcid(s.m_LanguageCode.data());

	return S_OK;
}

[[nodiscard]] HRESULT CHdmvClipInfo::ReadProgramInfo() {
	SetPos(ProgramInfo_start_address);

	ReadDword();	//length
	ReadByte();		//reserved_for_word_align
	const BYTE number_of_program_sequences{ static_cast<BYTE>(ReadByte()) };
	for (std::size_t i{ 0U }; i < number_of_program_sequences; ++i) {
		ReadDword();	//SPN_program_sequence_start
		ReadShort();	//program_map_PID
		const BYTE number_of_streams_in_ps{ static_cast<BYTE>(ReadByte()) }; //number_of_streams_in_ps
		ReadByte();		//reserved_for_future_use

		LONGLONG Pos{ 0 };
		for (std::size_t stream_index{ 0U }; stream_index < number_of_streams_in_ps; ++stream_index) {
			Stream s;
			s.m_PID = ReadShort();	// stream_PID

			// StreamCodingInfo
			GetPos(Pos);
			Pos += ReadByte() + 1;	// length
			s.m_Type = static_cast<PES_STREAM_TYPE>(ReadByte());

			BOOL bFoundStream{ static_cast<BOOL>(FALSE) };
			for (const auto& stream : m_Streams) {
				if (s.m_PID == stream.m_PID) {
					SetPos(Pos);
					bFoundStream = TRUE;
					break;
				}
			}

			if (bFoundStream) {
				continue;
			}

			switch (s.m_Type) {
				case VIDEO_STREAM_MPEG1:
				case VIDEO_STREAM_MPEG2:
				case VIDEO_STREAM_H264:
				case VIDEO_STREAM_H264_MVC:
				case VIDEO_STREAM_HEVC:
				case VIDEO_STREAM_VC1: {
						BYTE Temp{ static_cast<BYTE>(ReadByte()) };
						s.m_VideoFormat = static_cast<BDVM_VideoFormat>((Temp >> 4));
						s.m_FrameRate   = static_cast<BDVM_FrameRate>((Temp & 0xf));
						Temp            = ReadByte();
						s.m_AspectRatio = static_cast<BDVM_AspectRatio>((Temp >> 4));
					}
					break;
				case AUDIO_STREAM_MPEG1:
				case AUDIO_STREAM_MPEG2:
				case AUDIO_STREAM_LPCM:
				case AUDIO_STREAM_AC3:
				case AUDIO_STREAM_DTS:
				case AUDIO_STREAM_AC3_TRUE_HD:
				case AUDIO_STREAM_AC3_PLUS:
				case AUDIO_STREAM_DTS_HD:
				case AUDIO_STREAM_DTS_HD_MASTER_AUDIO:
				case SECONDARY_AUDIO_AC3_PLUS:
				case SECONDARY_AUDIO_DTS_HD: {
						const BYTE Temp{ static_cast<BYTE>(ReadByte()) };
						s.m_ChannelLayout = static_cast<BDVM_ChannelLayout>((Temp >> 4));
						s.m_SampleRate    = static_cast<BDVM_SampleRate>((Temp & 0xF));

						ReadLang(s);
					}
					break;
				case PRESENTATION_GRAPHICS_STREAM:
				case INTERACTIVE_GRAPHICS_STREAM:
					ReadLang(s);
					break;
				case SUBTITLE_STREAM:
					ReadByte(); // bd_char_code
					ReadLang(s);
					break;
				default :
					break;
			}

			m_Streams.emplace_back(s);
			SetPos(Pos);
		}
	}

	return S_OK;
}

[[nodiscard]] HRESULT CHdmvClipInfo::ReadCpiInfo(SyncPoints& sps) {
	sps.clear();

	struct ClpiEpCoarse {
		UINT  ref_ep_fine_id;
		WORD  pts_ep;
		DWORD spn_ep;
	};

	struct ClpiEpFine {
		BYTE is_angle_change_point;
		BYTE i_end_position_offset;
		WORD pts_ep;
		UINT spn_ep;
	};

	struct ClpiEpMapEntry {
		WORD  pid;
		BYTE  ep_stream_type;
		WORD  num_ep_coarse;
		UINT  num_ep_fine;
		DWORD ep_map_stream_start_addr;

		std::vector<ClpiEpCoarse> coarse;
		std::vector<ClpiEpFine>   fine;
	};
	std::vector<ClpiEpMapEntry> ClpiEpMapList;

	SetPos(Cpi_start_addrress);

	const DWORD len{ static_cast<DWORD>(ReadDword()) };
	if (len == 0) {
		return E_FAIL;
	}

	ReadByte();
	[[maybe_unused]] const BYTE Type{ static_cast<BYTE>(ReadByte() & 0xF) };
	const DWORD ep_map_pos{ static_cast<DWORD>(Cpi_start_addrress + 4 + 2) };
	ReadByte();
	const BYTE num_stream_pid{ static_cast<BYTE>(ReadByte()) };

	DWORD size{ static_cast<DWORD>(num_stream_pid * 12) };
	auto buf{ std::make_unique<BYTE[]>(size) };
	ReadBuffer(buf.get(), size);
	CGolombBuffer gb(buf.get(), size);
	for (BYTE i{ 0U }; i < num_stream_pid; ++i) {
		ClpiEpMapEntry em;

		em.pid                      = gb.BitRead(16);
		gb.BitRead(10);
		em.ep_stream_type           = gb.BitRead(4);
		em.num_ep_coarse            = gb.BitRead(16);
		em.num_ep_fine              = gb.BitRead(18);
		em.ep_map_stream_start_addr = gb.ReadDword() + ep_map_pos;

		em.coarse.resize(em.num_ep_coarse);
		em.fine.resize(em.num_ep_fine);

		ClpiEpMapList.emplace_back(em);
	}

	for (auto& em : ClpiEpMapList) {
		SetPos(em.ep_map_stream_start_addr);
		const DWORD fine_start{ static_cast<DWORD>(ReadDword()) };

		size = em.num_ep_coarse * 8;
		buf = std::make_unique<BYTE[]>(size);
		ReadBuffer(buf.get(), size);
		gb.Reset(buf.get(), size);

		for (WORD j{ 0U }; j < em.num_ep_coarse; ++j) {
			em.coarse[j].ref_ep_fine_id = gb.BitRead(18);
			em.coarse[j].pts_ep         = gb.BitRead(14);
			em.coarse[j].spn_ep         = gb.ReadDword();
		}

		SetPos(em.ep_map_stream_start_addr + fine_start);

		size = em.num_ep_fine * 4;
		buf = std::make_unique<BYTE[]>(size);
		ReadBuffer(buf.get(), size);
		gb.Reset(buf.get(), size);

		for (UINT j{ 0U }; j < em.num_ep_fine; ++j) {
			em.fine[j].is_angle_change_point = gb.BitRead(1);
			em.fine[j].i_end_position_offset = gb.BitRead(3);
			em.fine[j].pts_ep                = gb.BitRead(11);
			em.fine[j].spn_ep                = gb.BitRead(17);
		}
	}

	if (!ClpiEpMapList.empty()) {
		const auto& entry{ ClpiEpMapList[0] };
		for (WORD coarse_index{ 0U }; coarse_index < entry.num_ep_coarse; ++coarse_index) {
			const auto& coarse{ entry.coarse[coarse_index] };
			const auto& start{ coarse.ref_ep_fine_id };
			const auto& end{ (coarse_index < entry.num_ep_coarse - 1) ? entry.coarse[coarse_index + 1].ref_ep_fine_id : entry.num_ep_fine };
			const auto coarse_pts{ static_cast<std::uint32_t>((coarse.pts_ep & ~0x01))<< 18 };

			for (UINT fine_index{ static_cast<UINT>(start) }; fine_index < end; ++fine_index) {
				const auto pts{ coarse_pts + (static_cast<std::uint32_t>(entry.fine[fine_index].pts_ep) << 8) };
				const auto spn{ (coarse.spn_ep & ~0x1FFFF) + entry.fine[fine_index].spn_ep };

				sps.emplace_back(llMulDiv(pts, 2000, 9, 0), static_cast<__int64>(spn) * 192 + 4);
			}
		}
	}

	return S_OK;
}

#define dwShareMode          FILE_SHARE_READ | FILE_SHARE_WRITE
#define dwFlagsAndAttributes FILE_ATTRIBUTE_READONLY | FILE_FLAG_SEQUENTIAL_SCAN

#define CheckVer() (!(std::memcmp(Buff.data(), "0300", 4)) || (!std::memcmp(Buff.data(), "0200", 4)) || (!std::memcmp(Buff.data(), "0100", 4)))

HRESULT CHdmvClipInfo::ReadInfo(const LPCWSTR strFile, SyncPoints* const sps/* = nullprt*/)
{
	m_hFile = ::CreateFileW(strFile, GENERIC_READ, dwShareMode, nullptr,
						  OPEN_EXISTING, dwFlagsAndAttributes, nullptr);
	if (m_hFile != INVALID_HANDLE_VALUE) {
		std::array<BYTE, 4U> Buff{};

		ReadBuffer(Buff.data(), 4);
		if (std::memcmp(Buff.data(), "HDMV", 4)) {
			return CloseFile(VFW_E_INVALID_FILE_FORMAT);
		}

		ReadBuffer(Buff.data(), 4);
		if (!CheckVer()) {
			return CloseFile(VFW_E_INVALID_FILE_FORMAT);
		}

		ReadDword(); // sequence_info_start_address
		ProgramInfo_start_address  = ReadDword();
		Cpi_start_addrress         = ReadDword();
		ReadDword(); // clip_mark_start_address
		Ext_data_start_address     = ReadDword();

		ReadProgramInfo();

		if (Ext_data_start_address) {
			SetPos(Ext_data_start_address);
			ReadDword();					// lenght
			ReadDword();					// start address
			ReadShort(); ReadByte();		// padding
			const BYTE nNumEntries{ static_cast<BYTE>(ReadByte()) };	// number of entries
			for (BYTE i{ 0U }; i < nNumEntries; ++i) {
				const UINT id1{ static_cast<UINT>(ReadShort()) };
				const UINT id2{ static_cast<UINT>(ReadShort()) };
				LONGLONG extsubPos{ static_cast<LONGLONG>(Ext_data_start_address) };
				extsubPos += ReadDword();	// Extension_start_address
				ReadDword();				// Extension_length
				if (id1 == 2) {
					if (id2 == 5) {
						ProgramInfo_start_address = extsubPos;
						ReadProgramInfo();
						break;
					}
				}
			}
		}

		if (sps) {
			ReadCpiInfo(*sps);
		}

		return CloseFile(S_OK);
	}

	return AmHresultFromWin32(::GetLastError());
}

[[nodiscard]] const CHdmvClipInfo::Stream* CHdmvClipInfo::FindStream(const SHORT wPID) const {
	for (const auto& stream : GetStreams()) {
		if (stream.m_PID == wPID) {
			return &stream;
		}
	}

	return nullptr;
}

[[nodiscard]] HRESULT CHdmvClipInfo::ReadStreamInfo() {
	BYTE len{ static_cast<BYTE>(ReadByte()) };
	LONGLONG Pos{ 0 };
	GetPos(Pos);

	Stream s;
	const BYTE stream_type{ static_cast<BYTE>(ReadByte()) };
	switch (stream_type) {
		case 1:
			s.m_PID = ReadShort();
			break;
		case 2:
		case 4:
			ReadShort();
			s.m_PID = ReadShort();
			break;
		case 3:
			ReadByte();
			s.m_PID = ReadShort();
			break;
	}

	if (!SetPos(Pos + len)) {
		return E_FAIL;
	}

	len = ReadByte();
	GetPos(Pos);

	for (const auto& stream : stn.m_Streams) {
		if (s.m_PID == stream.m_PID) {
			return SetPos(Pos + len) ? S_OK : E_FAIL;
		}
	}

	s.m_Type = static_cast<PES_STREAM_TYPE>(ReadByte());
	switch (s.m_Type) {
		case VIDEO_STREAM_MPEG1:
		case VIDEO_STREAM_MPEG2:
		case VIDEO_STREAM_H264:
		case VIDEO_STREAM_H264_MVC:
		case VIDEO_STREAM_HEVC:
		case VIDEO_STREAM_VC1: {
				const BYTE Temp{ static_cast<BYTE>(ReadByte()) };
				s.m_VideoFormat = static_cast<BDVM_VideoFormat>((Temp >> 4));
				s.m_FrameRate   = static_cast<BDVM_FrameRate>((Temp & 0xf));
			}
			break;
		case AUDIO_STREAM_MPEG1:
		case AUDIO_STREAM_MPEG2:
		case AUDIO_STREAM_LPCM:
		case AUDIO_STREAM_AC3:
		case AUDIO_STREAM_DTS:
		case AUDIO_STREAM_AC3_TRUE_HD:
		case AUDIO_STREAM_AC3_PLUS:
		case AUDIO_STREAM_DTS_HD:
		case AUDIO_STREAM_DTS_HD_MASTER_AUDIO:
		case SECONDARY_AUDIO_AC3_PLUS:
		case SECONDARY_AUDIO_DTS_HD: {
				const BYTE Temp{ static_cast<BYTE>(ReadByte()) };
				s.m_ChannelLayout = static_cast<BDVM_ChannelLayout>((Temp >> 4));
				s.m_SampleRate    = static_cast<BDVM_SampleRate>((Temp & 0xF));

				ReadLang(s);
			}
			break;
		case PRESENTATION_GRAPHICS_STREAM:
		case INTERACTIVE_GRAPHICS_STREAM:
			ReadLang(s);
			break;
		case SUBTITLE_STREAM:
			ReadByte(); // bd_char_code
			ReadLang(s);
			break;
	}

	stn.m_Streams.emplace_back(s);

	return SetPos(Pos + len) ? S_OK : E_FAIL;
}

[[nodiscard]] HRESULT CHdmvClipInfo::ReadSTNInfo() {
	ReadShort(); // length
	ReadShort(); // reserved_for_future_use

	stn.num_video           = ReadByte(); // number of Primary Video Streams
	stn.num_audio           = ReadByte(); // number of Primary Audio Streams
	stn.num_pg              = ReadByte(); // number of Presentation Graphic Streams
	stn.num_ig              = ReadByte(); // number of Interactive Graphic Streams
	stn.num_secondary_audio = ReadByte(); // number of Secondary Audio Streams
	stn.num_secondary_video = ReadByte(); // number of Secondary Video Streams
	stn.num_pip_pg          = ReadByte(); // number of Presentation Graphic Streams

	Skip(5); // reserved_for_future_use

	for (BYTE i{ 0U }; i < stn.num_video; ++i) {
		if (FAILED(ReadStreamInfo())) {
			return E_FAIL;
		}
	}

	for (BYTE i{ 0U }; i < stn.num_audio; ++i) {
		if (FAILED(ReadStreamInfo())) {
			return E_FAIL;
		}
	}

	for (BYTE i{ 0U }; i < (stn.num_pg + stn.num_pip_pg); ++i) {
		if (FAILED(ReadStreamInfo())) {
			return E_FAIL;
		}
	}

	for (BYTE i{ 0U }; i < stn.num_ig; ++i) {
		if (FAILED(ReadStreamInfo())) {
			return E_FAIL;
		}
	}

	for (BYTE i{ 0U }; i < stn.num_secondary_audio; ++i) {
		if (FAILED(ReadStreamInfo())) {
			return E_FAIL;
		}

		// Secondary Audio Extra Attributes
		const BYTE num_secondary_audio_extra{ static_cast<BYTE>(ReadByte()) };
		ReadByte();
		if (num_secondary_audio_extra) {
			Skip(num_secondary_audio_extra);
			if (num_secondary_audio_extra % 2) {
				ReadByte();
			}
		}
	}

	for (BYTE i{ 0U }; i < stn.num_secondary_video; ++i) {
		if (FAILED(ReadStreamInfo())) {
			return E_FAIL;
		}

		// Secondary Video Extra Attributes
		const BYTE num_secondary_video_extra{ static_cast<BYTE>(ReadByte()) };
		ReadByte();
		if (num_secondary_video_extra) {
			Skip(num_secondary_video_extra);
			if (num_secondary_video_extra % 2) {
				ReadByte();
			}
		}

		const BYTE num_pip_pg_extra{ static_cast<BYTE>(ReadByte()) };
		ReadByte();
		if (num_pip_pg_extra) {
			Skip(num_pip_pg_extra);
			if (num_pip_pg_extra % 2) {
				ReadByte();
			}
		}
	}

	return S_OK;
}

HRESULT CHdmvClipInfo::ReadPlaylist(const CString& strPlaylistFile, REFERENCE_TIME& rtDuration, CPlaylist& Playlist, const BOOL bReadMVCExtension/* = FALSE*/, const BOOL bFullInfoRead/* = FALSE*/, BYTE* const MVC_Base_View_R_flag/* = nullptr*/)
{
	rtDuration = 0;

	m_Streams.clear();
	stn.m_Streams.clear();

	m_hFile = ::CreateFileW(strPlaylistFile, GENERIC_READ, dwShareMode, nullptr,
						  OPEN_EXISTING, dwFlagsAndAttributes, nullptr);
	if (m_hFile != INVALID_HANDLE_VALUE) {
		bool bDuplicate{ false };
		std::array<BYTE, 9U> Buff{};

		ReadBuffer(Buff.data(), 4);
		if (std::memcmp(Buff.data(), "MPLS", 4)) {
			return CloseFile(VFW_E_INVALID_FILE_FORMAT);
		}

		ReadBuffer(Buff.data(), 4);
		if (!CheckVer()) {
			return CloseFile(VFW_E_INVALID_FILE_FORMAT);
		}

		LARGE_INTEGER size{};
		::GetFileSizeEx(m_hFile, &size);
		Playlist.m_mpls_size = size.QuadPart;

		DLog(L"CHdmvClipInfo::ReadPlaylist() : '%s'", strPlaylistFile);

		// Get BDMV folder
		CStringW Path{ GetFolderPath(strPlaylistFile) };
		RemoveFileSpec(Path); // folder above

		LONGLONG playlistPos{ 0 };
		LONGLONG extPos{ 0 };
		USHORT   nPlaylistItems{ 0U };

		playlistPos = ReadDword();	// PlayList_start_address
		ReadDword();				// PlayListMark_start_address
		extPos = ReadDword();		// Extension_start_address

		if (MVC_Base_View_R_flag) {
			// skip 20 bytes
			Skip(20);

			// App info
			ReadDword();				// lenght
			ReadByte();					// reserved
			ReadByte();					// playback type
			ReadShort();				// playback count
			Skip(8);					// mpls uo
			const BYTE flags{ static_cast<BYTE>(ReadByte()) };	// flags
			*MVC_Base_View_R_flag = (flags >> 4) & 0x1;
		}

		struct ext_sub_path {
			BYTE type;
			BYTE playitem_count;
			std::vector<CString> extFileNames;
		};
		std::vector<ext_sub_path> ext_sub_paths;

		// Extension
		LONGLONG stnssextPos{ 0 };
		if (extPos && bReadMVCExtension) {
			SetPos(extPos);
			ReadDword();					// lenght
			ReadDword();					// start address
			ReadShort(); ReadByte();		// padding
			const BYTE nNumEntries{ static_cast<BYTE>(ReadByte()) };	// number of entries
			for (BYTE i{ 0U }; i < nNumEntries; ++i) {
				const UINT id1{ static_cast<UINT>(ReadShort()) };
				const UINT id2{ static_cast<UINT>(ReadShort()) };
				LONGLONG extsubPos{ static_cast<LONGLONG>(extPos) };
				extsubPos += ReadDword();	// Extension_start_address
				ReadDword();				// Extension_length

				if (id1 == 2) {
					if (id2 == 1) {
						stnssextPos = extsubPos;
					} else if (id2 == 2) {
						LONGLONG saveextPos{ 0 };
						GetPos(saveextPos);

						SetPos(extsubPos);
						ReadDword();									// lenght
						const USHORT ExtSubPathsItems{ static_cast<USHORT>(ReadShort()) };	// number_of_ExtSubPaths
						for (USHORT k{ 0U }; k < ExtSubPathsItems; ++k) {
							const DWORD lenght{ static_cast<DWORD>(ReadDword()) };

							LONGLONG saveextpathPos{ 0 };
							GetPos(saveextpathPos);
							saveextpathPos += lenght;

							ext_sub_path _ext_sub_path;
							ReadByte();
							_ext_sub_path.type = ReadByte();
							ReadShort();ReadByte();
							_ext_sub_path.playitem_count = ReadByte();

							LONGLONG savePos{ 0 };
							for (BYTE ii{ 0U }; ii < _ext_sub_path.playitem_count; ++ii) {
								GetPos(savePos);
								savePos += ReadShort() + 2;
								ReadBuffer(Buff.data(), 9); // M2TS file name
								if (!std::memcmp(&Buff[5], "M2TS", 4)) {
									CString fileName;
									fileName.Format(L"%s\\STREAM\\%.5hs.M2TS", Path, reinterpret_cast<char*>(const_cast<void*>(static_cast<const void*>(&Buff[0]))));
									_ext_sub_path.extFileNames.emplace_back(fileName);
								}

								SetPos(savePos);
							}

							ext_sub_paths.emplace_back(_ext_sub_path);

							SetPos(saveextpathPos);
						}

						SetPos(saveextPos);
					}
				}
			}
		}

		// PlayList
		SetPos(playlistPos);
		ReadDword();						// length
		ReadShort();						// reserved_for_future_use
		nPlaylistItems = ReadShort();		// number_of_PlayItems
		ReadShort();						// number_of_SubPaths

		BOOL bHaveMVCExtension{ static_cast<BOOL>(FALSE) };
		for (const auto& ext_sub : ext_sub_paths) {
			if ((ext_sub.type == 8) && (ext_sub.playitem_count == nPlaylistItems)) {
				bHaveMVCExtension = TRUE;
				break;
			}
		}

		playlistPos += 10;
		__int64 TotalSize{ 0 };
		for (std::size_t i{ 0U }; i < nPlaylistItems; ++i) {
			SetPos(playlistPos);
			playlistPos += ReadShort() + 2;
			ReadBuffer(Buff.data(), 9); // M2TS file name
			if (std::memcmp(&Buff[5], "M2TS", 4)) {
				return CloseFile(VFW_E_INVALID_FILE_FORMAT);
			}

			LPCWSTR format{ L"%s\\STREAM\\%.5hs.M2TS" };
			if (bHaveMVCExtension) {
				format = L"%s\\STREAM\\SSIF\\%.5hs.SSIF";
			}

			PlaylistItem Item;
			Item.m_strFileName.Format(format, Path, reinterpret_cast<char*>(const_cast<void*>(static_cast<const void*>(&Buff[0]))));
			if (!::PathFileExistsW(Item.m_strFileName)) {
				DLog(L"    ==> '%s' is missing, skip it", Item.m_strFileName);

				stnssextPos = 0;
				continue;
			}

			ReadBuffer(Buff.data(), 3);
			const BYTE is_multi_angle{ static_cast<BYTE>((Buff[1] >> 4) & 0x1) };

			Item.m_rtIn  = static_cast<REFERENCE_TIME>(20000.0f * ReadDword() / 90);
			Item.m_rtOut = static_cast<REFERENCE_TIME>(20000.0f * ReadDword() / 90);

			Item.m_rtStartTime	= rtDuration;

			rtDuration += (Item.m_rtOut - Item.m_rtIn);

			Skip(8);		// mpls uo
			ReadByte();
			ReadByte();		// still mode
			ReadShort();	// still time
			BYTE angle_count{ 1U };
			if (is_multi_angle) {
				angle_count = ReadByte();
				if (angle_count < 1) {
					angle_count = 1;
				}
				ReadByte();
			}
			for (BYTE j{ 1U }; j < angle_count; ++j) {
				Skip(9);    // M2TS file name
				ReadByte(); // stc_id
			}

			// stn
			ReadSTNInfo();

			Item.m_num_video = stn.num_video;
			Item.m_num_streams = stn.num_video + stn.num_audio + stn.num_pg + stn.num_pip_pg;

			Item.m_pg_offset_sequence_id.resize(stn.num_pg, 0xFF);
			Item.m_ig_offset_sequence_id.resize(stn.num_ig, 0xFF);

			if (bFullInfoRead) {
				size = std::remove_reference_t<decltype(size)>{};
				const HANDLE hFile { ::CreateFileW(Item.m_strFileName, GENERIC_READ, dwShareMode, nullptr,
										   OPEN_EXISTING, dwFlagsAndAttributes, nullptr)};
				if (hFile != INVALID_HANDLE_VALUE) {
					::GetFileSizeEx(hFile, &size);
					::CloseHandle(hFile);
				}

				Item.m_SizeIn  = TotalSize;
				TotalSize     += size.QuadPart;
				Item.m_SizeOut = TotalSize;
			}

			if (std::find(Playlist.cbegin(), Playlist.cend(), Item) != Playlist.cend()) {
				bDuplicate = true;
			}

			CString sizeStr;
			if (bFullInfoRead) {
				sizeStr.Format(L", Size : %I64d", Item.Size());
			}
			DLog(L"    ==> '%s', Duration : %s [%15I64d], Total duration : %s%s", Item.m_strFileName, ReftimeToString(Item.Duration()), Item.Duration(), ReftimeToString(rtDuration), sizeStr);

			Playlist.emplace_back(Item);
		}

		// stn ss extension
		if (bFullInfoRead && stnssextPos && !Playlist.empty()) {
			SetPos(stnssextPos);

			for (auto& Item : Playlist) {
				SHORT lenght{ static_cast<SHORT>(ReadShort()) };
				const auto buf{ std::make_unique<BYTE[]>(lenght) };
				ReadBuffer(buf.get(), lenght);
				CGolombBuffer gb(buf.get(), lenght);

				const int Fixed_offset_during_PopUp_flag{ static_cast<int>(gb.BitRead(1)) };
				gb.BitRead(15); // reserved

				for (BYTE i{ 0U }; i < Item.m_num_video; ++i) {
					Stream s;

					// stream_entry
					BYTE slen{ static_cast<BYTE>(gb.ReadByte()) };
					gb.SkipBytes(3);
					s.m_PID = gb.ReadShort();
					slen -= 5;
					gb.SkipBytes(slen);

					// stream_attributes_ss
					slen = gb.ReadByte();
					s.m_Type = static_cast<PES_STREAM_TYPE>(gb.ReadByte());
					s.m_VideoFormat = static_cast<BDVM_VideoFormat>(gb.BitRead(4));
					s.m_FrameRate = static_cast<BDVM_FrameRate>(gb.BitRead(4));
					slen -= 2;
					gb.SkipBytes(slen);

					gb.BitRead(10); // reserved
					gb.BitRead(6);  // number_of_offset_sequences

					auto it { std::find_if(stn.m_Streams.cbegin(), stn.m_Streams.cend(), [&s](const Stream& stream) {
						return stream.m_PID == s.m_PID;
					})};
					if (it == stn.m_Streams.cend()) {
						stn.m_Streams.emplace_back(s);
					}
				}

				for (auto& id : Item.m_pg_offset_sequence_id) {
					id = gb.ReadByte();

					gb.BitRead(4); // reserved
					gb.BitRead(1); // dialog_region_offset_valid_flag
					const BYTE is_SS_PG{ static_cast<BYTE>(gb.BitRead(1)) };
					const BYTE is_top_AS_PG_textST{ static_cast<BYTE>(gb.BitRead(1)) };
					const BYTE is_bottom_AS_PG_textST{ static_cast<BYTE>(gb.BitRead(1)) };
					if (is_SS_PG) {
						// stream_entry left eye
						BYTE slen{ static_cast<BYTE>(gb.ReadByte()) };
						gb.SkipBytes(slen);

						// stream_entry right eye
						slen = gb.ReadByte();
						gb.SkipBytes(slen);

						gb.BitRead(8); // reserved
						gb.BitRead(8); // PG offset
					}

					if (is_top_AS_PG_textST) {
						// stream_entry
						const BYTE slen{ static_cast<BYTE>(gb.ReadByte()) };
						gb.SkipBytes(slen);

						gb.BitRead(8); // reserved
						gb.BitRead(8); // PG offset
					}

					if (is_bottom_AS_PG_textST) {
						// stream_entry
						const BYTE slen{ static_cast<BYTE>(gb.ReadByte()) };
						gb.SkipBytes(slen);

						gb.BitRead(8); // reserved
						gb.BitRead(8); // PG offset
					}
				}

				for (auto& id : Item.m_ig_offset_sequence_id) {
					if (Fixed_offset_during_PopUp_flag) {
						gb.ReadByte();
					} else {
						id = gb.ReadByte();
					}

					gb.BitRead(16); // IG_Plane_offset_during_BB_video
					gb.BitRead(7);  // reserved
					const BYTE is_SS_IG{ static_cast<BYTE>(gb.BitRead(1)) };
					if (is_SS_IG) {
						// stream_entry left eye
						BYTE slen{ static_cast<BYTE>(gb.ReadByte()) };
						gb.SkipBytes(slen);

						// stream_entry right eye
						slen = gb.ReadByte();
						gb.SkipBytes(slen);

						gb.ReadByte(); // reserved
						gb.ReadByte(); // PG offset
					}
				}
			}
		}

		CloseFile(S_OK);

		if (bFullInfoRead && !Playlist.empty()) {
			for (auto& Item : Playlist) {
				CString fname{ Item.m_strFileName };
				if (fname.Find(L".SSIF") > 0) {
					fname.Replace(L"\\STREAM\\SSIF\\", L"\\CLIPINF\\");
					fname.Replace(L".SSIF", L".CLPI");
				} else {
					fname.Replace(L"\\STREAM\\", L"\\CLIPINF\\");
					fname.Replace(L".M2TS", L".CLPI");
				}

				ReadInfo(fname, &Item.m_sps);
			}

			if (!ext_sub_paths.empty()) {
				for (auto& ext_sub : ext_sub_paths) {
					for (auto& extFileName : ext_sub.extFileNames) {
						CString fname{ extFileName };
						fname.Replace(L"\\STREAM\\", L"\\CLIPINF\\");
						fname.Replace(L".M2TS", L".CLPI");

						ReadInfo(fname);
					}
				}
			}
		}

		if (!stn.m_Streams.empty()) {
			for (const auto& stream : stn.m_Streams) {
				switch (stream.m_VideoFormat) {
					case BDVM_VideoFormat_480i:
					case BDVM_VideoFormat_480p:
						Playlist.m_max_video_res = std::max(Playlist.m_max_video_res, 480u);
						break;
					case BDVM_VideoFormat_576i:
					case BDVM_VideoFormat_576p:
						Playlist.m_max_video_res = std::max(Playlist.m_max_video_res, 576u);
						break;
					case BDVM_VideoFormat_720p:
						Playlist.m_max_video_res = std::max(Playlist.m_max_video_res, 720u);
						break;
					case BDVM_VideoFormat_1080i:
					case BDVM_VideoFormat_1080p:
						Playlist.m_max_video_res = std::max(Playlist.m_max_video_res, 1080u);
						break;
					case BDVM_VideoFormat_2160p:
						Playlist.m_max_video_res = std::max(Playlist.m_max_video_res, 2160u);
						break;
					default:
						break;
				}
			}
		}

		return Playlist.empty() ? E_FAIL : bDuplicate ? S_FALSE : S_OK;
	}

	return AmHresultFromWin32(::GetLastError());
}

[[nodiscard]] HRESULT CHdmvClipInfo::ReadChapters(const CString& strPlaylistFile, const CPlaylist& PlaylistItems, CPlaylistChapter& Chapters) {
	Chapters.clear();

	m_hFile = ::CreateFileW(strPlaylistFile, GENERIC_READ, dwShareMode, nullptr,
						  OPEN_EXISTING, dwFlagsAndAttributes, nullptr);
	if (m_hFile != INVALID_HANDLE_VALUE) {
		std::array<BYTE, 4U> Buff{};

		ReadBuffer(Buff.data(), 4);
		if (std::memcmp(Buff.data(), "MPLS", 4)) {
			return CloseFile(VFW_E_INVALID_FILE_FORMAT);
		}

		ReadBuffer(Buff.data(), 4);
		if (!CheckVer()) {
			return CloseFile(VFW_E_INVALID_FILE_FORMAT);
		}

		std::vector<REFERENCE_TIME> rtOffsets;
		rtOffsets.reserve(PlaylistItems.size());
		REFERENCE_TIME rtDuration{ 0 };

		for (const auto& Item : PlaylistItems) {
			rtOffsets.emplace_back(rtDuration - Item.m_rtIn);
			rtDuration += Item.Duration();
		}

		ReadDword();                        // PlayList_start_address
		const LONGLONG playlistPos{ static_cast<LONGLONG>(ReadDword()) }; // PlayListMark_start_address

		// PlayListMark()
		SetPos(playlistPos);
		ReadDword();                           // length
		const USHORT nMarkCount{ static_cast<USHORT>(ReadShort()) }; // number_of_PlayList_marks
		for (USHORT i{ 0U }; i < nMarkCount; ++i) {
			PlaylistChapter	Chapter;

			ReadByte();                                                          // reserved_for_future_use
			Chapter.m_nMarkType   = static_cast<PlaylistMarkType>(ReadByte());                // mark_type
			Chapter.m_nPlayItemId = ReadShort();                                 // ref_to_PlayItem_id
			if (Chapter.m_nPlayItemId >= static_cast<SHORT>(rtOffsets.size())) {
				break;
			}
			Chapter.m_rtTimestamp = static_cast<REFERENCE_TIME>(20000.0f * ReadDword() / 90)  // mark_time_stamp
								  + rtOffsets[Chapter.m_nPlayItemId];
			Chapter.m_nEntryPID   = ReadShort();                                 // entry_ES_PID
			Chapter.m_rtDuration  = static_cast<REFERENCE_TIME>(20000.0f * ReadDword() / 90); // duration

			if ((Chapter.m_rtTimestamp < 0) || (Chapter.m_rtTimestamp > rtDuration)) {
				continue;
			}

			Chapters.emplace_back(Chapter);
		}

		if (!Chapters.empty()) {
			CString tnmt_xml_file{ strPlaylistFile };
			tnmt_xml_file.Replace(L"\\PLAYLIST\\", L"\\META\\TN\\tnmt_eng_");
			tnmt_xml_file.Replace(L".mpls", L".xml");

			const HANDLE m_hXmlFile { ::CreateFileW(tnmt_xml_file, GENERIC_READ, dwShareMode, nullptr,
											OPEN_EXISTING, dwFlagsAndAttributes, nullptr)};
			if (m_hXmlFile != INVALID_HANDLE_VALUE) {
				LARGE_INTEGER size{};
				::GetFileSizeEx(m_hXmlFile, &size);
				if ((size.QuadPart > 0) && (size.QuadPart <= 10 * KILOBYTE)) {
					char* xmlUtf8{ new(std::nothrow) char[size.QuadPart + 1] };
					if (xmlUtf8) {
						DWORD dwRead;
						if (::ReadFile(m_hXmlFile, xmlUtf8, size.QuadPart, &dwRead, nullptr) && (dwRead == size.QuadPart)) {
							xmlUtf8[size.QuadPart] = '\0';
							const CString xml{ UTF8ToWStr(xmlUtf8) };
							delete [] xmlUtf8;

							if (!xml.IsEmpty()) {
								std::vector<CString> names;

								std::wcmatch match;
								const wchar_t* start{ xml.GetString() };
								const std::wregex regex(L"<name>([^<>\\n]+)</name>");
								while (std::regex_search(start, match, regex) && (match.size() == 2U)) {
									start = match[1].second;
									const CString name{ CString(match[1].first, match[1].length()) };
									names.emplace_back(name);
								}

								if (names.size() == Chapters.size()) {
									for (std::size_t i{ 0U }; i < Chapters.size(); ++i) {
										Chapters[i].m_strTitle = names[i];
									}
								}
							}
						}
					}
				}

				::CloseHandle(m_hXmlFile);
			}
		}

		return CloseFile(S_OK);
	}

	return AmHresultFromWin32(::GetLastError());
}

[[nodiscard]] HRESULT CHdmvClipInfo::FindMainMovie(const LPCWSTR strFolder, CString& strPlaylistFile, CPlaylist& Playlists) {
	HRESULT hr{ static_cast<HRESULT>(E_FAIL) };
	const CString strPath{strFolder};

	Playlists.clear();

	WIN32_FIND_DATA fd {0};
	const HANDLE hFind{ ::FindFirstFileW(strPath + L"\\PLAYLIST\\*.mpls", &fd) };
	if (hFind != INVALID_HANDLE_VALUE) {
		std::vector<CPlaylist> PlaylistArray;
		REFERENCE_TIME rtMax{ 0 }; // duration of the currently selected playlist
		REFERENCE_TIME rtCurrent;
		CString        strCurrentPlaylist;
		__int64        mpls_size_max{ 0 };
		unsigned       max_video_res{ 0U };
		unsigned       selected_stream_count{ 0U };
		// Some UHD discs contain several playlists for the same program (per-menu-language
		// subtitle defaults, reduced stream variants, ...). Such variants can differ in total
		// duration only by sub-millisecond PlayItem in/out rounding. Treat duration differences
		// below the tolerance as a tie and prefer the variant with more complete stream
		// declarations.
		const REFERENCE_TIME rtDurTolerance{ 100000 }; // 10 ms
		do {
			CPlaylist Playlist;
			strCurrentPlaylist = strPath + L"\\PLAYLIST\\" + fd.cFileName;
			// Main movie shouldn't have duplicate M2TS filename ...
			if (ReadPlaylist(strCurrentPlaylist, rtCurrent, Playlist) == S_OK) {
				unsigned stream_count{ 0U };
				for (const auto& item : Playlist) {
					stream_count += item.m_num_streams;
				}

				const REFERENCE_TIME durDiff{ (rtCurrent > rtMax) ? rtCurrent - rtMax : rtMax - rtCurrent };
				const bool bLonger{ static_cast<bool>(rtCurrent - rtMax > rtDurTolerance) };
				const bool bSimilar{ static_cast<bool>(durDiff <= rtDurTolerance) };
				const bool bSameRes{ static_cast<bool>(bSimilar && (Playlist.m_max_video_res == max_video_res)) };
				if ((bLonger && (Playlist.m_max_video_res >= max_video_res))
						|| (bSimilar && (Playlist.m_max_video_res > max_video_res))
						|| (bSameRes && (stream_count > selected_stream_count))
						|| (bSameRes && (stream_count == selected_stream_count) && (Playlist.m_mpls_size > mpls_size_max))
						|| (((rtCurrent < rtMax) && (rtCurrent >= rtMax / 2)) && (Playlist.m_max_video_res > max_video_res))) {
					rtMax                  = rtCurrent;
					mpls_size_max          = Playlist.m_mpls_size;
					max_video_res          = Playlist.m_max_video_res;
					selected_stream_count  = stream_count;
					strPlaylistFile        = strCurrentPlaylist;
					hr = S_OK;
				}

				if (rtCurrent >= 2 * UNITS) { // 2 seconds
					// Search duplicate playlists ...
					bool duplicate{ false };
					if (!Playlists.empty()) {
						for (const auto& item : PlaylistArray) {
							if (item.size() != Playlist.size()) {
								continue;
							}

							duplicate = true;
							for (std::size_t i{ 0U }; (i < item.size()) && duplicate; ++i) {
								if (item[i] == Playlist[i]) {
									continue;
								}

								duplicate = false;
							}

							if (duplicate) {
								duplicate = (item.m_mpls_size == Playlist.m_mpls_size);
							}
						}
					}
					if (duplicate) {
						continue;
					}

					PlaylistItem Item;
					Item.m_strFileName = strCurrentPlaylist;
					Item.m_rtOut       = rtCurrent;
					Item.m_SizeOut     = Playlist.m_mpls_size;
					Playlists.emplace_back(Item);

					PlaylistArray.emplace_back(Playlist);
				}
			}
		} while (::FindNextFileW(hFind, &fd));

		::FindClose(hFind);
	}

	if (Playlists.size() == 1U) {
		Playlists.clear();
	}

	return hr;
}
