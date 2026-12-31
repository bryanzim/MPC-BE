/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2017 see Authors.txt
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

#include <cstdint>


#include <stdint.h>

class CIfo
{
public:
	explicit CIfo();

	[[nodiscard]] bool OpenFile(const LPCWSTR strFile);
	[[nodiscard]] bool SaveFile(const LPCWSTR strFile);
	[[nodiscard]] bool RemoveUOPs();

	~CIfo(void);

private :
#pragma pack(push, 1)
	struct pgci_sub_t {
		std::uint16_t id    : 16; // Language
		std::uint16_t       : 16; // don't know
		std::uint32_t start : 32; // Start of unit
	};

	struct dvd_time_t {
		std::uint8_t hour;
		std::uint8_t minute;
		std::uint8_t second;
		std::uint8_t frame_u; // The two high bits are the frame rate.
	};

	using command_data_t = std::uint8_t[8];
#define COMMAND_DATA_SIZE 8

	struct pgc_command_tbl_t { // PGC Command Table
		std::uint16_t nr_of_pre;
		std::uint16_t nr_of_post;
		std::uint16_t nr_of_cell;
		std::uint16_t tbl_len;
		command_data_t *pre_commands;
		command_data_t *post_commands;
		command_data_t *cell_commands;
	};
#define PGC_COMMAND_TBL_SIZE 8

	using pgc_program_map_t = std::uint8_t;

	struct ifo_pgci_caddr_t { // Cell Playback Information
		std::uint8_t chain_info:8; // 0x5e 0xde(2 angles, no overlay), 0x5f 0x9f 0x9f 0xdf(4 angles overlay), 0x2 0xa 0x8(1 angle)
		std::uint8_t foo;          // parental control ??
		std::uint8_t still_time;
		std::uint8_t cell_cmd;

		dvd_time_t playback_time;
		std::uint32_t vobu_start;  // 1st vobu start
		std::uint32_t ilvu_end;
		std::uint32_t vobu_last_start;
		std::uint32_t vobu_last_end;
	};

	struct ifo_pgc_cpos_t { // Cell Position Information
		std::uint16_t vob_id  : 16; // Video Object Identifier
		std::uint8_t  foo     : 8;  // Unknown
		std::uint8_t  cell_id : 8;  // Cell Identifier
	};

#ifndef CLUT_T
#define CLUT_T

	struct clut_t { // CLUT == Color LookUp Table
		std::uint8_t foo : 8;    // UNKNOWN: 0x00?
		std::uint8_t y   : 8;
		std::uint8_t cr  : 8;
		std::uint8_t cb  : 8;
	};
#endif

	struct audio_status_t { // Audio Status
#if BYTE_ORDER == BIG_ENDIAN
		std::uint8_t available : 1;
		std::uint8_t link      : 7;
#else
		std::uint8_t link      : 7;
		std::uint8_t available : 1;
#endif
		std::uint8_t foo       : 8; // UNKNOWN
	};

	struct subp_status_t { // Subpicture status
#if BYTE_ORDER == BIG_ENDIAN
		std::uint8_t available : 1;
		std::uint8_t format4_3 : 7;
#else
		std::uint8_t format4_3 : 7;
		std::uint8_t available : 1;
#endif
		std::uint8_t wide      : 8;
		std::uint8_t letter    : 8;
		std::uint8_t pan       : 8;
	};

	struct pgc_t { // Program Chain Information
		std::uint16_t zero_1;
		std::uint8_t  nr_of_programs;
		std::uint8_t  nr_of_cells;
		dvd_time_t playback_time;
		std::uint32_t prohibited_ops;    // New type?
		audio_status_t audio_status[8];
		subp_status_t subp_status[32];
		std::uint16_t next_pgc_nr;
		std::uint16_t prev_pgc_nr;
		std::uint16_t goup_pgc_nr;
		std::uint8_t  still_time;
		std::uint8_t  pg_playback_mode;
		clut_t   clut[16];
		std::uint16_t pgc_command_tbl_offset;
		std::uint16_t pgc_program_map_offset;
		std::uint16_t cell_playback_tbl_offset;
		std::uint16_t cell_position_tbl_offset;
		pgc_command_tbl_t *pgc_command_tbl;
		pgc_program_map_t *pgc_program_map;
		ifo_pgci_caddr_t  *cell_playback_tbl;
		ifo_pgc_cpos_t    *cell_position_tbl;
	};
#define PGC_SIZE 236

	struct ifo_hdr_t {
		std::uint16_t num : 16; // number of entries
		std::uint16_t     : 16; // UNKNOWN
		std::uint32_t len : 32; // length of table
	};

	struct lu_sub_t {
#if BYTE_ORDER == BIG_ENDIAN
		std::uint16_t foo1   : 4;  // don't know
		std::uint8_t menu_id : 4;  // 0=off, 3=root, 4=spu, 5=audio, 6=angle, 7=ptt
#else
		std::uint8_t menu_id : 4;  // 0=off, 3=root, 4=spu, 5=audio, 6=angle, 7=ptt
		std::uint16_t foo1   : 4;  // don't know
#endif
		std::uint16_t foo2   : 8;  // don't know
		std::uint16_t bar    : 16; // don't know
		std::uint32_t start  : 32; // Start of unit
	};
#pragma pack(pop)

	BYTE*       m_pBuffer;
	DWORD       m_dwSize;

	ifo_hdr_t*  m_pPGCI;
	ifo_hdr_t*  m_pPGCIT;

	[[nodiscard]] bool IsVTS() const;
	[[nodiscard]] bool IsVMG() const;

	[[nodiscard]] pgc_t* GetFirstPGC() const;
	[[nodiscard]] pgc_t* GetPGCI(const int title, const ifo_hdr_t* const hdr) const;
	[[nodiscard]] int GetMiscPGCI(ifo_hdr_t* const hdr, const int title, std::uint8_t** const ptr) const;
	void RemovePgciUOPs(std::uint8_t* const ptr);
};
