/*
 * (C) 2026 see Authors.txt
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

#include <cstdint>


#include "OpenMediaData.h"
#include "DSUtil/jsonHelper.h"
#include "DSUtil/SimpleBuffer.h"

class YT_DLP
{
public:
	enum yt_protocol_type {
		protocol_unknoun = -1,
		protocol_http = 0,
		protocol_dash,
		protocol_hls,
	};
	enum yt_vcodec_type {
		vcodec_none = -2,
		vcodec_unknoun = -1,
		vcodec_h264 = 0,
		vcodec_vp9,
		vcodec_av1,
	};
	enum yt_acodec_type {
		acodec_none = -2,
		acodec_unknoun = -1,
		acodec_aac = 0,
		acodec_opus,
	};

	struct yt_vformat_t {
		CStringA id;
		yt_protocol_type protocol{ protocol_unknoun };
		yt_vcodec_type codec{ vcodec_unknoun };
		yt_acodec_type audio{ acodec_none };
		int height{ 0 };
		int fps{ 0 };
		bool hdr{ false };
		float bitrate{ 0 };
		CStringW url;
		CStringW desc;
		CStringA ext;
		CStringA language;
		//int language_preference = -1;
		UINT menuflags{ 0U };
	};

	struct yt_aformat_t {
		CStringA id;
		yt_protocol_type protocol{ protocol_unknoun };
		yt_acodec_type codec{ acodec_unknoun };
		float bitrate{ 0 };
		CStringW url;
		CStringW desc;
		CStringA ext;
		CStringA language;
		int language_preference{ -1 };
		int source_preference{ -1 };
		UINT menuflags{ 0U };
	};

	struct yt_sub_t {
		CStringW url;
		CStringW name;
		CStringA ext;
		CStringA language;
	};

	struct yt_thumb_t {
		CStringW url;
		CStringA ext;
		CSimpleBlock<std::uint8_t> data;

		void Clear() {
			url.Empty();
			ext.Empty();
			data.SetSize(0);
		}
	};

	[[nodiscard]] static LPCWSTR CheckVideoURL(const CStringW url);
	[[nodiscard]] static bool CheckNonYtPlaylistURL(const CString url);

	[[nodiscard]] static bool Parse_Playlist(const CStringW& pls_url, CFileItemList& playlist, int& idx_CurrentPlay);

public:
	CStringW        mAuthor;
	CStringW        mTitle;
	CStringW        mDescription;
	SYSTEMTIME      mTime { 0 };
	REFERENCE_TIME  mDuration{ 0 };
	bool            mIsLive{ false };
	CStringW        mUserAgent;

	std::vector<Chapters> mChapters;

private:
	yt_thumb_t      mThumbnail;
	std::vector<yt_sub_t> mSubtitles;

	std::vector<yt_vformat_t> mVideoFormats;
	std::vector<yt_aformat_t> mAudioFormats;

	UINT mIdxVideo{ static_cast<UINT>(UINT_MAX) };
	UINT mIdxAudio{ static_cast<UINT>(UINT_MAX) };

	UINT mHttpVideoCount{ 0U };
	UINT mDashVideoCount{ 0U };

	[[nodiscard]] bool GetFormats(const JsonDocument& doc);
	void FilterAudioFormats(const CStringA& audioLang);
	void SetFormatDesc();

	void SetSubtitles(const JsonDocument& doc);
	void SetInfo(const JsonDocument& doc);

	[[nodiscard]] UINT GetVideo(
		const yt_protocol_type protocol,
		const yt_vcodec_type vcodec,
		const int maxHeight,
		const bool bHighFps,
		const bool bHDR,
		const bool bHighBitrate) const;
	[[nodiscard]] UINT GetAudio(const yt_protocol_type protocol, const yt_acodec_type acodec, const bool bHighBitrate) const;
	[[nodiscard]] bool SelectStreams();

	////////////////////////////////////////////////
public:
	void Clear();

	[[nodiscard]] bool Parse_URL(const CStringW& url);
	[[nodiscard]] bool ChangeFormats(const UINT index);
	[[nodiscard]] bool FillOFD(OpenFileData& ofd) const;
	[[nodiscard]] bool DownloadThumbnail();

	[[nodiscard]] UINT GetFormatsCount() const;
	[[nodiscard]] LPCWSTR GetFormatDesc(const UINT index, UINT& menuflags) const;
	[[nodiscard]] LPCWSTR GetMainStreamUrl(const UINT index) const;
	[[nodiscard]] CStringW GetFilename() const;

	[[nodiscard]] UINT GetFilesCount() const;

	[[nodiscard]] const yt_vformat_t* GetVFormat() const;
	[[nodiscard]] const yt_aformat_t* GetAFormat() const;
	[[nodiscard]] const std::vector<yt_sub_t>& GetSubtitles() const;
	[[nodiscard]] const yt_thumb_t* GetThumbnail() const;
};
