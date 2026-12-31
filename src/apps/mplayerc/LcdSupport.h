/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2021 see Authors.txt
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

#include <lglcd/lglcd.h>
#include <ExtLib/ui/LCDUI/LCDUI.h>

class CLCDMyProgressBar : public CLCDProgressBar
{
public:
	enum eMY_PROGRESS_STYLE { STYLE_FILLED_H, STYLE_CURSOR, STYLE_DASHED_CURSOR, STYLE_FILLED_V };

	virtual void OnDraw(CLCDGfxBase& rGfx);
	virtual void SetProgressStyle(const ePROGRESS_STYLE eStyle);
	virtual void SetProgressStyle(const eMY_PROGRESS_STYLE eMyStyle);

protected:
	eMY_PROGRESS_STYLE m_eMyStyle;
};

class CLCDMyMonoPage : public CLCDPage
{
public:
	enum PlayState {
		PS_PLAY   = 0,
		PS_PAUSE  = 1,
		PS_STOP   = 2,
		PS_UNUSED = 3
	};

	[[nodiscard]] virtual HRESULT Initialize(void);
	virtual void OnLCDButtonUp(const int nButton);
	void SetPlayState(const PlayState ps);

	explicit CLCDMyMonoPage();
	~CLCDMyMonoPage();

	CLCDScrollingText  m_Text1;
	std::array<CLCDText, 2U> m_Text;
	std::array<CLCDMyProgressBar, 2U> m_ProgBar;
	CLCDAnimatedBitmap m_PlayState;
private:
	std::array<HBITMAP, PS_UNUSED> hBmp{};
};

class CLCDMyColorPage : public CLCDPage
{
public:
	enum PlayState {
		PS_PLAY   = 0,
		PS_PAUSE  = 1,
		PS_STOP   = 2,
		PS_UNUSED = 3
	};

	[[nodiscard]] virtual HRESULT Initialize(void);
	virtual void OnLCDButtonUp(const int nButton);
	void SetPlayState(const PlayState ps);

	explicit CLCDMyColorPage();
	~CLCDMyColorPage();

	CLCDScrollingText  m_Text1;
	std::array<CLCDText, 2U> m_Text;
	std::array<CLCDMyProgressBar, 2U> m_ProgBar;
	CLCDAnimatedBitmap m_PlayState;
private:
	std::array<HBITMAP, PS_UNUSED> hBmp{};
};

class CMPC_Lcd
{
public:
	enum PlayState {
		PS_PLAY   = 0,
		PS_PAUSE  = 1,
		PS_STOP   = 2,
		PS_UNUSED = 3
	};

private:
	lgLcdConnectContextEx m_ConnCtx;
	HANDLE                hLCD_UpdateThread;

	__int64               m_nMediaStart;
	__int64               m_nMediaStop;
	__int64               m_nVolumeStart;
	__int64               m_nVolumeStop;

	[[nodiscard]] HRESULT SetAsForeground(const BOOL setAsForeground);

public:
	CLCDConnection        m_Connection;
	CLCDOutput*           m_MonoOutput;
	CLCDOutput*           m_ColorOutput;
	CLCDMyMonoPage        m_MonoPage;
	CLCDMyColorPage       m_ColorPage;
	bool                  Thread_Loop;
	__time64_t            nThread_tTimeout;
	CRITICAL_SECTION      cs;

	explicit CMPC_Lcd();
	~CMPC_Lcd();

	void SetMediaTitle(const WCHAR* const text);
	void SetMediaRange(const __int64 nStart, const __int64 nStop);
	void SetMediaPos(const __int64 nPos);
	void SetVolumeRange(const __int64 nStart, const __int64 nStop);
	void SetVolume(const __int64 nVol);
	void SetStatusMessage(const WCHAR* const text, const int nTimeOut);
	void SetPlayState(const PlayState ps);
};
