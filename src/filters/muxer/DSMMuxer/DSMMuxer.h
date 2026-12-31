/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2014 see Authors.txt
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

#include "../BaseMuxer/BaseMuxer.h"
#include <dsm/dsm.h>

#define DSMMuxerName   L"MPC DSM Muxer"

class __declspec(uuid("C6590B76-587E-4082-9125-680D0693A97B"))
	CDSMMuxerFilter : public CBaseMuxerFilter
{
	bool m_fAutoChap, m_fAutoRes;

	struct SyncPoint {
		BYTE id;
		REFERENCE_TIME rtStart, rtStop;
		__int64 fp;
	};
	struct IndexedSyncPoint {
		BYTE id;
		REFERENCE_TIME rt, rtfp;
		__int64 fp;
	};
	std::list<SyncPoint> m_sps;
	std::list<IndexedSyncPoint> m_isps;
	REFERENCE_TIME m_rtPrevSyncPoint;
	void IndexSyncPoint(const MuxerPacket* const p, const __int64 fp);

	void MuxPacketHeader(IBitStream* const pBS, const dsmp_t type, const UINT64 len);
	void MuxFileInfo(IBitStream* const pBS);
	void MuxStreamInfo(IBitStream* const pBS, CBaseMuxerInputPin* const pPin);

protected:
	void MuxInit();

	void MuxHeader(IBitStream* const pBS);
	void MuxPacket(IBitStream* const pBS, const MuxerPacket* const pPacket);
	void MuxFooter(IBitStream* const pBS);

public:
	CDSMMuxerFilter(const LPUNKNOWN pUnk, HRESULT* const phr, const bool fAutoChap = true, const bool fAutoRes = true);
	virtual ~CDSMMuxerFilter();

	DECLARE_IUNKNOWN;
	[[nodiscard]] STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** const ppv);
};
