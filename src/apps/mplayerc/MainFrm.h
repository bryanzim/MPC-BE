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
#include <cstddef>


#include "Misc.h"
#include "PlayerChildView.h"
#include "PlayerPreView.h"
#include "PlayerFlyBar.h"
#include "PlayerSeekBar.h"
#include "PlayerToolBar.h"
#include "PlayerInfoBar.h"
#include "PlayerStatusBar.h"
#include "PlayerSubresyncBar.h"
#include "PlayerPlaylistBar.h"
#include "PlayerCaptureBar.h"
#include "PlayerNavigationBar.h"
#include "PlayerShaderEditorBar.h"
#include "PPageSheet.h"
#include "PPageFileInfoSheet.h"
#include "OpenMediaData.h"
#include "FileDropTarget.h"
#include "KeyProvider.h"
#include "PlayerYtDlp.h"
#include "SvgHelper.h"
#include "HistoryDlg.h"

#include "mplayerc.h"
#include "HistoryFile.h"

#include "DSUtil/DSMPropertyBag.h"
#include "DSUtil/FontInstaller.h"
#include "DSUtil/SimpleBuffer.h"
#include "SubPic/ISubPic.h"

#include "BaseGraph.h"
#include "ShockwaveGraph.h"

#include <IChapterInfo.h>
#include <IKeyFrameInfo.h>
#include <IBufferInfo.h>
#include <ID3DFullscreenControl.h>
#include <HighDPI.h>

#include "WebServer.h"
#include <d3d9.h>
#include <vmr9.h>
#include <evr.h>
#include <evr9.h>
#include <Il21dec.h>
#include "OSD.h"
#include "LcdSupport.h"
#include "MpcApi.h"
#include "filters/renderer/SyncClock/SyncClock.h"
#include "filters/transform/DecSSFilter/IfoFile.h"
#include "IDirectVobSub.h"
#include <ExtLib/ui/sizecbar/scbarg.h>
#include <afxinet.h>
#include "ColorControl.h"
#include "RateControl.h"
#include "DiskImage.h"
#include <filters/renderer/VideoRenderers/AllocatorCommon.h>
#include "MediaControls.h"
#include <limits>
#include <atomic>

#define USE_MEDIAINFO_STATIC
#include <MediaInfo/MediaInfo.h>

#include <filesystem>

class CFullscreenWnd;
struct ID3DFullscreenControl;
struct TunerScanData;
class CComPropertySheet;

enum PMODE {
	PM_NONE,
	PM_FILE,
	PM_DVD,
	PM_CAPTURE
};

interface __declspec(uuid("6E8D4A21-310C-11d0-B79A-00AA003767A7")) // IID_IAMLine21Decoder
IAMLine21Decoder_2 :
public IAMLine21Decoder {};

/*
class CKeyFrameFinderThread : public CWinThread, public CCritSec
{
	DECLARE_DYNCREATE(CKeyFrameFinderThread);

public:
	explicit CKeyFrameFinderThread() {}

	CUIntArray m_kfs; // protected by (CCritSec*)this

	BOOL InitInstance();
	int ExitInstance();

	DECLARE_MESSAGE_MAP()
	afx_msg void OnExit(WPARAM wParam, LPARAM lParam);
	afx_msg void OnIndex(WPARAM wParam, LPARAM lParam);
	afx_msg void OnBreak(WPARAM wParam, LPARAM lParam);
};
*/

interface ISubClock;

class CMainFrame : public CFrameWnd, public CDropTarget, public CDPI
{
	friend class CPPageFileInfoSheet;
	friend class CPPageLogo;
	friend class CChildView;
	friend class CThumbsTaskDlg;
	friend class CShaderEditorDlg;
	friend class CTextPassThruFilter;
	friend class CWebClientSocket;
	friend class CGraphThread;
	friend class CPPageSubtitles;
	friend class CPPageSoundProcessing;
	friend class CPPageInterface;
	friend class CMPlayerCApp;
	friend class CPlayerPlaylistBar;
	friend class CPPageSync;
	friend class CPPageVideo;
	friend class CMediaControls;

	// TODO: wrap these graph objects into a class to make it look cleaner

	CComPtr<IGraphBuilder2>         m_pGB;
	CComQIPtr<IMediaControl>        m_pMC;
	CComQIPtr<IMediaEventEx>        m_pME;

	CComQIPtr<IVideoWindow>         m_pVW;
	CComQIPtr<IBasicVideo>          m_pBV;
	CComQIPtr<IBasicAudio>          m_pBA;
	CComQIPtr<IMediaSeeking>        m_pMS;
	CComQIPtr<IVideoFrameStep>      m_pFS;
	CComQIPtr<IQualProp, &IID_IQualProp> m_pQP;
	CComQIPtr<IAMOpenProgress>      m_pAMOP;

	CComQIPtr<IDvdControl2>         m_pDVDC;
	CComQIPtr<IDvdInfo2>            m_pDVDI;

	// SmarkSeek
	CComPtr<IGraphBuilder2>         m_pGB_preview;
	CComQIPtr<IMediaControl>        m_pMC_preview;
	CComQIPtr<IMediaSeeking>        m_pMS_preview;
	CComQIPtr<IVideoWindow>         m_pVW_preview;
	CComQIPtr<IBasicVideo>          m_pBV_preview;
	CComQIPtr<IDvdControl2>         m_pDVDC_preview;
	CComQIPtr<IDvdInfo2>            m_pDVDI_preview; // VtX: usually not necessary but may sometimes be necessary.
	CComPtr<IMFVideoDisplayControl> m_pMFVDC_preview;
	CComPtr<IAllocatorPresenter>    m_pCAP_preview;
	//

	CComPtr<ICaptureGraphBuilder2>  m_pCGB;
	CStringW                        m_VidDispName, m_AudDispName;
	CComPtr<IBaseFilter>            m_pVidCap, m_pAudCap;
	CComPtr<IAMStreamConfig>        m_pAMVSCCap, m_pAMVSCPrev, m_pAMASC;
	CComPtr<IAMCrossbar>            m_pAMXBar;
	CComPtr<IAMTVTuner>             m_pAMTuner;
	CComPtr<IAMDroppedFrames>       m_pAMDF;

	CComPtr<IVMRMixerControl9>      m_pVMRMC9;
	CComPtr<IMFVideoDisplayControl> m_pMFVDC;
	CComPtr<IMFVideoProcessor>      m_pMFVP;
	CComPtr<IMFVideoMixerBitmap>    m_pMFVMB;

	CComPtr<IAMLine21Decoder_2>     m_pLN21;
	CComPtr<IVMRWindowlessControl9> m_pVMRWC;

	CComPtr<ID3DFullscreenControl>	m_pD3DFS;

	CComPtr<IPlaybackNotify>		m_pPlaybackNotify;

	CComPtr<IMadVRTextOsd>			m_pMVTO;

	CComPtr<IAllocatorPresenter>	m_pCAP;
	CLSID m_clsidCAP{ GUID_NULL };

	CComPtr<IMadVRSubclassReplacement> m_pMVRSR;
	CComPtr<IMadVRSettings> m_pMVRS;
	CComPtr<IMadVRCommand> m_pMVRC;
	CComPtr<IMadVRInfo> m_pMVRI;
	CComPtr<IMadVRFrameGrabber> m_pMVRFG;

	CComQIPtr<IBaseFilter>			m_pMainSourceFilter;
	CComQIPtr<IBaseFilter>			m_pSwitcherFilter;
	CComQIPtr<IFileSourceFilter>	m_pMainFSF;
	CComQIPtr<IKeyFrameInfo>		m_pKFI;
	std::array<CComQIPtr<IAMMediaContent, &IID_IAMMediaContent>, 2U> m_pAMMC;

	CComQIPtr<IDirectVobSub>		m_pDVS;

	bool							m_bMainIsMPEGSplitter;

	// external fonts

	CFontInstaller m_FontInstaller;

	// subtitles

	CCritSec m_csSubLock;
	std::list<CComPtr<ISubStream>> m_pSubStreams;
	std::list<ISubStream*> m_ExternalSubstreams;
	int m_iSubtitleSel; // if (m_iSubtitleSel & 0x80000000) - disabled
	CComPtr<ISubStream> m_pCurrentSubStream;

	// windowing
	int m_iVideoSize;
	CRect m_lastWindowRect;
	CPoint m_lastMouseMove, m_lastMouseMoveFullScreen;

	CRect m_rcDesktop;

	void ShowControls(const int nCS, const bool fSave = true);
	void CalcControlsSize(CSize& cSize);

	bool m_bDelaySetOutputRect{ false };
	void SetDefaultWindowRect(const int iMonitor, const bool bLastCall);
	void SetDefaultFullscreenState();
	void RestoreDefaultWindowRect();
	void ZoomVideoWindow(const bool snap = true, const double scale = -1);
	[[nodiscard]] double GetZoomAutoFitScale() const;
	[[nodiscard]] CRect GetInvisibleBorderSize() const;
	void ClampWindowRect(RECT& windowRect);

	void SetAlwaysOnTop(const int i);

	COLORREF m_colMenuBk;
	HBRUSH m_hMainMenuBrush{ nullptr };
	HBRUSH m_hPopupMenuBrush{ nullptr };

	COLORREF m_colTitleBk{};
	const COLORREF m_colTitleBkSystem{ 0xFFFFFFFF };

	CMenu m_popupMainMenu;
	CMenu m_popupMenu;
	CMenu m_openCDsMenu;
	CMenu m_recentfilesMenu;
	CMenu m_languageMenu;
	CMenu m_filtersMenu;
	CMenu m_shadersMenu;
	CMenu m_AudioMenu;
	CMenu m_SubtitlesMenu;
	CMenu m_VideoStreamsMenu;
	CMenu m_chaptersMenu;
	CMenu m_favoritesMenu;
	CMenu m_RButtonMenu;
	CMenu m_VideoFrameMenu;
	CMenu m_PanScanMenu;
	CMenu m_ShadersMenu;
	CMenu m_AfterPlaybackMenu;
	CMenu m_NavigateMenu;

	// dynamic menus
	void MakeEmptySubMenu(CMenu& menu);
	void SetupOpenCDSubMenu();
	void SetupFiltersSubMenu();
	void SetupAudioSubMenu();
	void SetupAudioRButtonMenu();
	void SetupSubtitlesSubMenu();
	void SetupSubtitlesRButtonMenu();
	void SetupAudioTracksSubMenu();
	void SetupSubtitleTracksSubMenu();
	void SetupVideoStreamsSubMenu();
	void SetupNavChaptersSubMenu();
	void SetupFavoritesSubMenu();
	void SetupRecentFilesSubMenu();
	void SetupLanguageMenu();

	[[nodiscard]] IBaseFilter* FindSwitcherFilter() const;
	void SetupAMStreamSubMenu(CMenu& submenu, const UINT id, const DWORD dwSelGroup);
	void SelectAMStream(const UINT id, const DWORD dwSelGroup);

	#define SUBTITLE_GROUP 2
	void SetupSubtilesAMStreamSubMenu(CMenu& submenu, const UINT id);
	void SelectSubtilesAMStream(const UINT id);

	std::vector<CComQIPtr<IUnknown, &IID_IUnknown>> m_pparray;
	std::vector<CComQIPtr<IAMStreamSelect>> m_ssarray;

	struct Stream {
		int  Filter{ 0 };
		int  Index{ 0 };
		int Num{ -1 };
		int Sel{ -1 };
		bool Ext{ false };
		bool forced{ false };
		bool def{ false };
		CString Name;
	};

	BOOL SelectMatchTrack(const std::vector<Stream>& Tracks, const CString pattern, const BOOL bExtPrior, std::size_t& nIdx, const bool bAddForcedAndDefault = true);

	std::vector<Stream> m_SubtitlesStreams;
	void SubFlags(const CString strname, bool& forced, bool& def);
	[[nodiscard]] std::size_t GetSubSelIdx();
	int m_nInternalSubsCount;
	int m_nSelSub2;

	static constexpr std::size_t NO_SUBTITLES_INDEX{ static_cast<std::size_t>(std::numeric_limits<UINT>::max()) };

	// chapters (file mode)
	CComPtr<IDSMChapterBag> m_pCB;
	ULONG m_chapterTitleNum{ 0U };
	void SetupChapters();

	//

	void AddTextPassThruFilter();

	int m_nLoops;
	REFERENCE_TIME m_abRepeatPositionA, m_abRepeatPositionB, m_fileEndPosition;
	bool m_abRepeatPositionAEnabled, m_abRepeatPositionBEnabled;

	bool m_bCustomGraph;
	bool m_bShockwaveGraph;

	CComPtr<ISubClock> m_pSubClock;

	bool m_bFrameSteppingActive;
	int m_nStepForwardCount;
	REFERENCE_TIME m_rtStepForwardStart;
	int m_nVolumeBeforeFrameStepping;

	bool m_bEndOfStream;
	bool m_bGraphEventComplete;

	bool m_bBuffering;

	bool m_bLiveWM;

	void SendStatusMessage(const CString& msg, const int nTimeOut);
	void SendStatusCompactPath(const CString& path);

	CString m_playingmsg, m_closingmsg;

	REFERENCE_TIME m_rtDurationOverride;

	CComPtr<IUnknown> m_pProv;

	void CleanGraph();

	void ShowOptions(const int idPage = 0);

	[[nodiscard]] HRESULT GetDisplayedImage(CSimpleBlock<BYTE>& dib, CString& errmsg) const;
	[[nodiscard]] HRESULT GetCurrentFrame(CSimpleBlock<BYTE>& dib, CString& errmsg);
	[[nodiscard]] HRESULT GetOriginalFrame(CSimpleBlock<BYTE>& dib, CString& errmsg);
	[[nodiscard]] HRESULT RenderCurrentSubtitles(BYTE* const pData);
	[[nodiscard]] bool SaveDIB(const LPCWSTR fn, BYTE* const pData, const long size);
	[[nodiscard]] bool IsRendererCompatibleWithSaveImage() const;
	void SaveImage(const LPCWSTR fn, const bool displayed);
	void SaveThumbnails(const LPCWSTR fn);
	//

	std::unique_ptr<CWebServer> m_pWebServer;
	PMODE m_ePlaybackMode;
	ULONG m_lCurrentChapter;
	ULONG m_lChapterStartTime;

	bool m_bWasPausedOnMinimizedVideo{ false };

	bool m_bBeginCapture{ false };
	CPoint m_beginCapturePoint;

public:
	enum {
		TIMER_STREAMPOSPOLLER = 1,
		TIMER_STREAMPOSPOLLER2,
		TIMER_FULLSCREENCONTROLBARHIDER,
		TIMER_MOUSEHIDER,
		TIMER_STATS,
		TIMER_STATUSERASER,
		TIMER_FLYBARWINDOWHIDER,
		TIMER_DM_AUTOCHANGING,
		TIMER_PAUSE,
		TIMER_MOUSE_LEFT_LONGPRESS_SPEED
	};

	void SetColorMenu();
	void SetColorMenu(CMenu& menu);

	void SetColorTitle(const bool bSystemOnly = false);

	void StartWebServer(const int nPort);
	void StopWebServer();

	[[nodiscard]] constexpr PMODE GetPlaybackMode() const noexcept { return m_ePlaybackMode; }
	void SetPlaybackMode(const PMODE eNewStatus);
	[[nodiscard]] bool IsMuted() {
		return m_wndToolBar.GetVolume() == -10000;
	}
	[[nodiscard]] int GetVolume() const {
		return m_wndToolBar.m_volctrl.GetPos();
	}
	void SetBalance(const int balance);

	HWND m_hWnd_toolbar;

public:
	explicit CMainFrame();
	DECLARE_DYNAMIC(CMainFrame)

	// Attributes
public:
	bool m_bFullScreen;
	bool m_bFullScreenChangingMode;
	bool m_bFirstFSAfterLaunchOnFullScreen;
	bool m_bStartInD3DFullscreen;
	bool m_bHideCursor;

	CComPtr<IBaseFilter> m_pRefClock; // Adjustable reference clock. GothSync
	CComPtr<ISyncClock> m_pSyncClock;

	[[nodiscard]] bool IsFrameLessWindow() const   {
		return(m_bFullScreen || (AfxGetAppSettings().iCaptionMenuMode == MODE_BORDERLESS));
	}
	[[nodiscard]] bool IsCaptionHidden() const   {//If no caption, there is no menu bar. But if is no menu bar, then the caption can be.
		return(!m_bFullScreen && (AfxGetAppSettings().iCaptionMenuMode > MODE_HIDEMENU));//!=MODE_SHOWCAPTIONMENU && !=MODE_HIDEMENU
	}
	[[nodiscard]] bool IsMainMenuVisible() const   {
		return GetMenuBarVisibility() == AFX_MBV_KEEPVISIBLE;
	}
	[[nodiscard]] bool IsSomethingLoaded() const   {
		return(((m_eMediaLoadState == MLS_LOADING) || (m_eMediaLoadState == MLS_LOADED)) && !IsD3DFullScreenMode());
	}
	[[nodiscard]] bool IsPlaylistEmpty() const {
		return(m_wndPlaylistBar.GetCount() == 0U);
	}
	[[nodiscard]] bool IsInteractiveVideo() const   {
		return(m_bShockwaveGraph);
	}

	[[nodiscard]] bool IsD3DFullScreenMode() const;
	[[nodiscard]] bool CursorOnD3DFullScreenWindow() const;
	[[nodiscard]] bool CanShowDialog() const;
	void DestroyD3DWindow();

	CControlBar* m_pLastBar;

	[[nodiscard]] static bool GetCurDispMode(dispmode& dm, const CString& DisplayName);
	[[nodiscard]] static bool GetDispMode(const DWORD iModeNum, dispmode& dm, const CString& DisplayName);

	void UpdateWindowTitle();

private:
	void SetDispMode(const dispmode& dm, const CString& DisplayName, const BOOL bForceRegistryMode = FALSE);

	MPC_LOADSTATE	m_eMediaLoadState;
	bool			m_bClosingState;
	bool			m_bAudioOnly;

	BOOL		 m_bNextIsOpened{ static_cast<BOOL>(FALSE) };

	CString					m_LastOpenFile;
	std::unique_ptr<OpenMediaData> m_lastOMD;

	CString m_LastOpenBDPath, m_BDLabel;
	HMONITOR m_LastWindow_HM;

	double m_PlaybackRate;

	double m_ZoomX, m_ZoomY, m_PosX, m_PosY;
	int m_iDefRotation;

	struct {
		SessionInfo Session;           // data for history

		CStringW FileName;             // file name without path
		CStringW RenderedPath;         // real path to media data (relevant for YouTube and others)
		bool     bUpdateTitle{ false }; // radio broadcast is possible and the title change should be checked

		void Clear() {
			Session.NewPath(L"");
			FileName.Empty();
			RenderedPath.Empty();
			bUpdateTitle = false;
		}
	} m_PlaybackInfo;
	SessionInfo& m_SessionInfo{ m_PlaybackInfo.Session }; // data for history

	DVD_DOMAIN m_iDVDDomain;
	DWORD m_iDVDTitle{ 0U };
	DWORD m_iDVDTitleForHistory{ 0U };
	bool m_bDVDStillOn{ false };
	bool m_bDVDRestorePos{ false };
	std::vector<CStringW> m_RecentPaths; // used in SetupRecentFilesSubMenu and OnRecentFile
	std::list<SessionInfo> m_FavFiles;   // used in SetupFavoritesSubMenu and OnFavoritesFile
	std::list<SessionInfo> m_FavDVDs;    // used in SetupFavoritesSubMenu and OnFavoritesDVD

	[[nodiscard]] LPCWSTR GetFileNameOrTitleOrPath() const {
		return
			m_PlaybackInfo.FileName.GetLength() ? m_PlaybackInfo.FileName.GetString() :
			m_SessionInfo.Title.GetLength() ? m_SessionInfo.Title.GetString() :
			m_SessionInfo.Path.GetString();
	}
	[[nodiscard]] LPCWSTR GetTitleOrFileNameOrPath() const {
		return
			m_SessionInfo.Title.GetLength() ? m_SessionInfo.Title.GetString() :
			m_PlaybackInfo.FileName.GetLength() ? m_PlaybackInfo.FileName.GetString() :
			m_SessionInfo.Path.GetString();
	}

	bool m_bOpening{ false };

	void CheckMediaInfoFps(const OpenFileData* const pFileData, const OpenDVDData* const pDVDData);
	[[nodiscard]] CStringW CheckOpenYtDlp(OpenFileData& ofd);

	// Operations
	bool OpenMediaPrivate(std::unique_ptr<OpenMediaData>& pOMD);
	void CloseMediaPrivate();
	void DoTunerScan(TunerScanData* const pTSD);

	CWnd *GetModalParent() { return this; }

	[[nodiscard]] CString OpenCreateGraphObject(OpenMediaData* const pOMD);
	[[nodiscard]] CString OpenFile(OpenFileData* const pOFD, const CStringW& youtubeUrl);
	[[nodiscard]] CString OpenDVD(OpenDVDData* const pODD);
	[[nodiscard]] CString OpenCapture(OpenDeviceData* const pODD);
	[[nodiscard]] HRESULT OpenBDAGraph();
	void OpenCustomizeGraph();
	void OpenSetupVideo();
	void OpenSetupAudio();
	void OpenSetupAudioStream();
	void OpenSetupSubStream(OpenMediaData* const pOMD);
	void OpenSetupInfoBar();
	void OpenSetupStatsBar();
	void OpenSetupStatusBar();
	// void OpenSetupToolBar();
	void OpenSetupCaptureBar();

	void AutoChangeMonitorMode();
	double m_dMediaInfoFPS;
	bool m_bNeedAutoChangeMonitorMode{ false };

	[[nodiscard]] bool GraphEventComplete();

	CGraphThread* m_pGraphThread;
	bool m_bOpenedThruThread;

	void LoadKeyFrames();
	std::vector<REFERENCE_TIME> m_kfs;

	bool m_fOpeningAborted;
	bool m_bWasSnapped;

	UINT	m_flastnID;
	bool	m_bfirstPlay;

	struct touchPoint {
		LONG  x_start{ 0 };
		LONG  y_start{ 0 };
		LONG  x_end{ 0 };
		LONG  y_end{ 0 };
		DWORD dwID{ static_cast<DWORD>(DWORD_MAX) };
	};

	struct touchScreen {
		#define MAXTOUCHPOINTS 10

		std::array<touchPoint, MAXTOUCHPOINTS> point;
		bool moving{ false };

		[[nodiscard]] int FindById(const DWORD dwID) const   {
			for (int i{ 0 }; i < MAXTOUCHPOINTS; ++i) {
				if (point[i].dwID == dwID) {
					return i;
				}
			}

			return -1;
		}

		[[nodiscard]] const int Add(const DWORD dwID, const LONG x, const LONG y) {
			if (FindById(dwID) == -1) {
				for (int i{ 0 }; i < MAXTOUCHPOINTS; ++i) {
					if (point[i].dwID == DWORD_MAX) {
						point[i].dwID    = dwID;
						point[i].x_start = x;
						point[i].y_start = y;

						return i;
					}
				}
			}

			return -1;
		}

		[[nodiscard]] const int Down(const DWORD dwID, const LONG x, const LONG y) {
			const int index{ static_cast<int>(FindById(dwID)) };
			if (index != -1) {
				point[index].x_end = x;
				point[index].y_end = y;
			}

			return index;
		}

		[[nodiscard]] const int Count() const {
			int cnt{ 0 };
			for (int i{ 0 }; i < MAXTOUCHPOINTS; ++i) {
				if (point[i].dwID != DWORD_MAX) {
					++cnt;
				}
			}

			return cnt;
		}

		[[nodiscard]] const int CountEnd() const {
			int cnt{ 0 };
			for (int i{ 0 }; i < MAXTOUCHPOINTS; ++i) {
				if ((point[i].dwID != DWORD_MAX) && (point[i].x_end != 0)) {
					++cnt;
				}
			}

			return cnt;
		}

		[[nodiscard]] const bool Delete(const DWORD dwID) {
			const int index{ static_cast<int>(FindById(dwID)) };
			return Delete(index);
		}

		[[nodiscard]] const bool Delete(const int index) {
			if ((index >= 0) && (index < MAXTOUCHPOINTS)
					&& (point[index].dwID != DWORD_MAX)) {
				point[index].x_start = 0;
				point[index].y_start = 0;
				point[index].x_end   = 0;
				point[index].y_end   = 0;
				point[index].dwID    = DWORD_MAX;

				return true;
			}
			return false;
		}

		void Empty() {
			for (int i{ 0 }; i < MAXTOUCHPOINTS; ++i) {
				point[i].x_start = 0;
				point[i].y_start = 0;
				point[i].x_end   = 0;
				point[i].y_end   = 0;
				point[i].dwID    = DWORD_MAX;
			}

			moving = false;
		}
	};
	touchScreen m_touchScreen;

public:
	[[nodiscard]] BOOL OpenCurPlaylistItem(const REFERENCE_TIME rtStart = INVALID_TIME, const BOOL bAddRecent = TRUE);
	[[nodiscard]] BOOL OpenFile(const CString fname, const REFERENCE_TIME rtStart = INVALID_TIME, const BOOL bAddRecent = TRUE);
	void OpenMedia(std::unique_ptr<OpenMediaData> pOMD);
	void PlayFavoriteFile(const SessionInfo fav);
	void PlayFavoriteDVD(const SessionInfo fav);
	[[nodiscard]] bool ResizeDevice();
	[[nodiscard]] bool ResetDevice();
	[[nodiscard]] bool DisplayChange();
	void CloseMedia(const BOOL bNextIsOpened = FALSE);
	void StartTunerScan(std::unique_ptr<TunerScanData>& pTSD);
	void StopTunerScan();

	void AddCurDevToPlaylist();

	bool m_bTrayIcon;
	void ShowTrayIcon(const bool fShow);
	void SetTrayTip(const CStringW& str);

	[[nodiscard]] CSize GetVideoSize() const;

	[[nodiscard]] COLORREF ColorBrightness(const int lSkale, const COLORREF color);

	void ToggleFullscreen(const bool fToNearest, const bool fSwitchScreenResWhenHasTo);
	void ToggleD3DFullscreen(const bool fSwitchScreenResWhenHasTo);

	void MoveVideoWindow(const bool bShowStats = false, const bool bForcedSetVideoRect = false);
	void SetPreviewVideoPosition();

	void RepaintVideo(const bool bForceRepaint = false);
	void HideVideoWindow(const bool fHide);

	[[nodiscard]] OAFilterState GetMediaState() const;
	[[nodiscard]] REFERENCE_TIME GetPos() const, GetDur() const;
	[[nodiscard]] bool GetNeighbouringKeyFrames(const REFERENCE_TIME rtTarget, std::pair<REFERENCE_TIME, REFERENCE_TIME>& keyframes) const;
	[[nodiscard]] const REFERENCE_TIME GetClosestKeyFrame(const REFERENCE_TIME rtTarget);
	void SeekTo(const REFERENCE_TIME rt, const bool bShowOSD = true);
	[[nodiscard]] bool ValidateSeek(const REFERENCE_TIME rtPos, const REFERENCE_TIME rtStop);
	void MatroskaLoadKeyFrames();

	[[nodiscard]] bool GetBufferingProgress(int* const Progress = nullptr) const;

	void ApplySubpicSettings();
	void ApplyExraRendererSettings();

	// subtitle streams order function
	[[nodiscard]] bool LoadSubtitle(const CExtraFileItem& subItem, ISubStream ** const actualStream = nullptr, const bool bAutoLoad = true);

	void UpdateSubtitle(const bool fDisplayMessage = false, const bool fApplyDefStyle = false);
	void SetSubtitle(ISubStream* const pSubStream, const int iSubtitleSel = -1, const bool fApplyDefStyle = false);
	void ReplaceSubtitle(ISubStream* const pSubStreamOld, ISubStream* const pSubStreamNew);
	void InvalidateSubtitle(const DWORD_PTR nSubtitleId = -1, const REFERENCE_TIME rtInvalidate = -1);
	void ReloadSubtitle();
	void ToggleSubtitleOnOff(const bool bDisplayMessage = false);

	void UpdateSubDefaultStyle();

	void SetAudioTrackIdx(const int index);
	void SetSubtitleTrackIdx(const int index);

	[[nodiscard]] int GetAudioTrackIdx() const;
	[[nodiscard]] int GetSubtitleTrackIdx() const;

	bool m_bToggleShader;
	bool m_bToggleShaderScreenSpace;
	std::list<ShaderC> m_ShaderCashe;
	[[nodiscard]] ShaderC* GetShader(const LPCWSTR label, const bool bD3D11);
	[[nodiscard]] bool SaveShaderFile(ShaderC* const shader, const bool bD3D11);
	[[nodiscard]] bool DeleteShaderFile(const LPCWSTR label, const bool bD3D11);
	void TidyShaderCashe();
	void SetShaders();

	// capturing
	bool m_bCapturing;
	HRESULT BuildCapture(IPin* const pPin, IBaseFilter* const pBF[3], const GUID& majortype, AM_MEDIA_TYPE* const pmt); // pBF: 0 buff, 1 enc, 2 mux, pmt is for 1 enc
	[[nodiscard]] bool BuildToCapturePreviewPin(
		IBaseFilter* const pVidCap, IPin** const pVidCapPin, IPin** const pVidPrevPin,
		IBaseFilter* const pAudCap, IPin** const pAudCapPin, IPin** const pAudPrevPin);
	[[nodiscard]] bool BuildGraphVideoAudio(const int fVPreview, const bool fVCapture, const int fAPreview, const bool fACapture);
	[[nodiscard]] bool StartCapture();
	[[nodiscard]] bool StopCapture();

	[[nodiscard]] bool DoAfterPlaybackEvent();
	void ParseDirs(std::list<CString>& sl);
	[[nodiscard]] int SearchInDir(const bool bForward);

	[[nodiscard]] virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
	[[nodiscard]] virtual BOOL PreTranslateMessage(MSG* const pMsg);
	[[nodiscard]] virtual BOOL OnCmdMsg(const UINT nID, const int nCode, void* const pExtra, AFX_CMDHANDLERINFO* const pHandlerInfo);
	virtual void RecalcLayout(const BOOL bNotify = TRUE);

	[[nodiscard]] BOOL OnTouchInput(const CPoint pt, const int nInputNumber, const int nInputsCount, const PTOUCHINPUT pInput);

	[[nodiscard]] LPCWSTR GetTextForBar(const int style) const;
	void UpdateTitle();

	// Dvb capture
	void DisplayCurrentChannelOSD();
	void DisplayCurrentChannelInfo();

	[[nodiscard]] bool CheckABRepeat(REFERENCE_TIME& aPos, REFERENCE_TIME& bPos, bool& aEnabled, bool& bEnabled);
	void PerformABRepeat();
	void DisableABRepeat();

	// Implementation
public:
	virtual ~CMainFrame();
#ifdef _DEBUG
	virtual void AssertValid() const;
	virtual void Dump(CDumpContext& dc) const;
#endif

private: // control bar embedded members

	CChildView m_wndView;

	CPlayerSeekBar m_wndSeekBar;
	CPlayerInfoBar m_wndInfoBar;
	CPlayerInfoBar m_wndStatsBar;
	CPlayerStatusBar m_wndStatusBar;
	std::vector<CControlBar*> m_bars;

	CPlayerSubresyncBar m_wndSubresyncBar;
	CPlayerCaptureBar m_wndCaptureBar;
	CPlayerNavigationBar m_wndNavigationBar;
	CPlayerShaderEditorBar m_wndShaderEditorBar;
	std::vector<CSizingControlBar*> m_dockingbars;

	std::vector<CSizingControlBar*> m_dockingbarsVisible;

	std::unique_ptr<CHistoryDlg> m_pHistoryDlg;

	CFileDropTarget m_fileDropTarget;
	// TODO
	[[nodiscard]] DROPEFFECT OnDragEnter(COleDataObject* const pDataObject, const DWORD dwKeyState, const CPoint point);
	[[nodiscard]] DROPEFFECT OnDragOver(COleDataObject* const pDataObject, const DWORD dwKeyState, const CPoint point);
	[[nodiscard]] BOOL OnDrop(COleDataObject* const pDataObject, const DROPEFFECT dropEffect, const CPoint point);
	[[nodiscard]] DROPEFFECT OnDropEx(COleDataObject* const pDataObject, const DROPEFFECT dropDefault, const DROPEFFECT dropList, const CPoint point);
	void OnDragLeave();
	[[nodiscard]] DROPEFFECT OnDragScroll(const DWORD dwKeyState, const CPoint point);

	const UINT CF_URLA{ static_cast<UINT>(::RegisterClipboardFormatW(CFSTR_INETURLA)) };
	const UINT CF_URLW{ static_cast<UINT>(::RegisterClipboardFormatW(CFSTR_INETURLW)) };
	void DropFiles(std::list<CString>& slFiles);

	void RestoreControlBars();
	void SaveControlBars();

	// Generated message map functions

	DECLARE_MESSAGE_MAP()

public:
	afx_msg int OnCreate(const LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnDestroy();

	afx_msg LRESULT OnTaskBarRestart([[maybe_unused]] const WPARAM wParam, [[maybe_unused]] const LPARAM lParam);
	afx_msg LRESULT OnNotifyIcon(const WPARAM wParam, const LPARAM lParam);
	afx_msg LRESULT OnTaskBarThumbnailsCreate([[maybe_unused]] const WPARAM wParam, [[maybe_unused]] const LPARAM lParam);
	afx_msg LRESULT OnQueryCancelAutoPlay(const WPARAM wParam, const LPARAM lParam);
	afx_msg LRESULT OnDwmSendIconicThumbnail(const WPARAM wParam, const LPARAM lParam);
	afx_msg LRESULT OnDwmSendIconicLivePreviewBitmap([[maybe_unused]] const WPARAM wParam, [[maybe_unused]] const LPARAM lParam);
	afx_msg void OnSetFocus(CWnd* const pOldWnd);
	afx_msg void OnGetMinMaxInfo(MINMAXINFO* const lpMMI);

	afx_msg void ClipRectToMonitor(const LPRECT prc);
	int snap_x, snap_y;
	BOOL m_bWndZoomed;
	RECT rc_forceNP;

	afx_msg void OnEnterSizeMove();
	afx_msg void OnMoving(const UINT fwSide, const LPRECT pRect);
	afx_msg void OnMove(const int x, const int y);
	afx_msg void OnSizing(const UINT nSide, const LPRECT pRect);
	afx_msg void OnSize(const UINT nType, const int cx, const int cy);

	afx_msg void OnDisplayChange();
	afx_msg void OnWindowPosChanging(WINDOWPOS* const lpwndpos);
	afx_msg BOOL OnQueryEndSession();

	[[nodiscard]] LRESULT OnDpiChanged(const WPARAM wParam, const LPARAM lParam);
	[[nodiscard]] LRESULT OnDwmCompositionChanged(const WPARAM wParam, const LPARAM lParam);

	afx_msg void OnSysCommand(const UINT nID, const LPARAM lParam);
	afx_msg void OnActivateApp(const BOOL bActive, const DWORD dwThreadID);
	afx_msg LRESULT OnAppCommand(const WPARAM wParam, const LPARAM lParam);
	afx_msg void OnRawInput(const UINT nInputcode, const HRAWINPUT hRawInput);

	afx_msg LRESULT OnHotKey(const WPARAM wParam, const LPARAM lParam);

	afx_msg void OnTimer(const UINT_PTR nIDEvent);

	afx_msg LRESULT OnGraphNotify(const WPARAM wParam, const LPARAM lParam);
	afx_msg LRESULT OnResizeDevice(const WPARAM wParam, const LPARAM lParam);
	afx_msg LRESULT OnResetDevice(const WPARAM wParam, const LPARAM lParam);

	afx_msg LRESULT OnPostOpen(const WPARAM wParam, const LPARAM lParam);

	afx_msg void SaveAppSettings();

	[[nodiscard]] BOOL MouseMessage(const UINT id, const UINT nFlags, const CPoint point);

	afx_msg void OnLButtonDown(const UINT nFlags, const CPoint point);
	afx_msg void OnLButtonUp(const UINT nFlags, const CPoint point);
	afx_msg void OnLButtonDblClk(const UINT nFlags, const CPoint point);
	afx_msg void OnMButtonDown(const UINT nFlags, const CPoint point);
	afx_msg void OnMButtonUp(const UINT nFlags, const CPoint point);
	afx_msg void OnRButtonDown(const UINT nFlags, const CPoint point);
	afx_msg void OnRButtonUp(const UINT nFlags, const CPoint point);
	afx_msg LRESULT OnXButtonDown(const WPARAM wParam, const LPARAM lParam);
	afx_msg LRESULT OnXButtonUp(const WPARAM wParam, const LPARAM lParam);
	afx_msg BOOL OnMouseWheel(const UINT nFlags, const short zDelta, CPoint pt);
	afx_msg void OnMouseHWheel(const UINT nFlags, const short zDelta, CPoint pt);
	afx_msg void OnMouseMove(const UINT nFlags, const CPoint point);

	afx_msg void OnHScroll(const UINT nSBCode, const UINT nPos, CScrollBar* const pScrollBar);

	afx_msg void OnInitMenu(CMenu* const pMenu);
	afx_msg void OnInitMenuPopup(CMenu* const pPopupMenu, const UINT nIndex, const BOOL bSysMenu);
	afx_msg void OnUnInitMenuPopup(CMenu* const pPopupMenu, const UINT nFlags);

	[[nodiscard]] BOOL OnMenu(CMenu* const pMenu);
	afx_msg void OnMenuPlayerShort();
	afx_msg void OnMenuPlayerLong();
	afx_msg void OnMenuFilters();

	afx_msg void OnMenuNavAudio();
	afx_msg void OnMenuNavSubtitle();
	afx_msg void OnMenuNavAudioOptions();
	afx_msg void OnMenuNavSubtitleOptions();
	afx_msg void OnMenuNavJumpTo();
	afx_msg void OnMenuRecentFiles();
	afx_msg void OnMenuFavorites();
	afx_msg void OnUpdateMenuNavSubtitle(CCmdUI* const pCmdUI);
	afx_msg void OnUpdateMenuNavAudio(CCmdUI* const pCmdUI);
	afx_msg void OnMenuAfterPlayback();

	afx_msg void OnUpdatePlayerStatus(CCmdUI* const pCmdUI);

	afx_msg void OnBossKey();

	afx_msg void OnStreamAudio(const UINT nID);
	afx_msg void OnStreamSub(UINT nID);
	afx_msg void OnStreamSubOnOff();
	afx_msg void OnStreamVideo(const UINT nID);

	// menu item handlers

	afx_msg void OnFileOpenQuick();
	afx_msg void OnFileOpenMedia();
	afx_msg void OnUpdateFileOpen(CCmdUI* const pCmdUI);

	[[nodiscard]] LRESULT OnMPCVRSwitchFullscreen(const WPARAM wParam, const LPARAM lParam);
	[[nodiscard]] LRESULT OnDXVAStateChange(const WPARAM wParam, const LPARAM lParam);

private:
	std::mutex m_mutex_cmdLineQueue;
	std::deque<std::vector<BYTE>> m_cmdLineQueue;
	[[nodiscard]] LRESULT HandleCmdLine(const WPARAM wParam, const LPARAM lParam);
	CAMEvent m_EventCmdLineQueue;
	CAMEvent m_ExitCmdLineQueue;
	std::thread cmdLineThread;
	void cmdLineThreadFunction();
	afx_msg BOOL OnCopyData(CWnd* const pWnd, COPYDATASTRUCT* const pCopyDataStruct);

	CMPC_Lcd m_Lcd;

	[[nodiscard]] LRESULT OnRestore(const WPARAM wParam, const LPARAM lParam);

public:
	afx_msg void OnFileOpenDVD();
	afx_msg void OnFileOpenIso();
	afx_msg void OnFileOpenDevice();
	afx_msg void OnFileOpenCD(UINT nID);
	afx_msg void OnFileReOpen();
	afx_msg void OnFileSaveAs();
	afx_msg void OnUpdateFileSaveAs(CCmdUI* const pCmdUI);
	afx_msg void OnFileSaveImage();
	afx_msg void OnUpdateFileSaveImage(CCmdUI* const pCmdUI);
	afx_msg void OnAutoSaveImage();
	afx_msg void OnAutoSaveDisplay();
	afx_msg void OnCopyImage();
	afx_msg void OnFileSaveThumbnails();
	afx_msg void OnUpdateFileSaveThumbnails(CCmdUI* const pCmdUI);
	afx_msg void OnFileLoadSubtitle();
	afx_msg void OnUpdateFileLoadSubtitle(CCmdUI* const pCmdUI);
	afx_msg void OnFileSaveSubtitle();
	afx_msg void OnUpdateFileSaveSubtitle(CCmdUI* const pCmdUI);
	afx_msg void OnFileLoadAudio();
	afx_msg void OnUpdateFileLoadAudio(CCmdUI* const pCmdUI);
	afx_msg void OnFileProperties();
	afx_msg void OnUpdateFileProperties(CCmdUI* const pCmdUI);
	afx_msg void OnFileClosePlaylist();
	afx_msg void OnFileCloseMedia(); // no menu item
	afx_msg void OnUpdateFileClose(CCmdUI* const pCmdUI);
	afx_msg void OnRepeatForever();
	afx_msg void OnUpdateRepeatForever(CCmdUI* const pCmdUI);
	afx_msg void OnABRepeat(const UINT nID);
	afx_msg void OnUpdateABRepeat(CCmdUI* const pCmdUI);

	afx_msg void OnViewCaptionmenu();
	afx_msg void OnViewNavigation();
	afx_msg void OnUpdateViewCaptionmenu(CCmdUI* const pCmdUI);
	afx_msg void OnUpdateViewNavigation(CCmdUI* const pCmdUI);
	afx_msg void OnViewControlBar(UINT nID);
	afx_msg void OnUpdateViewControlBar(CCmdUI* const pCmdUI);
	afx_msg void OnViewSubresync();
	afx_msg void OnUpdateViewSubresync(CCmdUI* const pCmdUI);
	afx_msg void OnViewPlaylist();
	afx_msg void OnUpdateViewPlaylist(CCmdUI* const pCmdUI);
	afx_msg void OnViewCapture();
	afx_msg void OnUpdateViewCapture(CCmdUI* const pCmdUI);
	afx_msg void OnViewShaderEditor();
	afx_msg void OnUpdateViewShaderEditor(CCmdUI* const pCmdUI);
	afx_msg void OnViewMinimal();
	afx_msg void OnViewCompact();
	afx_msg void OnViewNormal();
	afx_msg void OnViewFullscreen();
	afx_msg void OnViewFullscreenSecondary();
	afx_msg void OnMoveWindowToPrimaryScreen();

	void ResetMenu();
	afx_msg void OnDrawItem(const int nIDCtl, const LPDRAWITEMSTRUCT lpDrawItemStruct);
	afx_msg void OnMeasureItem(const int nIDCtl, const LPMEASUREITEMSTRUCT lpMeasureItemStruct);

	afx_msg void OnViewZoom(const UINT nID);
	afx_msg void OnUpdateViewZoom(CCmdUI* const pCmdUI);
	afx_msg void OnViewZoomAutoFit();
	afx_msg void OnViewDefaultVideoFrame(const UINT nID);
	afx_msg void OnUpdateViewDefaultVideoFrame(CCmdUI* const pCmdUI);
	afx_msg void OnViewSwitchVideoFrame();
	afx_msg void OnViewKeepaspectratio();
	afx_msg void OnUpdateViewKeepaspectratio(CCmdUI* const pCmdUI);
	afx_msg void OnViewCompMonDeskARDiff();
	afx_msg void OnUpdateViewCompMonDeskARDiff(CCmdUI* const pCmdUI);
	afx_msg void OnViewPanNScan(const UINT nID);
	afx_msg void OnUpdateViewPanNScan(CCmdUI* const pCmdUI);
	afx_msg void OnViewPanNScanPresets(UINT nID);
	afx_msg void OnUpdateViewPanNScanPresets(CCmdUI* const pCmdUI);
	afx_msg void OnViewRotate(const UINT nID);
	afx_msg void OnViewFlip();
	afx_msg void OnViewAspectRatio(const UINT nID);
	afx_msg void OnUpdateViewAspectRatio(CCmdUI* const pCmdUI);
	afx_msg void OnViewAspectRatioNext();
	afx_msg void OnUpdateViewStereo3DMode(CCmdUI* const pCmdUI);
	afx_msg void OnViewStereo3DMode(const UINT nID);
	afx_msg void OnUpdateViewSwapLeftRight(CCmdUI* const pCmdUI);
	afx_msg void OnViewSwapLeftRight();
	afx_msg void OnViewOntop(UINT nID);
	afx_msg void OnUpdateViewOntop(CCmdUI* const pCmdUI);
	afx_msg void OnViewOptions();
	afx_msg void OnUpdateViewTearingTest(CCmdUI* const pCmdUI);
	afx_msg void OnViewTearingTest();
	afx_msg void OnUpdateViewDisplayStats(CCmdUI* const pCmdUI);
	afx_msg void OnViewResetStats();
	afx_msg void OnViewDisplayStatsSC();

	afx_msg void OnUpdateViewD3DFullscreen(CCmdUI* const pCmdUI);

	afx_msg void OnUpdateViewEnableFrameTimeCorrection(CCmdUI* const pCmdUI);
	afx_msg void OnViewVSync();
	afx_msg void OnViewVSyncInternal();

	afx_msg void OnViewD3DFullScreen();
	afx_msg void OnViewResetDefault();
	afx_msg void OnUpdateViewResetDefault(CCmdUI* const pCmdUI);

	afx_msg void OnViewEnableFrameTimeCorrection();
	afx_msg void OnViewVSyncOffsetIncrease();
	afx_msg void OnViewVSyncOffsetDecrease();
	afx_msg void OnUpdateShaderToggle1(CCmdUI* const pCmdUI);
	afx_msg void OnUpdateShaderToggle2(CCmdUI* const pCmdUI);
	afx_msg void OnShaderToggle1();
	afx_msg void OnShaderToggle2();
	afx_msg void OnViewRemainingTime();

	afx_msg void OnUpdateViewOSDLocalTime(CCmdUI* const pCmdUI);
	afx_msg void OnViewOSDLocalTime();
	afx_msg void OnUpdateViewOSDFileName(CCmdUI* const pCmdUI);
	afx_msg void OnViewOSDFileName();

	afx_msg void OnD3DFullscreenToggle();
	afx_msg void OnGotoSubtitle(const UINT nID);
	afx_msg void OnShiftSubtitle(const UINT nID);
	afx_msg void OnSubtitleDelay(const UINT nID);

	afx_msg void OnPlayPlay();
	afx_msg void OnPlayPause();
	afx_msg void OnPlayPlayPause();
	afx_msg void OnPlayStop();
	afx_msg void OnUpdatePlayPauseStop(CCmdUI* const pCmdUI);
	afx_msg void OnPlayFrameStep(const UINT nID);
	afx_msg void OnUpdatePlayFrameStep(CCmdUI* const pCmdUI);
	afx_msg void OnPlaySeek(const UINT nID);
	afx_msg void OnPlaySeekBegin();
	afx_msg void OnPlaySeekKey(const UINT nID); // no menu item
	afx_msg void OnUpdatePlaySeek(CCmdUI* const pCmdUI);
	afx_msg void OnPlayGoto();
	afx_msg void OnUpdateGoto(CCmdUI* const pCmdUI);
	afx_msg void SetPlayingRate(const double rate);
	afx_msg void OnPlayChangeRate(const UINT nID);
	afx_msg void OnUpdatePlayChangeRate(CCmdUI* const pCmdUI);
	afx_msg void OnPlayResetRate();
	afx_msg void OnUpdatePlayResetRate(CCmdUI* const pCmdUI);
	afx_msg void OnPlayChangeAudDelay(const UINT nID);
	afx_msg void OnUpdatePlayChangeAudDelay(CCmdUI* const pCmdUI);
	afx_msg void OnAudDelayOnOff();
	afx_msg void OnPlayFiltersCopyToClipboard();
	afx_msg void OnPlayFilters(const UINT nID);
	afx_msg void OnUpdatePlayFilters(CCmdUI* const pCmdUI);
	afx_msg void OnSelectShaders();

	afx_msg void OnMenuAudioOption();
	afx_msg void OnMenuSubtitlesOption();
	afx_msg void OnMenuSubtitlesEnable();
	afx_msg void OnUpdateSubtitlesEnable(CCmdUI* const pCmdUI);
	afx_msg void OnMenuSubtitlesStyle();
	afx_msg void OnUpdateSubtitlesStyle(CCmdUI* const pCmdUI);
	afx_msg void OnMenuSubtitlesReload();
	afx_msg void OnUpdateSubtitlesReload(CCmdUI* const pCmdUI);
	afx_msg void OnMenuSubtitlesDefStyle();
	afx_msg void OnUpdateSubtitlesDefStyle(CCmdUI* const pCmdUI);
	afx_msg void OnMenuSubtitlesForcedOnly();
	afx_msg void OnUpdateSubtitlesForcedOnly(CCmdUI* const pCmdUI);
	afx_msg void OnStereoSubtitles(const UINT nID);

	afx_msg void OnUpdateNavMixSubtitles(CCmdUI* const pCmdUI);

	afx_msg void OnSelectStream(UINT nID);
	afx_msg void OnPlayVolume(const UINT nID);
	afx_msg void OnPlayVolumeGain(const UINT nID);
	afx_msg void OnAutoVolumeControl();
	afx_msg void OnPlayCenterLevel(const UINT nID);
	afx_msg void OnPlayColor(const UINT nID);
	afx_msg void OnAfterplayback(const UINT nID);
	afx_msg void OnUpdateAfterplayback(CCmdUI* const pCmdUI);

	afx_msg void OnNavigateSkip(const UINT nID);
	afx_msg void OnUpdateNavigateSkip(CCmdUI* const pCmdUI);
	afx_msg void OnNavigateSkipFile(const UINT nID);
	afx_msg void OnUpdateNavigateSkipFile(CCmdUI* const pCmdUI);
	afx_msg void OnNavigateMenu(UINT nID);
	afx_msg void OnUpdateNavigateMenu(CCmdUI* const pCmdUI);
	afx_msg void OnNavigateAudio(UINT nID);
	afx_msg void OnNavigateSubpic(UINT nID);
	afx_msg void OnNavigateAngle(UINT nID);
	afx_msg void OnNavigateChapters(UINT nID);
	afx_msg void OnNavigateMenuItem(const UINT nID);
	afx_msg void OnUpdateNavigateMenuItem(CCmdUI* const pCmdUI);
	afx_msg void OnTunerScan();
	afx_msg void OnUpdateTunerScan(CCmdUI* const pCmdUI);

	afx_msg void OnFavoritesAdd();
	afx_msg void OnUpdateFavoritesAdd(CCmdUI* const pCmdUI);
	afx_msg void OnFavoritesQuickAdd();
	afx_msg void OnFavoritesOrganize();
	afx_msg void OnFavoritesFile(UINT nID);
	afx_msg void OnFavoritesDVD(UINT nID);
	afx_msg void OnShowHistory();
	afx_msg void OnRecentFileClear();
	afx_msg void OnUpdateRecentFileClear(CCmdUI* const pCmdUI);
	afx_msg void OnRecentFile(UINT nID);

	afx_msg void OnHelpHomepage();
	afx_msg void OnHelpCheckForUpdate();
	//afx_msg void OnHelpDocumentation();
	afx_msg void OnHelpToolbarImages();
	//afx_msg void OnHelpDonate();

	// Subtitle position
	afx_msg void OnSubtitlePos(const UINT nID);
	afx_msg void OnSubtitleSize(const UINT nID);

	afx_msg void OnSubCopyClipboard();

	afx_msg void OnAddToPlaylistFromClipboard();

	afx_msg void OnChangeMouseEasyMove();

	afx_msg void OnPlaylistOpenFolder();

	afx_msg void OnClose();

	afx_msg void OnLanguage(UINT nID);

	[[nodiscard]] CString UpdatePlayerStatus();

	void OnFilePostOpenMedia(std::unique_ptr<OpenMediaData>& pOMD);
	void OnFilePostCloseMedia();

	// Main Window
	CWnd*			m_pVideoWnd;
	CWnd*			m_pOSDWnd;

	CMPCGradient m_BackGroundGradient; // used in some toolbars

	CPlayerToolBar		m_wndToolBar;
	CPlayerPlaylistBar	m_wndPlaylistBar;
	CFlyBar				m_wndFlyBar;
	CPreView			m_wndPreView; // SmartSeek
	bool			 m_bWndPreViewOn{ false };

	bool m_bIsMadVRExclusiveMode{ false };
	bool m_bIsMPCVRExclusiveMode{ false };

	void CreateFlyBar();
	[[nodiscard]] bool FlyBarSetPos();
	void DestroyFlyBar();

	void CreateOSDBar();
	[[nodiscard]] bool OSDBarSetPos();
	void DestroyOSDBar();

	void ReleasePreviewGraph();
	[[nodiscard]] HRESULT PreviewWindowHide();
	[[nodiscard]] HRESULT PreviewWindowShow(const REFERENCE_TIME rtCur2);
	[[nodiscard]] bool CanPreviewUse() const;
	[[nodiscard]] bool TogglePreview();

	CFullscreenWnd* m_pFullscreenWnd;

	CSvgImage  m_svgFlybar;
	CSvgImage  m_svgTaskbarButtons;
	CImageList m_pTaskbarStateIconsImages;
	COSD       m_OSD;

	[[nodiscard]] CString GetSystemLocalTime() const;
	int			m_nCurSubtitle;
	long		m_lSubtitleShift;
	__int64		m_rtCurSubPos;

	YT_DLP		m_YtDlp;
	bool m_bYoutubeOpened{ false };
	std::atomic_bool m_bYoutubeOpening{ false };

	bool		m_bInOptions;
	bool		m_bStopTunerScan;

	[[nodiscard]] constexpr MPC_LOADSTATE GetLoadState() const noexcept { return m_eMediaLoadState; }
	void SetLoadState(const MPC_LOADSTATE iState);
	void SetPlayState(const MPC_PLAYSTATE iState);
	[[nodiscard]] BOOL CreateFullScreenWindow();
	void SetupEVRColorControl();
	void SetupVMR9ColorControl();
	void SetColorControl(const DWORD flags, int& brightness, int& contrast, int& hue, int& saturation);
	void SetClosedCaptions(const bool enable);
	[[nodiscard]] LPCWSTR GetDVDAudioFormatName(const DVD_AudioAttributes& ATR) const;
	void SetAudioDelay(const REFERENCE_TIME rtShift);
	void SetSubtitleDelay(const int delay_ms);

	void SetTimersPlay();
	void KillTimersStop();

	// MPC API functions
	void ProcessAPICommand(COPYDATASTRUCT* const pCDS);
	void SendAPICommand(const MPCAPI_COMMAND nCommand, const LPCWSTR fmt, ...);
	void SendNowPlayingToApi();
	void SendSubtitleTracksToApi();
	void SendAudioTracksToApi();
	void SendPlaylistToApi();
	afx_msg void OnFileOpenDirectory();

	void SendCurrentPositionToApi(const bool fNotifySeek = false);
	void ShowOSDCustomMessageApi(MPC_OSDDATA * const osdData);
	void JumpOfNSeconds(const int seconds);

	// Win 7 TaskBar/Thumbnail support
	ITaskbarList3* m_pTaskbarList;
	[[nodiscard]] HRESULT CreateThumbnailToolbar();
	[[nodiscard]] HRESULT UpdateThumbarButton();
	[[nodiscard]] HRESULT UpdateThumbnailClip();

	HRESULT		(__stdcall * m_pfnDwmSetIconicThumbnail)(HWND hwnd, HBITMAP hbmp, DWORD dwSITFlags);
	HRESULT		(__stdcall * m_pfnDwmSetIconicLivePreviewBitmap)(HWND hwnd, HBITMAP hbmp, __in_opt POINT *pptClient, DWORD dwSITFlags);
	HRESULT		(__stdcall * m_pfnDwmInvalidateIconicBitmaps)(HWND hwnd);
	BOOL	 m_bDesktopCompositionEnabled{ static_cast<BOOL>(TRUE) };

	HBITMAP		m_CaptureWndBitmap;
	bool	 m_isWindowMinimized{ false };

	[[nodiscard]] HBITMAP CreateCaptureDIB(const int x, const int y, const int w, const int h);
	void CreateCaptureWindow();

	[[nodiscard]] HRESULT SetAudioPicture(const BOOL show = TRUE);
	CComPtr<IWICBitmap> m_pMainBitmap;
	CComPtr<IWICBitmap> m_pMainBitmapSmall;

	HBITMAP		m_ThumbCashedBitmap;
	CSize		m_ThumbCashedSize;

	void AddFavorite(const bool bDisplayMessage = false, const bool bShowDialog = true);

private:
	[[nodiscard]] virtual LRESULT WindowProc(const UINT message, WPARAM wParam, LPARAM lParam);
	void WTSRegisterSessionNotification();
	void WTSUnRegisterSessionNotification();

	CString m_OldMessage;
	void SetStatusMessage(const CString& msg);
	[[nodiscard]] CString FillMessage();

	bool m_bValidDVDOpen;

	CComPtr<IBaseFilter> m_pBFmadVR;

	HMODULE m_hWtsLib;

	struct filepathtime_t {
		CStringW path;
		std::filesystem::file_time_type time;
		filepathtime_t(const CStringW& _path, const std::filesystem::file_time_type _time)
			: path(_path)
			, time(_time)
		{}
	};
	std::vector<filepathtime_t> m_ExtSubFiles;
	std::vector<CStringW> m_ExtSubPaths;

	void subChangeNotifyThreadStart();
	void subChangeNotifySetupThread(std::vector<HANDLE>& handles);

	CAMEvent    m_EventSubChangeStopNotify;
	CAMEvent    m_EventSubChangeRefreshNotify;
	std::thread subChangeNotifyThread;
	void subChangeNotifyThreadFunction();

	::CEvent m_hGraphThreadEventOpen;
	::CEvent m_hGraphThreadEventClose;

public:
	afx_msg UINT OnPowerBroadcast(const UINT nPowerEvent, const LPARAM nEventData);
	afx_msg void OnSessionChange(const UINT nSessionState, const UINT nId);
	afx_msg void OnSettingChange([[maybe_unused]] const UINT nFlags, [[maybe_unused]] const LPCTSTR lpszSection);

	void EnableShaders1(const bool enable);
	void EnableShaders2(const bool enable);

	CHdmvClipInfo::CPlaylist m_BDPlaylists;
	BOOL m_bIsBDPlay;
	[[nodiscard]] BOOL OpenBD(const CString& path, const REFERENCE_TIME rtStart, const BOOL bAddRecent);

	// TRUE if the file name is "index.bdmv"
	[[nodiscard]] BOOL IsBDStartFile(const CString& path) const;
	[[nodiscard]] BOOL IsBDPlsFile(const CString& path) const;
	// BD path can be supplemented with "index.bdmv" if necessary
	[[nodiscard]] BOOL CheckBD(CString& path);

	// TRUE if the file name is "VIDEO_TS.IFO"
	[[nodiscard]] BOOL IsDVDStartFile(const CString& path) const;
	// DVD path can be supplemented with "VIDEO_TS.IFO" if necessary
	[[nodiscard]] BOOL CheckDVD(CString& path);

private:
	[[nodiscard]] int GetStreamCount(const DWORD dwSelGroup) const;

	[[nodiscard]] bool IsLeftLongPressSpeedAvailable(const UINT nFlags) const;
	void BeginLeftLongPressSpeed(const UINT nFlags, const CPoint point);
	[[nodiscard]] bool CancelLeftLongPressSpeed(const bool bRestoreRate);

	BOOL	 m_bLeftMouseDown{ static_cast<BOOL>(FALSE) };
	BOOL	 m_bLeftMouseDownFullScreen{ static_cast<BOOL>(FALSE) };
	bool	 m_bLeftLongPressSpeedCandidate{ false };
	bool	 m_bLeftLongPressSpeedActive{ false };
	bool	 m_bLeftLongPressSpeedDelayedClick{ false };
	CPoint		m_leftLongPressSpeedPoint;
	double	 m_leftLongPressSpeedPreviousRate{ 1.0 };
	bool	 m_bWaitingRButtonUp{ false };

	int m_nAudioTrackStored{ -1 };
	int m_nSubtitleTrackStored{ -1 };
	bool	 m_bRememberSelectedTracks{ true };

	bool	 m_bUseReclock{ false };

public:
	[[nodiscard]] BOOL CheckMainFilter(IBaseFilter* const pBF);

	void AddSubtitlePathsAddons(const LPCWSTR FileName);
	void AddAudioPathsAddons(const LPCWSTR FileName);

	void MakeBDLabel(const CString path, CString& label, CString* const pBDlabel = nullptr);
	void MakeDVDLabel(const CString path, CString& label, CString* const pDVDlabel = nullptr);

	[[nodiscard]] CString GetCurFileName() const;
	[[nodiscard]] CString GetCurDVDPath(const BOOL bSelectCurTitle = FALSE) const;

	[[nodiscard]] GUID GetTimeFormat() const;

	CColorControl	m_ColorControl;

	void StopAutoHideCursor();
	void StartAutoHideCursor();

	[[nodiscard]] const bool	GetFromClipboard(std::list<CString>& sl) const;

	void ShowControlBarInternal(CControlBar* const pBar, const BOOL bShow);

	void SetColor();

private:
	CDiskImage	m_DiskImage;
	BOOL	 m_bNeedUnmountImage{ static_cast<BOOL>(TRUE) };
	[[nodiscard]] BOOL OpenIso(const CString& pathName, const REFERENCE_TIME rtStart = INVALID_TIME);

	void AddRecent(const CString& pathName);

	[[nodiscard]] CStringW GetVidPos() const;
	[[nodiscard]] CStringW CreateSnapShotFileName();

	[[nodiscard]] REFTIME GetAvgTimePerFrame(const BOOL bUsePCAP = TRUE) const;

	[[nodiscard]] BOOL OpenYoutubePlaylist(const CString& url, const BOOL bOnlyParse = FALSE);

	BOOL		AddSimilarFiles(std::list<CString>& fns);

	void SetToolBarAudioButton();
	void SetToolBarSubtitleButton();

	[[nodiscard]] bool CanSwitchD3DFS() const;

	bool	 m_bAltDownClean{ false };

	CComPropertySheet* m_pFilterPropSheet{ nullptr };

	static inline CMainFrame* m_pThis{ nullptr };
	static inline HHOOK m_MenuHook{ nullptr };
	static LRESULT CALLBACK MenuHookProc(const int nCode, const WPARAM wParam, const LPARAM lParam);

	bool m_bInMenu{ false };

	[[nodiscard]] bool IsNavigateSkipEnabled() const;

	CMediaControls m_CMediaControls;

	bool m_bIsLiveOnline{ false };

	void SaveHistory();

	void Run();
	void Pause();
	void Stop();
};
