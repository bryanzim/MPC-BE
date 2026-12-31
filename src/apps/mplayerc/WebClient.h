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

class CWebServer;

class CWebClientSocket : public CAsyncSocket
{
	CWebServer* m_pWebServer;
	CMainFrame* m_pMainFrame;

	CString m_hdr;

	struct cookie_attribs {
		CString path, expire, domain;
	};
	std::map<CString, cookie_attribs> m_cookieattribs;

	void Clear();
	void Header();

protected:
	void OnReceive(const int nErrorCode);
	void OnClose(const int nErrorCode);

public:
	CWebClientSocket(CWebServer* const pWebServer, CMainFrame* const pMainFrame);
	virtual ~CWebClientSocket();

	[[nodiscard]] bool SetCookie(const CString& name, const CString& value = L"", const __time64_t expire = -1, const CString& path = L"/", const CString& domain = L"");

	CString m_sessid;
	CString m_cmd, m_path, m_query, m_ver;
	CStringA m_data;
	std::map<CString, CString, std::less<>> m_hdrlines;
	std::map<CString, CString, std::less<>> m_get;
	std::map<CString, CString, std::less<>> m_post;
	std::map<CString, CString, std::less<>> m_cookie;
	std::map<CString, CString, std::less<>> m_request;

	[[nodiscard]] bool OnCommand(CStringA& hdr, CStringA& body, CStringA& mime);
	[[nodiscard]] bool OnIndex(CStringA& hdr, CStringA& body, CStringA& mime);
	[[nodiscard]] bool OnInfo(CStringA& hdr, CStringA& body, CStringA& mime);
	[[nodiscard]] bool OnBrowser(CStringA& hdr, CStringA& body, CStringA& mime);
	[[nodiscard]] bool OnControls(CStringA& hdr, CStringA& body, CStringA& mime);
	[[nodiscard]] bool OnVariables(CStringA& hdr, CStringA& body, CStringA& mime);
	[[nodiscard]] bool OnStatus(CStringA& hdr, CStringA& body, CStringA& mime);
	[[nodiscard]] bool OnError404(CStringA& hdr, CStringA& body, CStringA& mime);
	[[nodiscard]] bool OnPlayer(CStringA& hdr, CStringA& body, CStringA& mime);
	[[nodiscard]] bool OnSnapShotJpeg(CStringA& hdr, CStringA& body, CStringA& mime);
};
