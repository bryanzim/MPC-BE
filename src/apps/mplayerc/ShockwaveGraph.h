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

#include "BaseGraph.h"
#include "CShockwaveFlash.h"
#include <Audioclient.h>


namespace DSObjects
{

	class CShockwaveGraph : public CBaseGraph
	{
		CPlayerWindow m_wndWindowFrame;
		CShockwaveFlash m_wndDestFrame;

		FILTER_STATE m_fs;

		CSize vsize { 0, 0 };
		CComPtr<ISimpleAudioVolume> m_pSimpleVolume;
		float m_fInitialVolume{ 1 };

	public:
		CShockwaveGraph(const HWND hParent, HRESULT& hr);
		virtual ~CShockwaveGraph();

	protected:
		// IGraphBuilder
		[[nodiscard]] STDMETHODIMP RenderFile(const LPCWSTR lpcwstrFile, const LPCWSTR lpcwstrPlayList);
		[[nodiscard]] STDMETHODIMP ShouldOperationContinue();

		// IMediaControl
		[[nodiscard]] STDMETHODIMP Run();
		[[nodiscard]] STDMETHODIMP Pause();
		[[nodiscard]] STDMETHODIMP Stop();
		[[nodiscard]] STDMETHODIMP GetState(const LONG msTimeout, OAFilterState* const pfs);

		// IMediaSeeking
		[[nodiscard]] STDMETHODIMP IsFormatSupported(const GUID* const pFormat);
		[[nodiscard]] STDMETHODIMP GetTimeFormat(GUID* const pFormat);
		[[nodiscard]] STDMETHODIMP GetDuration(LONGLONG* const pDuration);
		[[nodiscard]] STDMETHODIMP GetCurrentPosition(LONGLONG* const pCurrent);
		[[nodiscard]] STDMETHODIMP SetPositions(LONGLONG* const pCurrent, const DWORD dwCurrentFlags, LONGLONG* const pStop, const DWORD dwStopFlags);

		// IVideoWindow
		[[nodiscard]] STDMETHODIMP put_Visible(const long Visible);
		[[nodiscard]] STDMETHODIMP get_Visible(long* const pVisible);
		[[nodiscard]] STDMETHODIMP SetWindowPosition(const long Left, const long Top, const long Width, const long Height);

		// IBasicVideo
		[[nodiscard]] STDMETHODIMP SetDestinationPosition(const long Left, const long Top, const long Width, const long Height);
		[[nodiscard]] STDMETHODIMP GetVideoSize(long* const pWidth, long* const pHeight);

		// IBasicAudio
		[[nodiscard]] STDMETHODIMP put_Volume(const long lVolume);
		[[nodiscard]] STDMETHODIMP get_Volume(long * const plVolume);

		// IAMOpenProgress
		[[nodiscard]] STDMETHODIMP QueryProgress(LONGLONG* const pllTotal, LONGLONG* const pllCurrent);
	};

}
