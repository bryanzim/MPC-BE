/*
 * (C) 2016-2026 see Authors.txt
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

inline void CorrectAceStream(CStringW& path) {
	if (StartsWith(path, L"acestream://")) {
		path.Format(AfxGetAppSettings().strAceStreamAddress, path.Mid(12));
	}
}

namespace Content {
	static constexpr auto kMPCPlaylistType     { L"application/x-mpc-playlist" };
	static constexpr auto kM3UPlaylistType     { L"audio/x-mpegurl" };
	static constexpr auto kM3ULivePlaylistType { L"application/http-live-streaming-m3u" };
	static constexpr auto kCUEPlaylistType     { L"application/x-cue-metadata" };
	static constexpr auto kASXPlaylistType     { L"video/x-ms-asf" };
	static constexpr auto kBDMVPlaylistType    { L"application/x-bdmv-playlist" };
	static constexpr auto kPLSPlaylistType     { L"audio/x-scpls" };
	static constexpr auto kXSPFPlaylistType    { L"application/xspf+xml" };
	static constexpr auto kDPLPlaylistType     { L"application/x-dpl" };

	static constexpr auto kFLASHType           { L"application/x-shockwave-flash" };
	static constexpr auto kWPLPlaylistType     { L"application/vnd.ms-wpl" };
	static constexpr auto kQTPlayerType        { L"application/x-quicktimeplayer" };
	static constexpr auto kQTVideoType         { L"video/quicktime" };
	static constexpr auto kRealAudioType       { L"audio/x-pn-realaudio" };
	static constexpr auto kASFVideoType        { L"video/x-ms-wmv" };

	namespace Online {
		[[nodiscard]] const bool CheckConnect(const CString& fn);
		void Clear();
		void Clear(const CString& fn);
		void Disconnect(const CString& fn);
		void GetRaw(const CString& fn, std::vector<BYTE>& raw);
		void GetHeader(const CString& fn, CString& hdr);
	}
	[[nodiscard]] const CString GetType(const CString& fn, std::list<CString>* const redir = nullptr);
}
