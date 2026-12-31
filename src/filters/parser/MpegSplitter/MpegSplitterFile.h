/*
 * (C) 2003-2006 Gabest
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

#pragma once

#include <array>
#include <cstring>
#include <cstddef>


#include <map>
#include "../BaseSplitter/BaseSplitter.h"
#include "DSUtil/GolombBuffer.h"

#define NO_SUBTITLE_PID  WORD_MAX // Fake PID use for the "No subtitle" entry
#define NO_SUBTITLE_NAME L"No subtitle"

#define ISVALIDPID(pid)  (pid >= 0x1 && pid < 0x1fff)

enum MPEG_TYPES {
	mpeg_invalid,
	mpeg_ps,
	mpeg_ts,
	mpeg_pva
};

class CMpegSplitterFile : public CBaseSplitterFileEx
{
	std::map<WORD, BYTE> m_pid2pes;

	std::map<DWORD, seqhdr> mpeg_streams;

	struct avc_data {
		avchdr h;
		std::vector<BYTE> pData;
	};
	std::map<DWORD, avc_data> avc_streams;

	struct hevc_data {
		hevchdr h;
		std::vector<BYTE> pData;
	};
	std::map<DWORD, hevc_data> hevc_streams;

	struct vvc_data {
		vvchdr h;
		std::vector<BYTE> pData;
	};
	std::map<DWORD, vvc_data> vvc_streams;

	struct dtshd_data {
		dtshdr h;
		std::vector<BYTE> pData;
	};
	std::map<DWORD, dtshd_data> dtshd_streams;

	template<class T, BYTE validCount = 5U>
	class CValidStream {
		BYTE m_nValidStream{ 0U };
		T m_val{};
	public:
		void Handle(const T& val) {
			if (m_val == val) {
				++m_nValidStream;
			} else {
				m_nValidStream = 0;
				std::memcpy(&m_val, &val, sizeof(val));
			}
		}
		[[nodiscard]] const constexpr bool IsValid() const   noexcept { return m_nValidStream >= validCount; }
	};

	std::map<DWORD, CValidStream<latm_aachdr, 2>> m_aaclatmValid;
	std::map<DWORD, CValidStream<aachdr>>         m_aacValid;
	std::map<DWORD, CValidStream<ac3hdr>>         m_ac3Valid;
	std::map<DWORD, CValidStream<ac4hdr>>         m_ac4Valid;
	std::map<DWORD, CValidStream<mpahdr>>         m_mpaValid;

	std::vector<WORD> m_ignore_pids;

	BOOL m_bOpeningCompleted;

	[[nodiscard]] HRESULT Init(IAsyncReader* const pAsyncReader);

	BOOL m_bIMKH_CCTV;

	using SyncPoints = std::vector<SyncPoint>;
	std::map<DWORD, SyncPoints> m_SyncPoints;

	int m_tslen{ 0 }; // transport stream packet length (188 or 192 bytes, auto-detected)

public:
	REFERENCE_TIME m_rtPTSOffset{ 0 };

	struct pshdr {
		mpeg_t type;
		UINT64 scr, bitrate;
	};

	struct pssyshdr {
		DWORD rate_bound;
		BYTE video_bound, audio_bound;
		bool fixed_rate, csps;
		bool sys_video_loc_flag, sys_audio_loc_flag;
	};

	struct peshdr {
		WORD len;

		BYTE type:2, fpts:1, fdts:1;
		REFERENCE_TIME pts, dts;

		// mpeg1 stuff
		UINT64 std_buff_size;

		// mpeg2 stuff
		BYTE scrambling:2, priority:1, alignment:1, copyright:1, original:1;
		BYTE escr:1, esrate:1, dsmtrickmode:1, morecopyright:1, crc:1, extension:1;
		BYTE hdrlen;

		BYTE id_ext;

		explicit peshdr() {
			std::memset(this, 0, sizeof(*this));
		}
	};

	// http://multimedia.cx/mirror/av_format_v1.pdf
	struct pvahdr
	{
		WORD sync; // 'VA'
		BYTE streamid; // 1 - video, 2 - audio
		BYTE counter;
		BYTE res1; // 0x55
		BYTE res2:3;
		BYTE fpts:1;
		BYTE postbytes:2;
		BYTE prebytes:2;
		WORD length;
		REFERENCE_TIME pts;

		__int64 hdrpos;
	};

	struct trhdr
	{
		__int64 PCR;
		__int64 next;
		int bytes;
		WORD pid:13;
		BYTE sync; // 0x47
		BYTE error:1;
		BYTE payloadstart:1;
		BYTE transportpriority:1;
		BYTE scrambling:2;
		BYTE adapfield:1;
		BYTE payload:1;
		BYTE counter:4;
		// if adapfield set
		BYTE length;
		BYTE discontinuity:1;
		BYTE randomaccess:1;
		BYTE priority:1;
		BYTE fPCR:1;
		BYTE OPCR:1;
		BYTE splicingpoint:1;
		BYTE privatedata:1;
		BYTE extension:1;

		__int64 hdrpos;
		// TODO: add more fields here when the flags above are set (they aren't very interesting...)
	};

	bool ReadPS(pshdr& h);              // program stream header
	bool ReadPSS(pssyshdr& h);          // program stream system header

	bool ReadPES(peshdr& h, const BYTE code, const WORD pid = 0U); // packetized elementary stream

	bool ReadPVA(pvahdr& h, const bool fSync = true);

	bool ReadTR(trhdr& h, const bool fSync = true);

	enum stream_codec {
		NONE,
		H264,
		MVC,
		HEVC,
		HEVC_DV_SECONDARY,
		MPEG,
		VC1,
		OPUS,
		DIRAC,
		AC3,
		EAC3,
		AAC_RAW,
		DTS,
		ARIB,
		PGS,
		DVB,
		TELETEXT,
		DVDAudio,
		MLP,
		DVDLPCM,
		MPEG4Video,
		AC4,
		AES3,
		AVS3,
		VVC,
		AV1
	};

	enum stream_type {
		video,
		audio,
		subpic,
		stereo,
		unknown
	};

	bool m_bIsBD;
	CHdmvClipInfo &m_ClipInfo;
	CMpegSplitterFile(IAsyncReader* const pAsyncReader, HRESULT& hr, CHdmvClipInfo &ClipInfo, const bool bIsBD, const bool ForcedSub, const int AC3CoreOnly, const bool SubEmptyPin, const bool bSupportMVCExtension);

	BOOL CheckKeyFrame(std::vector<BYTE>& pData, const stream_codec codec);
	[[nodiscard]] REFERENCE_TIME NextPTS(const DWORD TrackNum, const stream_codec codec, __int64& nextPos, const BOOL bKeyFrameOnly = FALSE, const REFERENCE_TIME rtLimit = _I64_MAX);

	MPEG_TYPES m_type;

	BOOL m_bPESPTSPresent;

	__int64 m_rate; // byte/sec

	int m_AC3CoreOnly;
	bool m_ForcedSub, m_SubEmptyPin, m_bSupportMVCExtension;

	REFERENCE_TIME m_rtMin;
	REFERENCE_TIME m_rtMax;

	__int64 m_posMin;

	using ISO_639_codes = std::array<char, 64U>;

	struct stream {
		CMediaType mt;
		std::vector<CMediaType> mts;

		WORD pid{ 0U };
		BYTE pesid{ 0U };
		BYTE ps1id{ 0U };

		WORD tlxPage{ 0U };

		ISO_639_codes iso_639_codes{};

		struct {
			bool bDTSCore{ false };
			bool bDTSHD{ false };
		} dts;

		stream_codec codec{ stream_codec::NONE };
		bool bParseEAC3SubStream{ false };

		[[nodiscard]] operator DWORD() const {
			return pid ? pid : ((pesid << 8) | ps1id);
		}

		bool operator == (const stream& s) const {
			return static_cast<DWORD>(*this) == static_cast<DWORD>(s);
		}

		bool operator < (const stream& s) const {
			return static_cast<DWORD>(*this) < static_cast<DWORD>(s);
		}
	};

	class CStreamList : public std::list<stream> {
	public:
		void Insert(const stream& s) {
			emplace_back(s);
			sort();
		}

		[[nodiscard]] const stream* GetStream(const DWORD pid) const   {
			const auto it{ std::find(cbegin(), cend(), pid) };
			return (it != cend()) ? &(*it) : nullptr;
		}

		[[nodiscard]] const bool Find(const stream& s) const   {
			return (std::find(cbegin(), cend(), s) != cend());
		}

		[[nodiscard]] const bool Find(const WORD pid) const   {
			return (std::find(cbegin(), cend(), pid) != cend());
		}

		[[nodiscard]] static const CString ToString(const int type) {
			return
				type == video  ? L"Video" :
				type == audio  ? L"Audio" :
				type == subpic ? L"Subtitle" :
				type == stereo ? L"Stereo" :
								 L"Unknown";
		}
	};

	using CStreamsList = CStreamList[unknown];
	CStreamsList m_streams;

	void SearchStreams(const __int64 start, const __int64 stop, const DWORD msTimeOut = INFINITE);
	[[nodiscard]] DWORD AddStream(const WORD pid, const BYTE pesid, const BYTE ext_id, const DWORD len, const BOOL bAddStream = TRUE);
	void AddHdmvPGStream(const WORD pid, const LPCSTR language_code);
	[[nodiscard]] CMpegSplitterFile::CStreamList* GetMasterStream();
	[[nodiscard]] bool IsHdmv() const {
		return m_ClipInfo.IsHdmv();
	};

	// program map table - mpeg-ts
	struct program {
		WORD program_number{ 0U };
		struct stream {
			WORD		 pid{ 0U };
			PES_STREAM_TYPE type{ PES_STREAM_TYPE::INVALID };
		};
		std::vector<stream> streams;

		CString name;

		[[nodiscard]] std::size_t streamCount(const CStreamsList& s) const   {
			std::size_t cnt{ 0U };
			for (const auto& stream : streams) {
				for (int type{ static_cast<int>(stream_type::video) }; type <= stream_type::subpic; ++type) {
					if (s[type].Find(stream.pid)) {
						++cnt;
						break;
					}
				}
			}

			return cnt;
		}

		[[nodiscard]] bool streamFind(const WORD pid, int* const pStream = nullptr) const {
			for (std::size_t i{ 0U }; i < streams.size(); ++i) {
				if (streams[i].pid == pid) {
					if (pStream) {
						*pStream = i;
					}
					return true;
				}
			}

			return false;
		}
	};

	class CPrograms : public std::map<WORD, program>
	{
		CStreamsList& _s;
	public:
		explicit CPrograms(CStreamsList& sList)
			: _s{sList} {}

		[[nodiscard]] std::size_t GetValidCount() const {
			std::size_t cnt{ 0U };
			for (const auto& [_, _program] : *this) {
				if (_program.streamCount(_s)) {
					++cnt;
				}
			}

			return cnt;
		}

		[[nodiscard]] program* FindProgram(const WORD program_number) {
			for (auto& [_, _program] : *this) {
				if (_program.program_number == program_number) {
					return &_program;
				}
			}

			return nullptr;
		}
	} m_programs;

	struct programData {
		BYTE table_id{ 0U };
		int section_length{ 0 };
		BYTE crc_size{ 0U };
		bool bFinished{ false };
		std::vector<BYTE> pData;

		void Finish() {
			table_id       = 0;
			section_length = 0;
			crc_size       = 0;
			bFinished      = true;
			pData.clear();
		}

		[[nodiscard]] bool IsFull() const { return !pData.empty() && (pData.size() == section_length); }
	};
	std::map<WORD, programData> m_ProgramData;

	void SearchPrograms(const __int64 start, const __int64 stop);
	void ReadPrograms(const trhdr& h);
	void ReadPAT(std::vector<BYTE>& pData);
	void ReadPMT(std::vector<BYTE>& pData, const WORD pid);
	void ReadSDT(std::vector<BYTE>& pData);
	void ReadVCT(std::vector<BYTE>& pData, const BYTE table_id);

	[[nodiscard]] const program* FindProgram(const WORD pid, int* const pStream = nullptr, const CHdmvClipInfo::Stream** const pClipInfo = nullptr) const;

	// program stream map - mpeg-ps
	std::array<PES_STREAM_TYPE, 256U> m_psm{};
	void UpdatePSM();

	[[nodiscard]] bool GetStreamType(const WORD pid, PES_STREAM_TYPE& stream_type) const;

	struct teletextPage {
		bool bSubtitle{ false };
		WORD page{ 0U };
		ISO_639_codes iso_639_codes{};

		bool operator == (const teletextPage& tlxPage) const {
			return ((page == tlxPage.page)
				&& (bSubtitle == tlxPage.bSubtitle)
				&& !std::strcmp(iso_639_codes.data(), tlxPage.iso_639_codes.data()));
		}
	};
	using teletextPages = std::vector<teletextPage>;

	struct streamData {
		struct {
			ISO_639_codes iso_639_codes{};
			std::vector<BYTE> extraData;
			teletextPages tlxPages;
		} pmt;

		BOOL         usePTS{ static_cast<BOOL>(FALSE) };
		stream_codec codec{ stream_codec::NONE };

		REFERENCE_TIME rtStreamStart{ 0 };
	};
	std::map<DWORD, streamData> m_streamData;

	std::vector<program::stream> m_pmt_streams;

	int m_pix_fmt{ -1 };
};
