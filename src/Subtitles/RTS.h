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

#include <array>
#include <cstring>
#include <cmath>
#include <cstddef>


#include <mutex>
#include "STS.h"
#include "Rasterizer.h"
#include "SubPic/SubPicProviderImpl.h"
#include "RenderingCache.h"

class Effect;
struct CTextDims;
struct CPolygonPath {
	CAtlArray<BYTE> typesOrg;
	CAtlArray<CPoint> pointsOrg;
	CSize size;
};

struct CAlphaMask;

struct alpha_mask_deleter {
	explicit alpha_mask_deleter(std::list<CAlphaMask>& alphaMaskPool)
		: m_alphaMaskPool(alphaMaskPool) {
	}

	void operator()(CAlphaMask* const ptr) const noexcept;

	std::list<CAlphaMask>& m_alphaMaskPool;
};

struct CAlphaMask final : std::unique_ptr<BYTE[]> {
	explicit CAlphaMask() = delete;
	CAlphaMask(CAlphaMask&&) = default;
	CAlphaMask(const CAlphaMask&) = delete;
	CAlphaMask& operator=(const CAlphaMask&) = delete;

	std::size_t m_size;

	explicit CAlphaMask(const std::size_t size)
		: std::unique_ptr<BYTE[]>(std::make_unique<BYTE[]>(size))
		, m_size{size} {
	}

	static std::shared_ptr<CAlphaMask> Alloc(std::list<CAlphaMask>& alphaMaskPool, const std::size_t size) {
		for (auto it{ alphaMaskPool.begin() }; it != alphaMaskPool.end(); ++it) {
			auto& am{ *it };
			if (am.m_size >= size) {
				const auto ptr{ std::shared_ptr<CAlphaMask>(DNew CAlphaMask(std::move(am)), alpha_mask_deleter(alphaMaskPool)) };
				alphaMaskPool.erase(it);
				return ptr;
			}
		}
		return std::shared_ptr<CAlphaMask>(DNew CAlphaMask(size), alpha_mask_deleter(alphaMaskPool));
	}
};

using CPolygonPathSharedPtr = std::shared_ptr<CPolygonPath>;
struct SSATag;
using SSATagsList = std::shared_ptr<CAtlList<SSATag>>;
using CAlphaMaskSharedPtr = std::shared_ptr<CAlphaMask>;

using CTextDimsCache = CRenderingCache<CTextDimsKey, CTextDims, CKeyTraits<CTextDimsKey>>;
using CPolygonCache = CRenderingCache<CPolygonPathKey, CPolygonPathSharedPtr, CKeyTraits<CPolygonPathKey>>;
using CSSATagsCache = CRenderingCache<CStringW, SSATagsList, CStringElementTraits<CStringW>>;
using CEllipseCache = CRenderingCache<CEllipseKey, CEllipseSharedPtr, CKeyTraits<CEllipseKey>>;
using COutlineCache = CRenderingCache<COutlineKey, COutlineDataSharedPtr, CKeyTraits<COutlineKey>>;
using COverlayCache = CRenderingCache<COverlayKey, COverlayDataSharedPtr, CKeyTraits<COverlayKey>>;
using CAlphaMaskCache = CRenderingCache<CClipperKey, CAlphaMaskSharedPtr, CKeyTraits<CClipperKey>>;

struct RenderingCaches {
	CTextDimsCache textDimsCache;
	CPolygonCache polygonCache;
	CSSATagsCache SSATagsCache;
	CEllipseCache ellipseCache;
	COutlineCache outlineCache;
	COverlayCache overlayCache;
	// Be careful about the order alphaMaskCache need to be destroyed before alphaMaskPool.
	std::list<CAlphaMask> alphaMaskPool;
	CAlphaMaskCache alphaMaskCache;

	explicit RenderingCaches()
		: textDimsCache{2048}
		, polygonCache{2048}
		, SSATagsCache{2048}
		, ellipseCache{64}
		, outlineCache{128}
		, overlayCache{128}
	, alphaMaskCache{128} {}
};

class CMyFont : public CFont
{
public:
	int m_ascent, m_descent;

	explicit CMyFont(const STSStyle& style);
};

struct CTextDims {
	int ascent, descent;
	int width;
};

class CPolygon;

class CWord : public Rasterizer
{
	bool m_fDrawn;
	CPoint m_p;

	void Transform(const CPoint &org );
	[[nodiscard]] bool CreateOpaqueBox();

protected:
	RenderingCaches& m_renderingCaches;

	double m_scalex, m_scaley;
	CStringW m_str;

	virtual bool CreatePath() PURE;

public:
	bool m_fWhiteSpaceChar, m_fLineBreak;

	STSStyle m_style;

	CPolygon* m_pOpaqueBox;

	int m_ktype, m_kstart, m_kend;

	int m_width, m_ascent, m_descent;

	// str[0] = 0 -> m_fLineBreak = true (in this case we only need and use the height of m_font from the whole class)
	CWord(const STSStyle& style, const CStringW str, const int ktype, const int kstart, const int kend, const double scalex, const double scaley,
		  RenderingCaches& renderingCaches);
	virtual ~CWord();

	virtual CWord* Copy() PURE;
	[[nodiscard]] virtual bool Append(CWord* const w);

	void Paint(const CPoint& p, const CPoint& org);

	friend class COutlineKey;

	[[nodiscard]] CString GetText() const noexcept { return m_str; }
};

class CText : public CWord
{
protected:
	[[nodiscard]] virtual bool CreatePath();

public:
	CText(const STSStyle& style, const CStringW str, const int ktype, const int kstart, const int kend, const double scalex, const double scaley,
		  RenderingCaches& renderingCaches);

	[[nodiscard]] virtual CWord* Copy();
	[[nodiscard]] virtual bool Append(CWord* const w);
};

class CPolygon : public CWord
{
	[[nodiscard]] bool GetPOINT(LPCWSTR& str, POINT& point) const;
	[[nodiscard]] bool ParseStr();

protected:
	int m_baseline;

	CPolygonPathSharedPtr m_pPolygonPath;

	[[nodiscard]] virtual bool CreatePath();

public:
	CPolygon(const STSStyle& style, const CStringW str, const int ktype, const int kstart, const int kend, const double scalex, const double scaley, const int baseline,
			 RenderingCaches& renderingCaches);
	CPolygon(CPolygon&); // can't use a const reference because we need to use CAtlArray::Copy which expects a non-const reference
	virtual ~CPolygon();

	[[nodiscard]] virtual CWord* Copy();
	[[nodiscard]] virtual bool Append(CWord* const w);
};

class Effect
{
public:
	enum eftype type{};
	std::array<int, 9U> param{};
	std::array<int, 4U> t{};

	bool operator==(const Effect& rhs) const {
		return (type == rhs.type)
			&& !std::memcmp(param.data(), rhs.param.data(), sizeof(param))
			&& !std::memcmp(t.data(), rhs.t.data(), sizeof(t));
	}
};

class CClipper : public CPolygon
{
private:
	[[nodiscard]] CWord* Copy();
	[[nodiscard]] virtual bool Append(CWord* const w);

public:
	CClipper(const CStringW str, const CSize& size, const double scalex, const double scaley, const bool inverse, const CPoint& cpOffset,
			 RenderingCaches& renderingCaches);

	void SetEffect(const Effect& effect, const int effectType) {
		m_effectType = effectType;
		m_effect = effect;
	}

	[[nodiscard]] CAlphaMaskSharedPtr GetAlphaMask(const std::shared_ptr<CClipper>& clipper);

	[[nodiscard]] ULONG Hash() const   {
		ULONG hash{ static_cast<ULONG>(CStringElementTraits<CString>::Hash(m_str)) };
		hash += hash << 5;
		hash += m_inverse;
		hash += hash << 5;
		hash += m_effectType;
		hash += hash << 5;
		hash += m_size.cx;
		hash += hash << 5;
		hash += m_size.cy;
		hash += hash << 5;
		hash += static_cast<int>(m_scalex * 1e6);
		hash += hash << 5;
		hash += static_cast<int>(m_scaley * 1e6);
		for (const auto& param : m_effect.t) {
			hash += hash << 5;
			hash += param;
		}
		for (const auto& type : m_effect.t) {
			hash += hash << 5;
			hash += type;
		}
		return hash;
	}

	bool operator==(const CClipper& rhs) const {
		return (m_str == rhs.m_str)
			   && (std::abs(m_scalex - rhs.m_scalex) < 1e-6)
			   && (std::abs(m_scaley - rhs.m_scaley) < 1e-6)
			   && (m_size == rhs.m_size)
			   && (m_inverse == rhs.m_inverse)
			   && (m_effectType == rhs.m_effectType)
			   && (m_effect == rhs.m_effect);
	}

private:
	const CSize m_size;
	const bool m_inverse;
	const CPoint m_cpOffset;
	CAlphaMaskSharedPtr m_pAlphaMask;
	Effect m_effect;
	int m_effectType;
};

using CClipperSharedPtr = std::shared_ptr<CClipper>;

class CLine : public CAtlList<CWord*>
{
public:
	int m_width, m_ascent, m_descent, m_borderX, m_borderY;

	virtual ~CLine();

	void Compact();

	[[nodiscard]] CRect PaintShadow(SubPicDesc& spd, CRect& clipRect, BYTE* const pAlphaMask, const CPoint p, const CPoint org, const int time, const int alpha);
	[[nodiscard]] CRect PaintOutline(SubPicDesc& spd, CRect& clipRect, BYTE* const pAlphaMask, const CPoint p, const CPoint org, const int time, const int alpha);
	[[nodiscard]] CRect PaintBody(SubPicDesc& spd, CRect& clipRect, BYTE* const pAlphaMask, const CPoint p, const CPoint org, const int time, const int alpha);
};

enum SSATagCmd {
	// /!\ Keep those four grouped together in that order
	SSA_1c,
	SSA_2c,
	SSA_3c,
	SSA_4c,
	// /!\ Keep those four grouped together in that order
	SSA_1a,
	SSA_2a,
	SSA_3a,
	SSA_4a,
	SSA_alpha,
	SSA_an,
	SSA_a,
	SSA_blur,
	SSA_bord,
	SSA_be,
	SSA_b,
	SSA_clip,
	SSA_c,
	SSA_fade,
	SSA_fe,
	SSA_fn,
	SSA_frx,
	SSA_fry,
	SSA_frz,
	SSA_fax,
	SSA_fay,
	SSA_fr,
	SSA_fscx,
	SSA_fscy,
	SSA_fsc,
	SSA_fsp,
	SSA_fs,
	SSA_iclip,
	SSA_i,
	SSA_kt,
	SSA_kf,
	SSA_ko,
	SSA_k,
	SSA_K,
	SSA_move,
	SSA_org,
	SSA_pbo,
	SSA_pos,
	SSA_p,
	SSA_q,
	SSA_r,
	SSA_shad,
	SSA_s,
	SSA_t,
	SSA_u,
	SSA_xbord,
	SSA_xshad,
	SSA_ybord,
	SSA_yshad,
	SSA_unknown
};

#define SSA_CMD_MIN_LENGTH 1
#define SSA_CMD_MAX_LENGTH 5

struct SSATag {
	SSATagCmd cmd;
	CAtlArray<CStringW, CStringElementTraits<CStringW>> params;
	CAtlArray<int> paramsInt;
	CAtlArray<double> paramsReal;
	SSATagsList subTagsList;

	explicit SSATag() : cmd{SSA_unknown} {};

	SSATag(const SSATag& tag)
		: cmd{tag.cmd}
		, params{}
		, paramsInt{}
		, paramsReal{}
		, subTagsList{tag.subTagsList} {
		params.Copy(tag.params);
		paramsInt.Copy(tag.paramsInt);
		paramsReal.Copy(tag.paramsReal);
	}
};

enum eftype {
	EF_MOVE = 0,	// {\move(x1=param[0], y1=param[1], x2=param[2], y2=param[3], t1=t[0], t2=t[1])} or {\pos(x=param[0], y=param[1])}
	EF_ORG,			// {\org(x=param[0], y=param[1])}
	EF_FADE,		// {\fade(a1=param[0], a2=param[1], a3=param[2], t1=t[0], t2=t[1], t3=t[2], t4=t[3])} or {\fad(t1=t[1], t2=t[2])
	EF_BANNER,		// Banner;delay=param[0][;lefttoright=param[1];fadeawaywidth=param[2]]
	EF_SCROLL		// Scroll up/down=param[3];top=param[0];bottom=param[1];delay=param[2][;fadeawayheight=param[4]]
};

#define EF_NUMBEROFEFFECTS 5

class CSubtitle : public CAtlList<CLine*>
{
	RenderingCaches& m_renderingCaches;

	[[nodiscard]] int GetFullWidth() const;
	[[nodiscard]] int GetFullLineWidth(const POSITION pos) const;
	[[nodiscard]] int GetWrapWidth(const POSITION pos, const int maxwidth) const;
	[[nodiscard]] CLine* GetNextLine(POSITION& pos, const int maxwidth);

public:
	int m_scrAlignment;
	int m_wrapStyle;
	bool m_fAnimated;
	bool m_bIsAnimated;
	int m_relativeTo;

	std::array<Effect*, EF_NUMBEROFEFFECTS> m_effects{};

	CAtlList<CWord*> m_words;

	CClipperSharedPtr m_pClipper;

	CRect m_rect, m_clip;
	int m_topborder, m_bottomborder;
	bool m_clipInverse;

	double m_scalex, m_scaley;

public:
	explicit CSubtitle(RenderingCaches& renderingCaches);
	virtual ~CSubtitle();
	virtual void Empty();
	void EmptyEffects();

	void CreateClippers(const CSize size);

	void MakeLines(const CSize size, const CRect& marginRect);
};

class CScreenLayoutAllocator
{
	struct SubRect {
		CRect r;
		int segment, entry, layer;
	};

	CAtlList<SubRect> m_subrects;

public:
	/*virtual*/
	void Empty();

	void AdvanceToSegment(const int segment, const CAtlArray<int>& sa);
	[[nodiscard]] CRect AllocRect(const CSubtitle* const s, const int segment, const int entry, const int layer, const int collisions);
};

class __declspec(uuid("537DCACA-2812-4a4f-B2C6-1A34C17ADEB0"))
	CRenderedTextSubtitle : public CSimpleTextSubtitle, public CSubPicProviderImpl, public ISubStream
{
	static CAtlMap<CStringW, SSATagCmd, CStringElementTraits<CStringW>> s_SSATagCmds;
	CAtlMap<int, CSubtitle*> m_subtitleCache;

	RenderingCaches m_renderingCaches;

	CScreenLayoutAllocator m_sla;

	CSize m_size;
	CRect m_vidrect;

	// temp variables, used when parsing the script
	int m_time, m_delay;
	int m_animStart, m_animEnd;
	double m_animAccel;
	int m_ktype, m_kstart, m_kend;
	int m_nPolygon;
	int m_polygonBaselineOffset;
	STSStyle m_styleOverride; // the app can decide to use this style instead of a built-in one
	bool m_bOverrideStyle;
	bool m_bOverridePlacement;
	CSize m_overridePlacement;

	void ParseEffect(CSubtitle* const sub, const CString str);
	void ParseString(CSubtitle* const sub, const CStringW str, const STSStyle& style);
	void ParsePolygon(CSubtitle* const sub, const CStringW str, const STSStyle& style);
	[[nodiscard]] bool ParseSSATag(SSATagsList& tagsList, const CStringW& str);
	[[nodiscard]] bool CreateSubFromSSATag(CSubtitle* const sub, const SSATagsList& tagsList, STSStyle& style, STSStyle& org, const bool bUseOriginal, const bool bAnimate = false);
	[[nodiscard]] bool ParseHtmlTag(const CStringW str, STSStyle& style, const STSStyle& org, const bool bUseOriginal);

	[[nodiscard]] double CalcAnimation(const double dst, const double src, const bool fAnimate);

	[[nodiscard]] CSubtitle* GetSubtitle(const int entry);

	bool m_bForced{ false };

	std::mutex m_mutexRender;

protected:
	virtual void OnChanged();

public:
	explicit CRenderedTextSubtitle(CCritSec* const pLock);
	virtual ~CRenderedTextSubtitle();

	virtual void Copy(CSimpleTextSubtitle& sts);
	virtual void Empty();

	// call to signal this RTS to ignore any of the styles and apply the given override style
	void SetOverride(const bool bOverride, const STSStyle& styleOverride) {
		m_bOverrideStyle = bOverride;
		m_styleOverride = styleOverride;
	}

	void SetAlignment(const bool bOverridePlacement, const LONG lHorPos, const LONG lVerPos) {
		m_bOverridePlacement = bOverridePlacement;
		m_overridePlacement.SetSize(lHorPos, lVerPos);
	}

	void SetName(const CString& name);

	[[nodiscard]] const bool GetText(const REFERENCE_TIME rt, const double fps, CString& text);

public:
	[[nodiscard]] bool Init(const CSize size, const CRect& vidrect); // will call Deinit()
	void Deinit();

	bool m_webvtt_allow_clear;
	void SetSubtitleTypeFromGUID(const GUID subtype);

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// ISubPicProvider
	STDMETHODIMP_(POSITION) GetStartPosition(const REFERENCE_TIME rt, const double fps, const bool CleanOld = false);
	STDMETHODIMP_(POSITION) GetNext(const POSITION pos);
	STDMETHODIMP_(REFERENCE_TIME) GetStart(const POSITION pos, const double fps);
	STDMETHODIMP_(REFERENCE_TIME) GetStop(const POSITION pos, const double fps);
	STDMETHODIMP_(bool) IsAnimated(const POSITION pos);
	[[nodiscard]] STDMETHODIMP Render(SubPicDesc& spd, const REFERENCE_TIME rt, const double fps, RECT& bbox);

	STDMETHODIMP_(SUBTITLE_TYPE) GetType() { return ST_TEXT; };

	// IPersist
	[[nodiscard]] STDMETHODIMP GetClassID(CLSID* const pClassID);

	// ISubStream
	STDMETHODIMP_(int) GetStreamCount();
	[[nodiscard]] STDMETHODIMP GetStreamInfo(const int i, WCHAR** const ppName, LCID* const pLCID);
	STDMETHODIMP_(int) GetStream();
	[[nodiscard]] STDMETHODIMP SetStream(const int iStream);
	[[nodiscard]] STDMETHODIMP Reload();
};
