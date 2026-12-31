/*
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

#include "DSUtil/HdmvClipInfo.h"

#define FORMAT_VERSION_0			0
#define FORMAT_VERSION_1			1
#define FORMAT_VERSION_CURRENT		2

#define DVB_MAX_AUDIO		10
#define DVB_MAX_SUBTITLE	10

enum DVB_STREAM_TYPE {
	DVB_MPV		= 0x00,
	DVB_H264	= 0x01,
	DVB_MPA		= 0x02,
	DVB_AC3		= 0x03,
	DVB_EAC3	= 0x04,
	DVB_PSI		= 0x80,
	DVB_TIF		= 0x81,
	DVB_EPG		= 0x82,
	DVB_PMT		= 0x83,
	DVB_SUB		= 0x83,
	DVB_SUBTITLE= 0xFE,
	DVB_UNKNOWN	= 0xFF
};

struct DVBStreamInfo {
	ULONG				PID;
	DVB_STREAM_TYPE		Type;
	PES_STREAM_TYPE		PesType;
	CString				Language;

	[[nodiscard]] LCID GetLCID() const {
		return ISO6392ToLcid(CStringA(Language));
	};
};

class CDVBChannel
{
public:
	explicit CDVBChannel(void);
	~CDVBChannel(void);

	void FromString(const CString strValue);
	[[nodiscard]] CString ToString() const;

	[[nodiscard]] LPCWSTR GetName() const noexcept { return m_strName; };
	[[nodiscard]] constexpr ULONG GetFrequency() const noexcept { return m_ulFrequency; };
	[[nodiscard]] constexpr int GetPrefNumber() const noexcept { return m_nPrefNumber; };
	[[nodiscard]] constexpr int GetOriginNumber() const noexcept { return m_nOriginNumber; };
	[[nodiscard]] constexpr ULONG GetONID() const noexcept { return m_ulONID; };
	[[nodiscard]] constexpr ULONG GetTSID() const noexcept { return m_ulTSID; };
	[[nodiscard]] constexpr ULONG GetSID() const noexcept { return m_ulSID; };
	[[nodiscard]] constexpr ULONG GetPMT() const noexcept { return m_ulPMT; };
	[[nodiscard]] constexpr ULONG GetPCR() const noexcept { return m_ulPCR; };
	[[nodiscard]] constexpr ULONG GetVideoPID() const noexcept { return m_ulVideoPID; };
	[[nodiscard]] constexpr DVB_STREAM_TYPE GetVideoType() const noexcept { return m_nVideoType; }
	[[nodiscard]] constexpr ULONG GetDefaultAudioPID() const noexcept { return m_Audios[GetDefaultAudio()].PID; };
	[[nodiscard]] constexpr DVB_STREAM_TYPE GetDefaultAudioType() const   noexcept { return m_Audios[0].Type; }
	[[nodiscard]] constexpr ULONG GetDefaultSubtitlePID() const noexcept { return m_Subtitles[0].PID; /* TODO : fa*/ };
	[[nodiscard]] constexpr int GetAudioCount() const noexcept { return m_nAudioCount; };
	[[nodiscard]] constexpr int GetDefaultAudio() const noexcept { return m_nDefaultAudio; };
	[[nodiscard]] constexpr int GetSubtitleCount() const noexcept { return m_nSubtitleCount; };
	[[nodiscard]] constexpr DVBStreamInfo* GetAudio(const int nIndex) noexcept { return &m_Audios[nIndex]; };
	[[nodiscard]] constexpr const DVBStreamInfo* GetAudio(const int nIndex) const noexcept { return &m_Audios[nIndex]; };
	[[nodiscard]] constexpr DVBStreamInfo* GetSubtitle(const int nIndex) noexcept { return &m_Subtitles[nIndex]; };
	[[nodiscard]] constexpr const DVBStreamInfo* GetSubtitle(const int nIndex) const noexcept { return &m_Subtitles[nIndex]; };
	[[nodiscard]] bool HasName() const { return !m_strName.IsEmpty(); };
	[[nodiscard]] constexpr bool IsEncrypted() const noexcept { return m_bEncrypted; };
	[[nodiscard]] constexpr bool GetNowNextFlag() const noexcept { return m_bNowNextFlag; };

	void SetName(BYTE* const Value);
	void SetName(const LPCWSTR Value) { m_strName = Value; };
	void SetFrequency(const ULONG Value) noexcept { m_ulFrequency = Value; };
	void SetPrefNumber(const int Value) noexcept { m_nPrefNumber = Value; };
	void SetOriginNumber(const int Value) noexcept { m_nOriginNumber = m_nPrefNumber = Value; };
	void SetEncrypted(const bool Value) noexcept { m_bEncrypted = Value; };
	void SetNowNextFlag(const bool Value) noexcept { m_bNowNextFlag = Value; };
	void SetONID(const ULONG Value) noexcept { m_ulONID = Value; };
	void SetTSID(const ULONG Value) noexcept { m_ulTSID = Value; };
	void SetSID(const ULONG Value) noexcept { m_ulSID = Value; };
	void SetPMT(const ULONG Value) noexcept { m_ulPMT = Value; };
	void SetPCR(const ULONG Value) noexcept { m_ulPCR = Value; };
	void SetVideoPID(const ULONG Value) noexcept { m_ulVideoPID = Value; };
	void SetDefaultAudio(const int Value) noexcept { m_nDefaultAudio = Value;}

	void AddStreamInfo(const ULONG ulPID, const DVB_STREAM_TYPE nType, const PES_STREAM_TYPE nPesType, const LPCWSTR strLanguage);

private :
	CString			m_strName;
	ULONG			m_ulFrequency;
	int				m_nPrefNumber;
	int				m_nOriginNumber;
	bool			m_bEncrypted;
	bool			m_bNowNextFlag;
	ULONG			m_ulONID;
	ULONG			m_ulTSID;
	ULONG			m_ulSID;
	ULONG			m_ulPMT;
	ULONG			m_ulPCR;
	ULONG			m_ulVideoPID;
	DVB_STREAM_TYPE	m_nVideoType;
	int				m_nAudioCount;
	int				m_nDefaultAudio;
	int				m_nSubtitleCount;
	std::array<DVBStreamInfo, DVB_MAX_AUDIO> m_Audios;
	std::array<DVBStreamInfo, DVB_MAX_SUBTITLE> m_Subtitles;
};
