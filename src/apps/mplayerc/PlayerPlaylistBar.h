/*
 * (C) 2003-2006 Gabest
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
#include <cstddef>


#include "PlayerBar.h"
#include "PlayerListCtrl.h"
#include "controls/ColorEdit.h"
#include "FileItem.h"

class CPlaylistItem
{
	static inline UINT m_globalid{ 0U };

public:
	UINT m_id;
	CString m_label;
	bool m_autolabel{ false };

	CFileItem         m_fi;
	CAudioItemList    m_auds;
	CSubtitleItemList m_subs;

	enum type_t {
		file,
		device
	} m_type = file;
	REFERENCE_TIME m_duration{ 0 };
	int m_vinput{ -1 };
	int m_vchannel{ -1 };
	int m_ainput{ -1 };
	long m_country{ 0 };

	bool m_bInvalid{ false };
	bool m_bDirectory{ false };

public:
	explicit CPlaylistItem();
	~CPlaylistItem() = default;

	CPlaylistItem& operator = (const CPlaylistItem& pli);

	[[nodiscard]] bool FindFile(const LPCWSTR path) const;
	[[nodiscard]] bool FindFolder(const LPCWSTR path) const;
	void AutoLoadFiles();

	[[nodiscard]] CString GetLabel(const int i = 0) const;

	[[nodiscard]] const bool MustBeSkipped() const   {
		if (m_bInvalid) {
			return AfxGetAppSettings().bPlaylistSkipInvalid;
		}

		return false;
	}
};

class CPlaylist : public CList<CPlaylistItem>
{
protected:
	POSITION m_pos{ nullptr };

public:
	explicit CPlaylist() = default;
	~CPlaylist() = default;

	[[nodiscard]] POSITION Append(CPlaylistItem& item, const bool bParseDuration);

	[[nodiscard]] bool RemoveAll();
	[[nodiscard]] bool RemoveAt(const POSITION pos);

	void SortByName();
	void SortByPath();
	void SortById();
	void Randomize();
	void ReverseSort();
	[[nodiscard]] constexpr POSITION GetPos() const noexcept { return m_pos; }
	void SetPos(const POSITION pos);
	[[nodiscard]] CPlaylistItem& GetNextWrap(POSITION& pos);
	[[nodiscard]] CPlaylistItem& GetPrevWrap(POSITION& pos);

	void CalcCountFiles();
	[[nodiscard]] INT_PTR GetCountInternal() const;
	[[nodiscard]] POSITION Shuffle();

	INT_PTR m_nFilesCount{ -1 };

	int m_nSelected_idx{ static_cast<int>(INT_MAX) };
	int m_nFocused_idx{ 0 };

	int m_nSelectedAudioTrack{ -1 };
	int m_nSelectedSubtitleTrack{ -1 };
};

class OpenMediaData;
class CMainFrame;

class CPlayerPlaylistBar : public CPlayerBar
{
	DECLARE_DYNAMIC(CPlayerPlaylistBar)

private:
	enum {COL_NAME, COL_TIME};

	CMainFrame* m_pMainFrame{ nullptr };

	CImageList m_fakeImageList;
	CPlayerListCtrl m_list;

	int m_nTimeColWidth{ 0 };
	void ResizeListColumn();

	void AddItem(std::list<CString>& fns, CSubtitleItemList* const subs);
	void ParsePlayList(const CString fn, CSubtitleItemList* const subs, const bool bCheck = true);
	void ParsePlayList(std::list<CString>& fns, CSubtitleItemList* const subs, const bool bCheck = true);
	void ResolveLinkFiles(std::list<CString> &fns);

	[[nodiscard]] bool ParseMPCPlayList(const CString& fn);
	[[nodiscard]] bool SaveMPCPlayList(const CString& fn, const UINT e, const bool bRemovePath);

	[[nodiscard]] bool ParseM3UPlayList(const CString fn);
	[[nodiscard]] bool ParseCUEPlayList(const CString fn);
	[[nodiscard]] bool ParseASXPlayList(const CString fn);
	[[nodiscard]] bool ParseDplPlayList(const CString fn);

	void SetupList();
	void UpdateList();
	void EnsureVisible(const POSITION pos, const bool bMatchPos = true);
	[[nodiscard]] int FindItem(const POSITION pos) const;
	[[nodiscard]] POSITION FindPos(const int i) const;

	CImageList* m_pDragImage;
	BOOL m_bDragging{ static_cast<BOOL>(FALSE) };
	int m_nDragIndex;               // dragged item for which the mouse is dragged
	std::vector<int> m_DragIndexes; // all selected dragged items
	int m_nDropIndex;               // the position where dragged items will be moved

	CPoint m_ptDropPoint;

	void DropItemOnList();

	bool m_bHiddenDueToFullscreen{ false };

	bool m_bVisible{ false };

	CFont m_font;
	void ScaleFontInternal();

	bool m_bSingleElement{ false };

	int m_tab_idx{ -1 };
	int m_button_idx{ -1 };

#define WIDTH_TABBUTTON 20
	enum PLAYLIST_TYPE : int {
		PL_BASIC,
		PL_EXPLORER
	};

	enum ItemType : int {
		IT_NONE = -1,
		IT_PARENT = 0,
		IT_DRIVE,
		IT_FOLDER,
		IT_FILE,
		IT_URL,
		IT_PIPE,
	};

	enum SORT : BYTE {
		NAME,
		DATE,
		SIZE,
		DATE_CREATED,
	};

	struct file_data_t {
		CString name;
		ULARGE_INTEGER time;
		ULARGE_INTEGER time_created;
		ULARGE_INTEGER size;
	};

	struct tab_t {
		PLAYLIST_TYPE type{ PL_BASIC }; // playlist type
		CString name;                  // playlist label
		CString mpcpl_fn;              // playlist file name
		CRect r;                       // layout
		unsigned id{ 0U };               // unique id
		WORD sort{ 0U };                 // sorted flag

		std::vector<file_data_t> directory;
		std::vector<file_data_t> files;
	};
	std::vector<tab_t> m_tabs;
	[[nodiscard]] inline tab_t& GetCurTab() {
		return m_tabs[m_nCurPlayListIndex];
	}
	[[nodiscard]] inline const tab_t& GetCurTab() const {
		return m_tabs[m_nCurPlayListIndex];
	}

	enum {
		LEFT,
		RIGHT,
		MENU
	};
	struct tab_button_t {
		CString name;
		CRect r;
		bool bVisible{ false };
	};
	std::array<tab_button_t, 3U> m_tab_buttons{{
		{L"<"},
		{L">"},
		{L"::", {}, true}
	}};

	struct HICONDeleter {
		void operator()(HICON icon) const noexcept {
			if (icon) {
				::DestroyIcon(icon);
			}
		}
	};
	using HICONPtr = std::unique_ptr<std::remove_pointer<HICON>::type, HICONDeleter>;

	std::map<CString, HICONPtr> m_icons;
	std::map<CString, HICONPtr> m_icons_large;

	void TDrawBar();
	void TDrawSearchBar();
	void TCalcLayout();
	void TCalcREdit();
	void TIndexHighighted();
	void TTokenizer(const CString& strFields, const LPCWSTR strDelimiters, std::vector<CString>& arFields);
	void TParseFolder(const CString& path);
	void TFillPlaylist(const bool bFirst = false);
	void TGetSettings();
	void TSaveSettings();
	void TSelectTab();
	void TOnMenu(const bool bUnderCurcor = false);
	void TSetOffset(const bool toRight = false);
	void TEnsureVisible(const int idx);

	bool bTMenuPopup{ false };

	CRect m_rcTPage;
	std::size_t m_cntOffset{ 0U };

	int m_nSearchBarHeight{ 20 };
	CColorEdit m_FilterEdit;

	[[nodiscard]] int TGetFirstVisible();
	[[nodiscard]] int TGetOffset();
	[[nodiscard]] int TGetPathType(const CString& path) const;
	[[nodiscard]] bool TNavigate();
	[[nodiscard]] bool TSelectFolder(const CString& path);
	[[nodiscard]] int TGetFocusedElement() const;
	int m_iTFontSize{ 0 };

	unsigned m_nCurPlaybackListId{ 0U };
	void CloseMedia() const;

	COLORREF m_crBkBar;

	COLORREF m_crBN;
	COLORREF m_crBNL;
	COLORREF m_crBND;

	COLORREF m_crBS;
	COLORREF m_crBSL;
	COLORREF m_crBSD;

	COLORREF m_crBH;
	COLORREF m_crBHL;
	COLORREF m_crBHD;

	COLORREF m_crBSH;
	COLORREF m_crBSHL;
	COLORREF m_crBSHD;

	COLORREF m_crTN;
	COLORREF m_crTH;
	COLORREF m_crTS;

	COLORREF m_crBackground;
	COLORREF m_crDragImage;
	COLORREF m_crActiveItem;
	COLORREF m_crSelectedItem;
	COLORREF m_crNormalItem;

	COLORREF m_crAvtiveItem3dRectTopLeft;
	COLORREF m_crAvtiveItem3dRectBottomRight;

	std::array<TRIVERTEX, 2U> tvSelected{};
	std::array<TRIVERTEX, 2U> tvNormal{};

public:
	explicit CPlayerPlaylistBar(CMainFrame* const pMainFrame);
	~CPlayerPlaylistBar();

	[[nodiscard]] BOOL Create(CWnd* const pParentWnd, const UINT defDockBarID);

	virtual void ReloadTranslatableResources();

	virtual void LoadState(CFrameWnd * const pParent);
	virtual void SaveState();

	[[nodiscard]] constexpr bool IsHiddenDueToFullscreen() const noexcept { return m_bHiddenDueToFullscreen; }
	void SetHiddenDueToFullscreen(const bool bHidenDueToFullscreen);

	std::vector<CPlaylist*> m_pls;
	std::size_t m_nCurPlayListIndex{ 0U };
	[[nodiscard]] CPlaylist& GetCurPlayList() const   {
		return *m_pls[m_nCurPlayListIndex];
	}
#define curPlayList GetCurPlayList()

	void SetColor();

	void TDeleteAllPlaylists();
	void TSaveAllPlaylists();

	[[nodiscard]] int GetCount(const bool bOnlyFiles = false) const;
	[[nodiscard]] int GetSelIdx() const;
	void SetSelIdx(const int i, const bool bUpdatePos = false);
	[[nodiscard]] bool IsAtEnd() const;
	[[nodiscard]] bool GetCur(CPlaylistItem& pli) const;
	[[nodiscard]] CPlaylistItem* GetCur();
	[[nodiscard]] CString GetCurFileName() const;
	[[nodiscard]] bool SetNext();
	[[nodiscard]] bool SetPrev();
	void SetFirstSelected();
	void SetFirst();
	void SetLast();
	void SetCurValid(const bool bValid);
	void SetCurTime(const REFERENCE_TIME rt);
	void SetCurLabel(const CString& label);
	void Randomize();

	void Refresh();
	[[nodiscard]] bool Empty();
	void RemoveMissingFiles();
	void Remove(const std::vector<int>& items, const bool bDelete);

	void Open(const CString& fn);
	void Open(std::list<CString>& fns, const bool bMulti, CSubtitleItemList* const subs = nullptr, const bool bCheck = true);
	void Append(const CString& fn);
	void Append(std::list<CString>& fns, const bool bMulti, CSubtitleItemList* const subs = nullptr, const bool bCheck = true);
	void Append(const CFileItemList& fis);

	void Open(const CStringW& vdn, const CStringW& adn, const int vinput, const int vchannel, const int ainput);
	void Append(const CStringW& vdn, const CStringW& adn, const int vinput, const int vchannel, const int ainput);

	[[nodiscard]] OpenMediaData* GetCurOMD(const REFERENCE_TIME rtStart = INVALID_TIME);

	void LoadPlaylist(const CString& filename);
	void SavePlaylist();

	[[nodiscard]] bool SelectFileInPlaylist(const CString& filename);

	void DropFiles(std::list<CString>& slFiles);

	[[nodiscard]] bool IsPlaylistVisible() const   { return IsWindowVisible() || m_bVisible; }
	[[nodiscard]] CSize GetMinSize() const noexcept { return m_szFixedFloat; }

	void ScaleFont();

	[[nodiscard]] bool IsShuffle() const;

	void SelectDefaultPlaylist();

	[[nodiscard]] bool CheckAudioInCurrent(const CString& fn);
	void AddAudioToCurrent(const CString& fn);
	void AddSubtitleToCurrent(const CString& fn);

protected:
	[[nodiscard]] virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);

	[[nodiscard]] virtual COLORREF ColorThemeRGB(const int iR, const int iG, const int iB) const;
	[[nodiscard]] virtual int ScaleX(const int x) const;
	[[nodiscard]] virtual int ScaleY(const int y) const;

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnWindowPosChanged(WINDOWPOS* const lpwndpos);
	afx_msg void OnSize(const UINT nType, const int cx, const int cy);
	afx_msg void OnLvnKeyDown(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnNMDblclkList(NMHDR* const pNMHDR, LRESULT* const pResult);
	//afx_msg void OnLvnKeydownList(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnCustomdrawList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnDrawItem(const int nIDCtl, const LPDRAWITEMSTRUCT lpDrawItemStruct);
	afx_msg BOOL OnPlayPlay(const UINT nID);
	afx_msg void OnBeginDrag(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnMouseMove(const UINT nFlags, const CPoint point);
	afx_msg void OnMouseLeave();
	afx_msg void OnPaint();
	afx_msg void OnLButtonDblClk(const UINT nFlags, const CPoint point);
	afx_msg void OnLButtonDown(const UINT nFlags, const CPoint point);
	afx_msg void OnLButtonUp(const UINT nFlags, const CPoint point);
	afx_msg BOOL OnToolTipNotify(const UINT id, NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnTimer(const UINT_PTR nIDEvent);
	afx_msg void OnContextMenu([[maybe_unused]] CWnd* const pWnd, [[maybe_unused]] CPoint point);
	afx_msg void OnLvnBeginlabeleditList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnLvnEndlabeleditList(NMHDR* const pNMHDR, LRESULT* const pResult);
	afx_msg void OnMeasureItem(const int nIDCtl, const LPMEASUREITEMSTRUCT lpMeasureItemStruct);
	afx_msg void OnSetFocus(CWnd* const pOldWnd);

	virtual void Invalidate() { m_list.Invalidate(); }

	void PasteFromClipboard();
protected:
	void CopyToClipboard();

	bool m_bDrawDragImage{ false };
	bool m_bEdit{ false };
};
