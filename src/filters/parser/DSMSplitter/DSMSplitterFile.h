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

#include "../BaseSplitter/BaseSplitter.h"
#include <dsm/dsm.h>
#include "DSUtil/DSMPropertyBag.h"

class CDSMSplitterFile : public CBaseSplitterFile
{
	[[nodiscard]] HRESULT Init(IDSMResourceBagImpl& res, IDSMChapterBagImpl& chap);

public:
	CDSMSplitterFile(IAsyncReader* const pReader, HRESULT& hr, IDSMResourceBagImpl& res, IDSMChapterBagImpl& chap);

	std::map<BYTE, CMediaType> m_mts;
	REFERENCE_TIME m_rtFirst, m_rtDuration;

	std::vector<SyncPoint> m_sps;

	using CStreamInfoMap = std::map<CStringA, CStringW>;
	CStreamInfoMap m_fim;
	std::map<BYTE, CStreamInfoMap> m_sim;

	[[nodiscard]] bool Sync(dsmp_t& type, UINT64& len, const __int64 limit = 65536);
	[[nodiscard]] bool Sync(UINT64& syncpos, dsmp_t& type, UINT64& len, const __int64 limit = 65536);
	[[nodiscard]] bool Read(const __int64 len, BYTE& id, CMediaType& mt);
	[[nodiscard]] bool Read(const __int64 len, CPacket* const p, const bool fData = true);
	bool Read(const __int64 len, std::vector<SyncPoint>& sps);
	[[nodiscard]] bool Read(const __int64 len, CStreamInfoMap& im);
	[[nodiscard]] bool Read(const __int64 len, IDSMResourceBagImpl& res);
	[[nodiscard]] bool Read(const __int64 len, IDSMChapterBagImpl& chap);
	[[nodiscard]] __int64 Read(const __int64 len, CStringW& str);

	[[nodiscard]] __int64 FindSyncPoint(const REFERENCE_TIME rt);
};
