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

#pragma once

#include <array>
#include <cstring>


#include "BaseSub.h"

class CGolombBuffer;

class CDVBSub : public CBaseSub
{
public:
	explicit CDVBSub();
	~CDVBSub();

	[[nodiscard]] virtual HRESULT ParseSample(BYTE* const pData, const long nLen, const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop);
	[[nodiscard]] virtual HRESULT Render(SubPicDesc& spd, const REFERENCE_TIME rt, RECT& bbox);
	[[nodiscard]] virtual HRESULT GetTextureSize(const POSITION pos, SIZE& MaxTextureSize, SIZE& VideoSize, POINT& VideoTopLeft) const;
	[[nodiscard]] virtual POSITION GetStartPosition(const REFERENCE_TIME rt, const double fps, const bool CleanOld = false);
	[[nodiscard]] virtual POSITION GetNext(const POSITION pos) const;
	[[nodiscard]] virtual REFERENCE_TIME GetStart(const POSITION nPos) const;
	[[nodiscard]] virtual REFERENCE_TIME GetStop(const POSITION nPos) const;
	virtual void Reset();
	virtual	void CleanOld(const REFERENCE_TIME rt);
	[[nodiscard]] virtual HRESULT EndOfStream();

	// EN 300-743, table 2
	enum DVB_SEGMENT_TYPE {
		NO_SEGMENT			= 0xFFFF,
		PAGE				= 0x10,
		REGION				= 0x11,
		CLUT				= 0x12,
		OBJECT				= 0x13,
		DISPLAY				= 0x14,
		END_OF_DISPLAY		= 0x80
	};

	[[nodiscard]] const CString GetSegmentType(const DVB_SEGMENT_TYPE SegmentType) const {
		switch (SegmentType) {
			case NO_SEGMENT:
				return L"NO_SEGMENT";
			case PAGE:
				return L"PAGE";
			case REGION:
				return L"REGION";
			case CLUT:
				return L"CLUT";
			case OBJECT:
				return L"OBJECT";
			case DISPLAY:
				return L"DISPLAY";
			case END_OF_DISPLAY:
				return L"END_OF_DISPLAY";
			default:
				return L"UNKNOWN_SEGMENT";
		}
	}

	// EN 300-743, table 6
	enum DVB_OBJECT_TYPE {
		OT_BASIC_BITMAP			= 0x00,
		OT_BASIC_CHAR			= 0x01,
		OT_COMPOSITE_STRING		= 0x02
	};

	enum DVB_PAGE_STATE {
		DPS_NORMAL				= 0x00,
		DPS_ACQUISITION			= 0x01,
		DPS_MODE_CHANGE			= 0x02,
		DPS_RESERVED			= 0x03
	};

	struct DVB_CLUT {
		BYTE		 id{ 0U };
		BYTE		 version_number{ 0U };
		BYTE		 size{ 0U };
		std::array<HDMV_PALETTE, 256U> palette{};

		explicit DVB_CLUT() {
			std::memset(palette.data(), 0, sizeof(palette));
		}
	};

	struct DVB_DISPLAY {
		BYTE version_number{ 0U };
		BYTE display_window_flag{ 0U };
		SHORT width{ 720 };
		SHORT height{ 576 };
		SHORT horizontal_position_minimun{ 0 };
		SHORT horizontal_position_maximum{ 0 };
		SHORT vertical_position_minimun{ 0 };
		SHORT vertical_position_maximum{ 0 };
	};

	struct DVB_OBJECT {
		SHORT object_id{ 0xFF };
		BYTE object_type{ 0U };
		BYTE object_provider_flag{ 0U };
		SHORT object_horizontal_position{ 0 };
		SHORT object_vertical_position{ 0 };
		BYTE foreground_pixel_code{ 0U };
		BYTE background_pixel_code{ 0U };
	};

	struct DVB_REGION_POS {
		BYTE id{ 0U };
		WORD horizAddr{ 0U };
		WORD vertAddr{ 0U };
	};

	struct DVB_REGION {
		BYTE id{ 0U };
		BYTE version_number{ 0U };
		BYTE fill_flag{ 0U };
		WORD width{ 0U };
		WORD height{ 0U };
		BYTE level_of_compatibility{ 0U };
		BYTE depth{ 0U };
		BYTE CLUT_id{ 0U };
		BYTE _8_bit_pixel_code{ 0U };
		BYTE _4_bit_pixel_code{ 0U };
		BYTE _2_bit_pixel_code{ 0U };
		CAtlList<DVB_OBJECT> objects;

		explicit DVB_REGION() = default;

		DVB_REGION(const CDVBSub::DVB_REGION& region)
			: id{region.id}
			, version_number{region.version_number}
			, fill_flag{region.fill_flag}
			, width{region.width}
			, height{region.height}
			, level_of_compatibility{region.level_of_compatibility}
			, depth{region.depth}
			, CLUT_id{region.CLUT_id}
			, _8_bit_pixel_code{region._8_bit_pixel_code}
			, _4_bit_pixel_code{region._4_bit_pixel_code}
			, _2_bit_pixel_code{region._2_bit_pixel_code} {
			objects.AddHeadList(&region.objects);
		}
	};

	class DVB_PAGE
	{
	public :
		REFERENCE_TIME				 rtStart{ 0 };
		REFERENCE_TIME				 rtStop{ 0 };
		BYTE						 pageTimeOut{ 0U };
		BYTE						 pageVersionNumber{ 0U };
		BYTE						 pageState{ 0U };
		bool						 rendered{ 0 };
		CAtlList<DVB_REGION_POS>		regionsPos;
		CAtlList<DVB_REGION*>			regions;
		CAtlList<CompositionObject*>	objects;
		CAtlList<DVB_CLUT*>				CLUTs;

		~DVB_PAGE() {
			while (!regions.IsEmpty()) {
				delete regions.RemoveHead();
			}
			while (!objects.IsEmpty()) {
				delete objects.RemoveHead();
			}
			while (!CLUTs.IsEmpty()) {
				delete CLUTs.RemoveHead();
			}
		}
	};

private:
	int				 m_nBufferSize{ 0 };
	int				 m_nBufferReadPos{ 0 };
	int				 m_nBufferWritePos{ 0 };
	BYTE* m_pBuffer{ nullptr };
	CAtlList<DVB_PAGE*>	m_pages;
	CAutoPtr<DVB_PAGE>	m_pCurrentPage;
	DVB_DISPLAY			m_Display;

	[[nodiscard]] HRESULT AddToBuffer(BYTE* const pData, const int nSize);
	[[nodiscard]] DVB_PAGE* FindPage(const REFERENCE_TIME rt) const;
	[[nodiscard]] DVB_REGION* FindRegion(DVB_PAGE* const pPage, const BYTE bRegionId) const;
	[[nodiscard]] DVB_CLUT* FindClut(DVB_PAGE* const pPage, const BYTE bClutId) const;
	[[nodiscard]] CompositionObject* FindObject(DVB_PAGE* const pPage, const SHORT sObjectId) const;

	HRESULT				ParsePage(CGolombBuffer& gb, const WORD wSegLength, CAutoPtr<DVB_PAGE>& pPage);
	[[nodiscard]] HRESULT ParseDisplay(CGolombBuffer& gb, const WORD wSegLength);
	[[nodiscard]] HRESULT ParseRegion(CGolombBuffer& gb, const WORD wSegLength);
	[[nodiscard]] HRESULT ParseClut(CGolombBuffer& gb, const WORD wSegLength);
	[[nodiscard]] HRESULT ParseObject(CGolombBuffer& gb, const WORD wSegLength);

	[[nodiscard]] HRESULT EnqueuePage(const REFERENCE_TIME rtStop);
	[[nodiscard]] HRESULT UpdateTimeStamp(const REFERENCE_TIME rtStop);
};
