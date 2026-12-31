/*
 * (C) 2006-2018 see Authors.txt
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

#include "BaseSub.h"

#define MAX_WINDOWS 64
class HDMV_WindowDefinition
{
public:
	SHORT m_compositionNumber{ -1 };
	SHORT m_palette_id_ref{ -1 };
	BYTE               m_nObjectNumber{ 0U };
	std::array<CompositionObject*, MAX_WINDOWS> Objects{};

	~HDMV_WindowDefinition() {
		for (int i{ 0 }; i < MAX_WINDOWS; ++i) {
			SAFE_DELETE(Objects[i]);
		}
	}

	void Reset() {
		m_compositionNumber = -1;
		m_palette_id_ref    = -1;
		m_nObjectNumber     = 0;
	}
};

class CGolombBuffer;

class CHdmvSub : public CBaseSub
{
public:
	enum HDMV_SEGMENT_TYPE {
		NO_SEGMENT       = 0xFFFF,
		PALETTE          = 0x14,
		OBJECT           = 0x15,
		PRESENTATION_SEG = 0x16,
		WINDOW_DEF       = 0x17,
		INTERACTIVE_SEG  = 0x18,
		END_OF_DISPLAY   = 0x80,
		HDMV_SUB1        = 0x81,
		HDMV_SUB2        = 0x82
	};

	struct VIDEO_DESCRIPTOR {
		SHORT nVideoWidth{ 0 };
		SHORT nVideoHeight{ 0 };
		BYTE  bFrameRate{ 0U };
	};

	struct COMPOSITION_DESCRIPTOR {
		SHORT nNumber{ 0 };
		BYTE  bState{ 0U };
	};

	struct HDMV_CLUT {
		int           pSize{ 0 };
		HDMV_PALETTE* Palette{ nullptr };
	};

	explicit CHdmvSub();
	~CHdmvSub();

	[[nodiscard]] virtual POSITION GetStartPosition(const REFERENCE_TIME rt, const double fps, const bool CleanOld = false);
	[[nodiscard]] virtual POSITION GetNext(const POSITION pos) const;
	[[nodiscard]] virtual REFERENCE_TIME GetStart(const POSITION nPos) const;
	[[nodiscard]] virtual REFERENCE_TIME GetStop(const POSITION nPos) const;
	[[nodiscard]] virtual HRESULT Render(SubPicDesc& spd, const REFERENCE_TIME rt, RECT& bbox);
	[[nodiscard]] virtual HRESULT GetTextureSize(const POSITION pos, SIZE& MaxTextureSize, SIZE& VideoSize, POINT& VideoTopLeft) const;
	virtual void Reset();
	virtual void CleanOld(const REFERENCE_TIME rt);

	[[nodiscard]] HRESULT ParseSample(BYTE* const pData, const long nLen, const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop);

private :

	static const REFERENCE_TIME  UNKNOWN_TIME      { _I64_MAX };

	HDMV_SEGMENT_TYPE            m_nCurSegment{ NO_SEGMENT };
	BYTE* m_pSegBuffer{ nullptr };
	int                          m_nTotalSegBuffer{ 0 };
	int                          m_nSegBufferPos{ 0 };
	int                          m_nSegSize{ 0 };

	int                          m_nColorNumber{ 0 };

	VIDEO_DESCRIPTOR             m_VideoDescriptor;

	CAtlList<CompositionObject*> m_pObjects;
	HDMV_WindowDefinition* m_pCurrentWindow{ 0 };
	std::array<CompositionObject, MAX_WINDOWS> m_ParsedObjects;

	std::array<HDMV_CLUT, 256U> m_CLUT;
	HDMV_CLUT                    m_DefaultCLUT;

	void UpdateTimeStamp(const REFERENCE_TIME rtStop);
	void ParsePresentationSegment(CGolombBuffer* const pGBuffer, const REFERENCE_TIME rtTime);
	void EnqueuePresentationSegment();
	void ParsePalette(CGolombBuffer* const pGBuffer, const USHORT nSize);
	void ParseObject(CGolombBuffer* const pGBuffer, const USHORT nUnitSize);

	void ParseVideoDescriptor(CGolombBuffer* const pGBuffer, VIDEO_DESCRIPTOR* const pVideoDescriptor);
	void ParseCompositionDescriptor(CGolombBuffer* const pGBuffer, COMPOSITION_DESCRIPTOR* const pCompositionDescriptor);
	void ParseCompositionObject(CGolombBuffer* const pGBuffer, CompositionObject* const pCompositionObject);

	void AllocSegment(const int nSize);
};
