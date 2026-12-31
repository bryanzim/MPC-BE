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

#include "CompositionObject.h"
#include "DSUtil/ResampleRGB32.h"

class CBaseSub
{
	CResampleRGB32 m_resample;

public:
	explicit CBaseSub(const SUBTITLE_TYPE nType);
	virtual ~CBaseSub();

	virtual HRESULT			ParseSample(BYTE* const pData, const long nLen, const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop) PURE;
	virtual void			Reset() PURE;
	virtual POSITION		GetStartPosition(const REFERENCE_TIME rt, const double fps, const bool CleanOld = false) PURE;
	virtual POSITION		GetNext(const POSITION pos) const PURE;
	virtual REFERENCE_TIME	GetStart(const POSITION nPos) const PURE;
	virtual REFERENCE_TIME	GetStop(const POSITION nPos) const PURE;
	virtual HRESULT			Render(SubPicDesc& spd, const REFERENCE_TIME rt, RECT& bbox) PURE;
	virtual HRESULT			GetTextureSize (const POSITION pos, SIZE& MaxTextureSize, SIZE& VideoSize, POINT& VideoTopLeft) const PURE;
	virtual void			CleanOld(const REFERENCE_TIME rt) PURE;
	[[nodiscard]] virtual HRESULT EndOfStream() { return S_OK; }

	[[nodiscard]] HRESULT SetConvertType(const LPCWSTR _yuvMatrix, const ColorConvert::ConvertType _convertType);
	[[nodiscard]] ColorConvert::ColorSpace ResolveColorSpace(const SHORT width) const;

	void SetForced(const bool bForced) noexcept { m_bForced = bForced; }

protected :
	SUBTITLE_TYPE			m_nType;

	// PGS/DVB
	BOOL				 m_bResizedRender{ static_cast<BOOL>(FALSE) };
	SubPicDesc				m_spd;
	std::unique_ptr<BYTE[]>	m_pTempSpdBuff;

	void InitSpd(SubPicDesc& spd, const int nWidth, const int nHeight);
	void FinalizeRender(SubPicDesc& spd);

	ColorConvert::ColorSpace colorSpace{};
	ColorConvert::ConvertType convertType{};
	ColorConvert::Converter m_conv{};

	bool m_bForced{ false };
};
