/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2023 see Authors.txt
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
#include <cstddef>


#include <atlcoll.h>
#include "VobSubImage.h"
#include "SubPic/SubPicProviderImpl.h"

#define VOBSUBIDXVER 7

#define ReadBEb(var)              \
	f.Read(&(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&var))))[0], 1);

#define ReadBEw(var)              \
	f.Read(&(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&var))))[1], 1); \
	f.Read(&(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&var))))[0], 1);

#define ReadBEdw(var)             \
	f.Read(&(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&var))))[3], 1); \
	f.Read(&(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&var))))[2], 1); \
	f.Read(&(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&var))))[1], 1); \
	f.Read(&(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&var))))[0], 1);

[[nodiscard]] extern CString FindLangFromId(const WORD id);

class CVobSubSettings
{
protected:
	[[nodiscard]] HRESULT Render(SubPicDesc& spd, RECT& bbox);

public:
	CSize m_size;
	int m_x, m_y;
	CPoint m_org;
	int m_scale_x, m_scale_y;	// % (don't set it to unsigned because as a side effect it will mess up negative coordinates in GetDestrect())
	int m_alpha;				// %
	int m_iSmooth;				// 0: OFF, 1: ON, 2: OLD (means no filtering at all)
	int m_fadein, m_fadeout;	// ms
	bool m_bAlign;
	int m_alignhor, m_alignver; // 0: left/top, 1: center, 2: right/bottom
	unsigned int m_toff;				// ms
	bool m_bOnlyShowForcedSubs;
	bool m_bCustomPal;
	int m_tridx;
	std::array<RGBQUAD, 16U> m_orgpal{};
	std::array<RGBQUAD, 4U> m_cuspal{};

	CVobSubImage m_img;

	explicit CVobSubSettings() { InitSettings(); }
	void InitSettings();

	[[nodiscard]] bool GetCustomPal(RGBQUAD* const cuspal, int& tridx) const;
	void SetCustomPal(const RGBQUAD* const cuspal, const int tridx);

	void GetDestrect(CRect& r) const; // destrect of m_img, considering the current alignment mode
	void GetDestrect(CRect& r, const int w, const int h) const; // this will scale it to the frame size of (w, h)

	void SetAlignment(const bool bAlign, const int x, const int y, const int hor = 1, const int ver = 1);
};

class __declspec(uuid("998D4C9A-460F-4de6-BDCD-35AB24F94ADF"))
	CVobSubFile : public CVobSubSettings, public ISubStream, public CSubPicProviderImpl
{
public:
	struct SubPos {
		__int64 filepos{ static_cast<__int64>(0i64) };
		__int64 start{ static_cast<__int64>(0i64) };
		__int64 stop{ static_cast<__int64>(0i64) };
		bool bForced{ false };
		bool bAnimated{ false };
		char vobid{ 0 };
		char cellid{ 0 };
		__int64 celltimestamp{ static_cast<__int64>(0i64) };
		bool bValid{ false };
	};

	struct SubLang {
		int id{ 0 };
		CString name, alt;
		std::vector<SubPos> subpos;
	};
protected:
	CString m_title;

	void TrimExtension(CString& fn);
	bool ReadIdx(const CString fn, int& ver), ReadSub(const CString fn), ReadRar(const CString fn), ReadIfo(const CString fn);
	bool WriteIdx(const CString fn), WriteSub(const CString fn);

	CMemFile m_sub;

	[[nodiscard]] BYTE* GetPacket(const std::size_t idx, int& packetsize, int& datasize, const int nLang = -1);
	[[nodiscard]] const SubPos* GetFrameInfo(const std::size_t idx, const int iLang = -1) const;
	[[nodiscard]] bool GetFrame(const std::size_t idx, const int iLang = -1, const REFERENCE_TIME rt = -1);
	[[nodiscard]] bool GetFrameByTimeStamp(const __int64 time);
	[[nodiscard]] int GetFrameIdxByTimeStamp(const __int64 time) const;

	[[nodiscard]] bool SaveVobSub(const CString fn);
	[[nodiscard]] bool SaveWinSubMux(const CString fn);
	[[nodiscard]] bool SaveScenarist(const CString fn);
	[[nodiscard]] bool SaveMaestro(const CString fn);

public:
	int m_nLang;
	std::array<SubLang, 32U> m_langs;

	explicit CVobSubFile(CCritSec* const pLock);
	virtual ~CVobSubFile();

	[[nodiscard]] bool Copy(CVobSubFile& vsf);

	enum SubFormat {
		None,
		VobSub,
		WinSubMux,
		Scenarist,
		Maestro
	};

	[[nodiscard]] bool Open(const CString fn);
	[[nodiscard]] bool Save(const CString fn, const SubFormat sf = VobSub);
	void Close();

	[[nodiscard]] CString GetTitle() const { return m_title; }

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// ISubPicProvider
	STDMETHODIMP_(POSITION) GetStartPosition(const REFERENCE_TIME rt, const double fps, const bool CleanOld = false);
	STDMETHODIMP_(POSITION) GetNext(const POSITION pos);
	STDMETHODIMP_(REFERENCE_TIME) GetStart(const POSITION pos, const double fps);
	STDMETHODIMP_(REFERENCE_TIME) GetStop(const POSITION pos, const double fps);
	STDMETHODIMP_(bool) IsAnimated(const POSITION pos);
	[[nodiscard]] STDMETHODIMP Render(SubPicDesc& spd, const REFERENCE_TIME rt, const double fps, RECT& bbox);

	STDMETHODIMP_(SUBTITLE_TYPE) GetType() { return ST_VOBSUB; };

	// IPersist
	[[nodiscard]] STDMETHODIMP GetClassID(CLSID* const pClassID);

	// ISubStream
	STDMETHODIMP_(int) GetStreamCount();
	[[nodiscard]] STDMETHODIMP GetStreamInfo(const int i, WCHAR** const ppName, LCID* const pLCID);
	STDMETHODIMP_(int) GetStream();
	[[nodiscard]] STDMETHODIMP SetStream(const int iStream);
	[[nodiscard]] STDMETHODIMP Reload();
};

class __declspec(uuid("D7FBFB45-2D13-494F-9B3D-FFC9557D5C45"))
	CVobSubStream : public CVobSubSettings, public ISubStream, public CSubPicProviderImpl
{
	CString m_name;

	CCritSec m_csSubPics;
	struct SubPic {
		REFERENCE_TIME tStart, tStop;
		bool bAnimated;
		bool bForced;
		CAtlArray<BYTE> pData;
	};
	CAutoPtrList<SubPic> m_subpics;

public:
	explicit CVobSubStream(CCritSec* const pLock);
	virtual ~CVobSubStream();

	void Open(const CString name, BYTE* const pData, const int len);

	void Add(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, BYTE* const pData, const int len);
	void RemoveAll();

	DECLARE_IUNKNOWN
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);

	// ISubPicProvider
	STDMETHODIMP_(POSITION) GetStartPosition(const REFERENCE_TIME rt, const double fps, const bool CleanOld = false);
	STDMETHODIMP_(POSITION) GetNext(const POSITION pos);
	STDMETHODIMP_(REFERENCE_TIME) GetStart(const POSITION pos, const double fps);
	STDMETHODIMP_(REFERENCE_TIME) GetStop(const POSITION pos, const double fps);
	STDMETHODIMP_(bool) IsAnimated(const POSITION pos);
	[[nodiscard]] STDMETHODIMP Render(SubPicDesc& spd, const REFERENCE_TIME rt, const double fps, RECT& bbox);

	STDMETHODIMP_(SUBTITLE_TYPE) GetType() { return ST_VOBSUB; };

	// IPersist
	[[nodiscard]] STDMETHODIMP GetClassID(CLSID* const pClassID);

	// ISubStream
	STDMETHODIMP_(int) GetStreamCount();
	[[nodiscard]] STDMETHODIMP GetStreamInfo(const int i, WCHAR** const ppName, LCID* const pLCID);
	STDMETHODIMP_(int) GetStream();
	[[nodiscard]] STDMETHODIMP SetStream(const int iStream);
	[[nodiscard]] STDMETHODIMP Reload() { return E_NOTIMPL; }
};
