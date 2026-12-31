/*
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

#include "Rasterizer.h"
#include "ColorConvert.h"

struct HDMV_PALETTE {
	BYTE entry_id{ 0U };
	BYTE Y{ 0U };
	BYTE Cr{ 0U };
	BYTE Cb{ 0U };
	BYTE T{ 0U }; // HDMV rule : 0 transparent, 255 opaque (compatible DirectX)
};

class CGolombBuffer;

class CompositionObject : Rasterizer
{
public :
	SHORT		 m_object_id_ref{ 0 };
	SHORT		 m_window_id_ref{ 0 };
	bool		 m_object_cropped_flag{ false };
	bool		 m_forced_on_flag{ false };
	BYTE		 m_version_number{ 0U };

	SHORT		 m_horizontal_position{ 0 };
	SHORT		 m_vertical_position{ 0 };
	SHORT		 m_width{ 0 };
	SHORT		 m_height{ 0 };

	SHORT		 m_cropping_horizontal_position{ 0 };
	SHORT		 m_cropping_vertical_position{ 0 };
	SHORT		 m_cropping_width{ 0 };
	SHORT		 m_cropping_height{ 0 };

	SHORT m_compositionNumber{ -1 };

	REFERENCE_TIME m_rtStart{ INVALID_TIME };
	REFERENCE_TIME m_rtStop{ INVALID_TIME };

	explicit CompositionObject();
	~CompositionObject();

	void SetRLEData(const BYTE* const pBuffer, const int nSize, const int nTotalSize);
	void AppendRLEData(const BYTE* const pBuffer, const int nSize);
	[[nodiscard]] constexpr int GetRLEDataSize() const noexcept { return m_nRLEDataSize; };
	[[nodiscard]] const constexpr BYTE* GetRLEData() const noexcept { return m_pRLEData; };
	[[nodiscard]] constexpr bool IsRLEComplete() const   noexcept { return m_nRLEPos >= m_nRLEDataSize; };

	void RenderHdmv(SubPicDesc& spd, SubPicDesc* const spdResized);
	void RenderDvb(SubPicDesc& spd, const SHORT nX, const SHORT nY, SubPicDesc* const spdResized);
	void RenderXSUB(SubPicDesc& spd);

	void SetPalette(const int nNbEntry, HDMV_PALETTE* const pPalette, const ColorConvert::Converter& conv);
	void SetPaletteRGBA(const int nNbEntry, HDMV_PALETTE* const pPalette);
	[[nodiscard]] const constexpr bool HavePalette() const   noexcept { return m_nColorNumber > 0; };

	[[nodiscard]] CompositionObject* Copy() const {
		CompositionObject* const pCompositionObject{ DNew CompositionObject(*this) };
		if (m_pRLEData) {
			pCompositionObject->m_pRLEData = nullptr;
			pCompositionObject->SetRLEData(m_pRLEData, m_nRLEDataSize, m_nRLEDataSize);
		}

		return pCompositionObject;
	}

private :
	BYTE* m_pRLEData{ nullptr };
	int	 m_nRLEDataSize{ 0 };
	int	 m_nRLEPos{ 0 };
	int	 m_nColorNumber{ 0 };
	std::array<DWORD, 256U> m_Colors{};

	void DvbRenderField(SubPicDesc& spd, CGolombBuffer& gb, const SHORT nXStart, const SHORT nYStart, const SHORT nLength);
	void Dvb2PixelsCodeString(SubPicDesc& spd, CGolombBuffer& gb, SHORT& nX, SHORT& nY);
	void Dvb4PixelsCodeString(SubPicDesc& spd, CGolombBuffer& gb, SHORT& nX, SHORT& nY);
	void Dvb8PixelsCodeString(SubPicDesc& spd, CGolombBuffer& gb, SHORT& nX, SHORT& nY);
};
