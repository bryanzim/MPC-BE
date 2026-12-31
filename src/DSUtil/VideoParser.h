/*
 * (C) 2012-2025 see Authors.txt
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
#include <cstdint>
#include <cstddef>
#include <cstring>


#include <basestruct.h>

static const std::array<std::array<byte, 2U>, 17U> pixel_aspect{{
	{{  0,   1 }},
	{{  1,   1 }},
	{{ 12,  11 }},
	{{ 10,  11 }},
	{{ 16,  11 }},
	{{ 40,  33 }},
	{{ 24,  11 }},
	{{ 20,  11 }},
	{{ 32,  11 }},
	{{ 80,  33 }},
	{{ 18,  11 }},
	{{ 15,  11 }},
	{{ 64,  33 }},
	{{ 160, 99 }},
	{{  4,   3 }},
	{{  3,   2 }},
	{{  2,   1 }},
}};

struct timing {
	UINT32 num_units_in_tick;
	UINT32 time_scale;
};
struct vc_params_t {
	LONG width, height;

	DWORD profile, level;
	DWORD nal_length_size;

	BOOL interlaced;

	timing vps_timing;
	timing vui_timing;

	REFERENCE_TIME AvgTimePerFrame;

	fraction_t sar;

	void clear() {
		std::memset(this, 0, sizeof(*this));
	}
};

struct vc_params_vvc_t : public vc_params_t {
	timing sps_timing;

	std::uint8_t sps_chroma_format_idc;
	std::uint16_t sps_pic_width_max_in_luma_samples;
	std::uint16_t sps_pic_height_max_in_luma_samples;
	std::uint8_t sps_log2_min_luma_coding_block_size_minus2;
	std::uint8_t sps_res_change_in_clvs_allowed_flag;
	std::uint8_t	sps_log2_ctu_size_minus5;
	std::uint8_t sps_ref_wraparound_enabled_flag;
	std::uint16_t sps_conf_win_left_offset;
	std::uint16_t sps_conf_win_right_offset;
	std::uint16_t sps_conf_win_top_offset;
	std::uint16_t sps_conf_win_bottom_offset;
};

[[nodiscard]] bool ParseDiracHeader(const BYTE* const data, const int size, vc_params_t& params);

namespace AVCParser {
	[[nodiscard]] bool ParseSequenceParameterSet(const BYTE* const data, const int size, vc_params_t& params);
} // namespace AVCParser

namespace HEVCParser {
	void CreateSequenceHeaderAVC(const BYTE* const data, const int size, DWORD* const dwSequenceHeader, DWORD& cbSequenceHeader);
	void CreateSequenceHeaderHEVC(const BYTE* const data, const int size, DWORD* const dwSequenceHeader, DWORD& cbSequenceHeader);

	[[nodiscard]] bool ParseSequenceParameterSet(const BYTE* const data, const int size, vc_params_t& params);
	[[nodiscard]] bool ParseVideoParameterSet(const BYTE* const data, const int size, vc_params_t& params);

	[[nodiscard]] bool ParseAVCDecoderConfigurationRecord(const BYTE* const data, const int size, vc_params_t& params, const int flv_hm = 0);
	[[nodiscard]] bool ParseHEVCDecoderConfigurationRecord(const BYTE* const data, const int size, vc_params_t& params, const bool parseSPS);

	bool ReconstructHEVCDecoderConfigurationRecord(const BYTE* const raw_data, const std::size_t raw_size, const int nal_length_size,
												   const BYTE* const record_data, const std::size_t record_size,
												   std::vector<BYTE>& new_record);
} // namespace HEVCParser

namespace AV1Parser {
	inline enum AV1_OBU_Type {
		// 0 reserved.
		AV1_OBU_SEQUENCE_HEADER = 1,
		AV1_OBU_TEMPORAL_DELIMITER = 2,
		AV1_OBU_FRAME_HEADER = 3,
		AV1_OBU_TILE_GROUP = 4,
		AV1_OBU_METADATA = 5,
		AV1_OBU_FRAME = 6,
		AV1_OBU_REDUNDANT_FRAME_HEADER = 7,
		AV1_OBU_TILE_LIST = 8,
		// 9-14 reserved.
		AV1_OBU_PADDING = 15,
	} AV1_OBU_Type;

	constexpr auto MAX_OBU_HEADER_SIZE{ 2 + 8 };

	struct AV1SequenceParameters {
		std::uint8_t profile{ 0U };
		std::uint8_t level{ 0U };
		std::uint8_t tier{ 0U };
		std::uint8_t bitdepth{ 0U };
		std::uint8_t monochrome{ 0U };
		std::uint8_t chroma_subsampling_x{ 0U };
		std::uint8_t chroma_subsampling_y{ 0U };
		std::uint8_t chroma_sample_position{ 0U };
		std::uint8_t color_description_present_flag{ 0U };
		std::uint8_t color_primaries{ 0U };
		std::uint8_t transfer_characteristics{ 0U };
		std::uint8_t matrix_coefficients{ 0U };
		std::uint8_t color_range{ 0U };
		std::uint32_t width{ 0U };
		std::uint32_t height{ 0U };
	};

	[[nodiscard]] std::int64_t ParseOBUHeaderSize(const BYTE* const buf, const int buf_size, std::uint8_t& obu_type);
	bool ParseOBU(const BYTE* const data, const int size, AV1SequenceParameters& seq_params, std::vector<std::uint8_t>& obu_sequence_header);
} // namespace AV1Parser

namespace AVS3Parser {
	struct AVS3SequenceHeader {
		std::uint8_t profile{ 0U };
		std::uint8_t bitdepth{ 0U };
		std::uint32_t width{ 0U };
		std::uint32_t height{ 0U };

		REFERENCE_TIME AvgTimePerFrame{ 0 };
	};

	[[nodiscard]] bool ParseSequenceHeader(const BYTE* const data, const int size, AVS3SequenceHeader& seq_header);
} // namespace AVS3Parser

namespace VVCParser {
	[[nodiscard]] bool ParseSequenceParameterSet(const BYTE* const data, const int size, vc_params_vvc_t& params);
	[[nodiscard]] bool ParsePictureParameterSet(const BYTE* const data, const int size, vc_params_vvc_t& params);
} // namespace VVCParser
