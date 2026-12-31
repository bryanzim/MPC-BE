/*
 * (C) 2003-2006 Gabest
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

#include <cstring>


#include "Ellipse.h"
#include "SubPic/ISubPic.h"

#define PT_MOVETONC			0xfe
#define PT_BSPLINETO		0xfc
#define PT_BSPLINEPATCHTO	0xfa

struct SubPicDesc;


using tSpanBuffer = std::vector<std::pair<unsigned __int64, unsigned __int64>>;

struct COutlineData {
	int mWidth, mHeight;
	int mPathOffsetX, mPathOffsetY;
	int mWideBorder;
	tSpanBuffer mOutline, mWideOutline;

	explicit COutlineData()
		: mWidth{0}
		, mHeight{0}
		, mPathOffsetX{0}
		, mPathOffsetY{0}
		, mWideBorder{0} {}
};

using COutlineDataSharedPtr = std::shared_ptr<COutlineData>;

struct COverlayData {
	int mOffsetX, mOffsetY;
	int mOverlayWidth, mOverlayHeight, mOverlayPitch;
	byte* mpOverlayBufferBody, *mpOverlayBufferBorder;

	explicit COverlayData()
		: mOffsetX{0}
		, mOffsetY{0}
		, mOverlayWidth{0}
		, mOverlayHeight{0}
		, mOverlayPitch{0}
		, mpOverlayBufferBody{nullptr}
		, mpOverlayBufferBorder{nullptr} {}

	COverlayData(const COverlayData& overlayData)
		: mOffsetX{overlayData.mOffsetX}
		, mOffsetY{overlayData.mOffsetY}
		, mOverlayWidth{overlayData.mOverlayWidth}
		, mOverlayHeight{overlayData.mOverlayHeight}
		, mOverlayPitch{overlayData.mOverlayPitch} {
		if ((mOverlayPitch > 0) && (mOverlayHeight > 0)) {
			mpOverlayBufferBody = reinterpret_cast<byte*>(const_cast<void*>(static_cast<const void*>(::_aligned_malloc(mOverlayPitch * mOverlayHeight, 16))));
			mpOverlayBufferBorder = reinterpret_cast<byte*>(const_cast<void*>(static_cast<const void*>(::_aligned_malloc(mOverlayPitch * mOverlayHeight, 16))));
			if (!mpOverlayBufferBody || !mpOverlayBufferBorder) {
				mOffsetX = mOffsetY = 0;
				mOverlayWidth = mOverlayHeight = 0;
				DeleteOverlay();
			}
			std::memcpy(mpOverlayBufferBody, overlayData.mpOverlayBufferBody, mOverlayPitch * mOverlayHeight);
			std::memcpy(mpOverlayBufferBorder, overlayData.mpOverlayBufferBorder, mOverlayPitch * mOverlayHeight);
		} else {
			mpOverlayBufferBody = mpOverlayBufferBorder = nullptr;
		}
	}

	~COverlayData() {
		DeleteOverlay();
	}

	COverlayData& operator=(const COverlayData& overlayData) {
		mOffsetX = overlayData.mOffsetX;
		mOffsetY = overlayData.mOffsetY;
		mOverlayWidth = overlayData.mOverlayWidth;
		mOverlayHeight = overlayData.mOverlayHeight;
		mOverlayPitch = overlayData.mOverlayPitch;

		DeleteOverlay();
		if ((mOverlayPitch > 0) && (mOverlayHeight > 0)) {
			mpOverlayBufferBody = reinterpret_cast<byte*>(const_cast<void*>(static_cast<const void*>(::_aligned_malloc(mOverlayPitch * mOverlayHeight, 16))));
			mpOverlayBufferBorder = reinterpret_cast<byte*>(const_cast<void*>(static_cast<const void*>(::_aligned_malloc(mOverlayPitch * mOverlayHeight, 16))));
			if (!mpOverlayBufferBody || !mpOverlayBufferBorder) {
				mOffsetX = mOffsetY = 0;
				mOverlayWidth = mOverlayHeight = 0;
				DeleteOverlay();
			}
			std::memcpy(mpOverlayBufferBody, overlayData.mpOverlayBufferBody, mOverlayPitch * mOverlayHeight);
			std::memcpy(mpOverlayBufferBorder, overlayData.mpOverlayBufferBorder, mOverlayPitch * mOverlayHeight);
		} else {
			mpOverlayBufferBody = mpOverlayBufferBorder = nullptr;
		}

		return *this;
	};

	void DeleteOverlay() {
		if (mpOverlayBufferBody) {
			::_aligned_free(mpOverlayBufferBody);
			mpOverlayBufferBody = nullptr;
		}
		if (mpOverlayBufferBorder) {
			::_aligned_free(mpOverlayBufferBorder);
			mpOverlayBufferBorder = nullptr;
		}
	}
};

using COverlayDataSharedPtr = std::shared_ptr<COverlayData>;

class Rasterizer
{
	bool fFirstSet;
	CPoint firstp, lastp;

protected:
	BYTE* mpPathTypes;
	POINT* mpPathPoints;
	int mPathPoints;
	bool m_bUseAVX2;

private:
	enum {
		LINE_DOWN,
		LINE_UP
	};


	struct Edge {
		int next;
		int posandflag;
	}* mpEdgeBuffer;
	unsigned int mEdgeHeapSize;
	unsigned int mEdgeNext;

	unsigned int* mpScanBuffer;

protected:
	CEllipseSharedPtr m_pEllipse;
	COutlineDataSharedPtr m_pOutlineData;
	COverlayDataSharedPtr m_pOverlayData;

private:
	void _TrashPath();
	void _ReallocEdgeBuffer(const unsigned int edges);
	void _EvaluateBezier(const int ptbase, const bool fBSpline);
	void _EvaluateLine(const int pt1idx, const int pt2idx);
	void _EvaluateLine(const int x0, const int y0, const int x1, const int y1);
	// The following function is templated and forcingly inlined for performance sake
	template<int flag> __forceinline void _EvaluateLine(const int x0, const int y0, const int x1, const int y1);
	static void _OverlapRegion(tSpanBuffer& dst, const tSpanBuffer& src, const int dx, const int dy);
	void CreateWidenedRegionFast(const int borderY);

	template <typename VER>
	CRect DrawImpl(SubPicDesc& spd, CRect& clipRect, byte* const pAlphaMask, const int xsub, const int ysub, const DWORD* const switchpts, const bool fBody, const bool fBorder) const;
	template <typename VER>
	void FillSolidRectImpl(SubPicDesc& spd, const int x, const int y, const int nWidth, const int nHeight, const DWORD lColor) const;

public:
	explicit Rasterizer();
	virtual ~Rasterizer();

	[[nodiscard]] bool BeginPath(const HDC hdc);
	[[nodiscard]] bool EndPath(const HDC hdc);
	[[nodiscard]] bool PartialBeginPath(const HDC hdc, const bool bClearPath);
	[[nodiscard]] bool PartialEndPath(const HDC hdc, const long dx, const long dy);
	[[nodiscard]] bool ScanConvert();
	[[nodiscard]] bool CreateWidenedRegion(const int borderX, const int borderY);
	[[nodiscard]] bool Rasterize(const int xsub, const int ysub, const int fBlur, const double fGaussianBlur);
	[[nodiscard]] int getOverlayWidth() const;

	CRect Draw(SubPicDesc& spd, CRect& clipRect, byte* const pAlphaMask, const int xsub, const int ysub, const DWORD* const switchpts, const bool fBody, const bool fBorder) const;
	void FillSolidRect(SubPicDesc& spd, const int x, const int y, const int nWidth, const int nHeight, const DWORD lColor) const;
};
