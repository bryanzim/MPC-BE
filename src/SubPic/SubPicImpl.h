/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2024 see Authors.txt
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

#include "ISubPic.h"

class CSubPicImpl : public CUnknown, public ISubPic
{
protected:
	REFERENCE_TIME m_rtStart{ 0 };
	REFERENCE_TIME m_rtStop{ 0 };
	REFERENCE_TIME m_rtSegmentStart{ 0 };
	REFERENCE_TIME m_rtSegmentStop{ 0 };
	CRect			m_rcDirty;
	CSize			m_maxsize;
	CSize			m_size;
	CRect			m_vidrect;
	CSize			m_virtualTextureSize;
	CPoint			m_virtualTextureTopLeft;
	SUBTITLE_TYPE m_eSubtitleType{ SUBTITLE_TYPE::ST_TEXT };
	bool		 m_bInvAlpha{ false };

	/*

	                          Texture
	        +-------+---------------------------------+
	        |       .                                 |   .
	        |       .             m_maxsize           |       .
	 TextureTopLeft .<=============================== |======>    .           Video
	        | . . . +-------------------------------- | -----+       +-----------------------------------+
	        |       |                         .       |      |       |  m_vidrect                        |
	        |       |                         .       |      |       |                                   |
	        |       |                         .       |      |       |                                   |
	        |       |        +-----------+    .       |      |       |                                   |
	        |       |        | m_rcDirty |    .       |      |       |                                   |
	        |       |        |           |    .       |      |       |                                   |
	        |       |        +-----------+    .       |      |       |                                   |
	        |       +-------------------------------- | -----+       |                                   |
	        |                    m_size               |              |                                   |
	        |       <=========================>       |              |                                   |
	        |                                         |              |                                   |
	        |                                         |              +-----------------------------------+
	        |                                         |          .
	        |                                         |      .
	        |                                         |   .
	        +-----------------------------------------+
	                   m_VirtualTextureSize
	        <=========================================>

	*/


public:
	explicit CSubPicImpl();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// ISubPic

	STDMETHODIMP_(REFERENCE_TIME) GetStart();
	STDMETHODIMP_(REFERENCE_TIME) GetStop();
	STDMETHODIMP_(void) SetStart(const REFERENCE_TIME rtStart);
	STDMETHODIMP_(void) SetStop(const REFERENCE_TIME rtStop);

	STDMETHODIMP GetDesc(SubPicDesc& spd) PURE;
	[[nodiscard]] STDMETHODIMP CopyTo(ISubPic* const pSubPic);

	STDMETHODIMP ClearDirtyRect() PURE;
	[[nodiscard]] STDMETHODIMP GetDirtyRect(RECT* const pDirtyRect);
	[[nodiscard]] STDMETHODIMP SetDirtyRect(RECT* const pDirtyRect);

	[[nodiscard]] STDMETHODIMP GetMaxSize(SIZE* const pMaxSize);
	[[nodiscard]] STDMETHODIMP SetSize(const SIZE size, const RECT vidrect);
	[[nodiscard]] STDMETHODIMP GetSize(SIZE* const pSize);

	STDMETHODIMP Lock(SubPicDesc& spd) PURE;
	STDMETHODIMP Unlock(RECT* const pDirtyRect) PURE;

	STDMETHODIMP AlphaBlt(RECT* const pSrc, RECT* const pDst, SubPicDesc* const pTarget = nullptr) PURE;

	[[nodiscard]] STDMETHODIMP SetVirtualTextureSize(const SIZE pSize, const POINT pTopLeft);
	[[nodiscard]] STDMETHODIMP GetSourceAndDest(
		const RECT rcWindow, const RECT rcVideo,
		RECT* const pRcSource, RECT* const pRcDest,
		const BOOL bPositionRelative, const CPoint ShiftPos,
		const int xOffsetInPixels, const BOOL bUseSpecialCase) const;

	STDMETHODIMP_(REFERENCE_TIME) GetSegmentStart();
	STDMETHODIMP_(REFERENCE_TIME) GetSegmentStop();
	STDMETHODIMP_(void) SetSegmentStart(const REFERENCE_TIME rtStart);
	STDMETHODIMP_(void) SetSegmentStop(const REFERENCE_TIME rtStop);

	[[nodiscard]] STDMETHODIMP SetType(const SUBTITLE_TYPE subtitleType);
	[[nodiscard]] STDMETHODIMP GetType(SUBTITLE_TYPE* const pSubtitleType);

	STDMETHODIMP_(void) SetInverseAlpha(const bool bInverted);

	STDMETHODIMP_(bool) IsNeedAlloc() { return false; }
};


class CSubPicAllocatorImpl : public CUnknown, public ISubPicAllocator
{
private:
	CCritSec m_staticLock;
	CComPtr<ISubPic> m_pStatic;

	CSize m_cursize;
	CRect m_curvidrect;
	bool  m_fDynamicWriteOnly;
	virtual bool Alloc(const bool fStatic, ISubPic** const ppSubPic) PURE;

protected:
	bool  m_bInvAlpha{ false };

public:
	CSubPicAllocatorImpl(const SIZE cursize, const bool fDynamicWriteOnly);

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// ISubPicAllocator

	[[nodiscard]] STDMETHODIMP SetCurSize(const SIZE cursize);
	[[nodiscard]] STDMETHODIMP SetCurVidRect(const RECT curvidrect);
	[[nodiscard]] STDMETHODIMP GetStatic(ISubPic** const ppSubPic);
	[[nodiscard]] STDMETHODIMP AllocDynamic(ISubPic** const ppSubPic);
	STDMETHODIMP_(bool) IsDynamicWriteOnly();
	[[nodiscard]] STDMETHODIMP ChangeDevice(IUnknown* const pDev);
	[[nodiscard]] STDMETHODIMP SetMaxTextureSize([[maybe_unused]] const SIZE MaxTextureSize) { return E_NOTIMPL; };
	[[nodiscard]] STDMETHODIMP Reset();
	STDMETHODIMP_(void) SetInverseAlpha(const bool bInverted);
};
