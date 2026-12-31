/*
 * (C) 2011-2026 see Authors.txt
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

#include <cstring>
#include <cstdint>


#include <MMReg.h>

#define AC3_SYNCWORD                 0x770B
#define AC3_SYNCWORD_LE              0x0B77
#define AAC_ADTS_SYNCWORD            0xF0FF
#define AAC_LATM_SYNCWORD             0x2B7

#define MPA_SYNCWORD                 0xE0FF

#define TRUEHD_SYNCWORD          0xBA6F72F8
#define MLP_SYNCWORD             0xBB6F72F8

#define IEC61937_SYNCWORD        0x4E1FF872

#define DTS_SYNCWORD_CORE_BE     0x0180FE7F
#define DTS_SYNCWORD_CORE_LE     0x80017FFE
#define DTS_SYNCWORD_CORE_14B_BE 0x00E8FF1F
#define DTS_SYNCWORD_CORE_14B_LE 0xE8001FFF
#define DTS_SYNCWORD_SUBSTREAM   0x25205864

#define AC4_SYNC_WORD                0xAC40  /* 16 sync bits without CRC */
#define AC4_SYNC_WORD_CRC            0xAC41  /* 16 sync bits with    CRC */

#define EAC3_FRAME_TYPE_INDEPENDENT 0
#define EAC3_FRAME_TYPE_DEPENDENT   1
#define EAC3_FRAME_TYPE_AC3_CONVERT 2
#define EAC3_FRAME_TYPE_RESERVED    3

#define DCA_PROFILE_HD_HRA        0x01 // High Resolution Audio
#define DCA_PROFILE_HD_MA         0x02 // Master Audio
#define DCA_PROFILE_EXPRESS       0x03 // Express
#define DCA_PROFILE_HD_MA_X       0x04 // Master Audio + DTS:X
#define DCA_PROFILE_HD_MA_X_IMAX  0x05 // Master Audio + DTS:X IMAX
#define DCA_PROFILE_HD_HRA_X      0x06 // High Resolution Audio + DTS:X
#define DCA_PROFILE_HD_HRA_X_IMAX 0x07 // High Resolution Audio + DTS:X IMAX

enum {
	IEC61937_AC3                = 0x01,          ///< AC-3 data
	IEC61937_MPEG1_LAYER1       = 0x04,          ///< MPEG-1 layer 1
	IEC61937_MPEG1_LAYER23      = 0x05,          ///< MPEG-1 layer 2 or 3 data or MPEG-2 without extension
	IEC61937_MPEG2_EXT          = 0x06,          ///< MPEG-2 data with extension
	IEC61937_MPEG2_AAC          = 0x07,          ///< MPEG-2 AAC ADTS
	IEC61937_MPEG2_LAYER1_LSF   = 0x08,          ///< MPEG-2, layer-1 low sampling frequency
	IEC61937_MPEG2_LAYER2_LSF   = 0x09,          ///< MPEG-2, layer-2 low sampling frequency
	IEC61937_MPEG2_LAYER3_LSF   = 0x0A,          ///< MPEG-2, layer-3 low sampling frequency
	IEC61937_DTS1               = 0x0B,          ///< DTS type I   (512 samples)
	IEC61937_DTS2               = 0x0C,          ///< DTS type II  (1024 samples)
	IEC61937_DTS3               = 0x0D,          ///< DTS type III (2048 samples)
	IEC61937_ATRAC              = 0x0E,          ///< Atrac data
	IEC61937_ATRAC3             = 0x0F,          ///< Atrac 3 data
	IEC61937_ATRACX             = 0x10,          ///< Atrac 3 plus data
	IEC61937_DTSHD              = 0x11,          ///< DTS HD data
	IEC61937_WMAPRO             = 0x12,          ///< WMA 9 Professional data
	IEC61937_MPEG2_AAC_LSF_2048 = 0x13,          ///< MPEG-2 AAC ADTS half-rate low sampling frequency
	IEC61937_MPEG2_AAC_LSF_4096 = 0x13 | 0x20,   ///< MPEG-2 AAC ADTS quarter-rate low sampling frequency
	IEC61937_EAC3               = 0x15,          ///< E-AC-3 data
	IEC61937_TRUEHD             = 0x16,          ///< TrueHD data
};

[[nodiscard]] DWORD GetDefChannelMask(const WORD nChannels);
[[nodiscard]] DWORD GetVorbisChannelMask(const WORD nChannels);

struct audioframe_t {
	int size{};
	int samplerate{};
	int channels{};
	int samples{};
	int param1{};
	int param2{};
	int param3{};

	void Empty() {
		std::memset(this, 0, sizeof(*this));
	}
};

[[nodiscard]] int CalcBitrate(const audioframe_t& audioframe);

// need >= 8 bytes
[[nodiscard]] int ParseAC3IEC61937Header(const BYTE* const buf);

// need >= 4 bytes, param1 = bitrate, param2 = MP3 flag
[[nodiscard]] int ParseMPAHeader(const BYTE* const buf, audioframe_t* const audioframe = nullptr);

// need >= 4 bytes
[[nodiscard]] int ParseMPEG1Header(const BYTE* const buf, MPEG1WAVEFORMAT* const mpeg1wf);

// need >= 4 bytes
[[nodiscard]] int ParseMP3Header(const BYTE* const buf, MPEGLAYER3WAVEFORMAT* const mp3wf);

// need >= 7 bytes, param1 = bitrate
[[nodiscard]] int ParseAC3Header(const BYTE* const buf, audioframe_t* const audioframe = nullptr);

// need >= 6 bytes, param1 = eac3 frame type, param2 = Atmos flag
[[nodiscard]] int ParseEAC3Header(const BYTE* const buf, audioframe_t* const audioframe = nullptr, const int buffsize = 0);

void ParseEAC3HeaderForAtmosDetect(const BYTE* const buf, const int buffsize,
								   const int frame_type, const int fscod, const int num_blocks, const int acmod, const int lfeon,
								   bool& atmos_flag);

// need >= 22 bytes, param1 = bitdepth, param2 = TrueHD flag, param3 = TrueHD Atmos flag
[[nodiscard]] int ParseMLPHeader(const BYTE* const buf, audioframe_t* const audioframe = nullptr);

// need >= 10 bytes, param2 = x96k extension flag
[[nodiscard]] int ParseDTSHeader(const BYTE* const buf, audioframe_t* const audioframe = nullptr);

// need >= 40 bytes, param1 = bitdepth, param2 = profile
[[nodiscard]] int ParseDTSHDHeader(const BYTE* const buf, const int buffsize = 0, audioframe_t* const audioframe = nullptr);

// need >= 4 bytes, param1 = bitdepth, param2 = bytes per frame
[[nodiscard]] int ParseHdmvLPCMHeader(const BYTE* const buf, audioframe_t* const audioframe = nullptr);
[[nodiscard]] LPCWSTR GetDTSHDDescription(const BYTE profile);

// need >= 7 bytes, param1 = header size, param2 = MPEG-4 Audio Object Type
[[nodiscard]] int ParseADTSAACHeader(const BYTE* const buf, audioframe_t* const audioframe = nullptr);

int ParseAACLatmHeader(const BYTE* const buf, const int len, audioframe_t* const audioframe = nullptr, std::vector<BYTE>* const extra = nullptr);

// need >= 8 bytes, param1 = Object coding (currently not supported in decoder)
[[nodiscard]] std::uint32_t ParseAC4Header(const BYTE* const buf, const int len, audioframe_t* const audioframe = nullptr);
