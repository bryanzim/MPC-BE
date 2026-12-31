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

#include "stdafx.h"
#include <array>

#include <cstring>

#include "MatroskaFile.h"
#include "DSUtil/DSUtil.h"

using namespace MatroskaWriter;

static void bswap(BYTE* const s, const int len){
	BYTE* sPtr{ s };
	for (BYTE* d{ sPtr + len - 1 }; sPtr < d; ++sPtr, --d) {
		*sPtr ^= *d, *d ^= *sPtr, *sPtr ^= *d;
	}
}

//

CID::CID(const DWORD id)
	: m_id{id}
{
}

[[nodiscard]] UINT64 CID::Size([[maybe_unused]] const bool fWithHeader) const {
	return CUInt(0, m_id).Size(false);
}

[[nodiscard]] HRESULT CID::Write(IStream* const pStream) {
	const UINT64 len{ static_cast<UINT64>(CID::Size()) };
	DWORD id{ static_cast<DWORD>(m_id) };
	bswap(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&id))), static_cast<int>(len));
	*reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&id))) = ((*reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&id)))) & (1 << (8 - len)) - 1) | (1 << (8 - len));
	return pStream->Write(&id, static_cast<ULONG>(len), nullptr);
}

[[nodiscard]] UINT64 CID::HeaderSize(const UINT64 len) const {
	return CID::Size() + CLength(len).Size();
}

[[nodiscard]] HRESULT CID::HeaderWrite(IStream* const pStream){
	CID::Write(pStream);
	CLength(Size(false)).Write(pStream);
	return S_OK;
}

[[nodiscard]] UINT64 CBinary::Size(const bool fWithHeader) const {
	if (empty()) {
		return 0;
	}

	UINT64 len{ 0U };
	len += size();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT CBinary::Write(IStream* const pStream){
	if (empty()) {
		return S_OK;
	}

	HeaderWrite(pStream);
	return pStream->Write(data(), static_cast<ULONG>(size()), nullptr);
}

[[nodiscard]] UINT64 CANSI::Size(const bool fWithHeader) const {
	if (IsEmpty()) {
		return 0;
	}

	UINT64 len{ 0U };
	len += GetLength();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT CANSI::Write(IStream* const pStream){
	if (IsEmpty()) {
		return S_OK;
	}

	HeaderWrite(pStream);
	return pStream->Write(reinterpret_cast<LPCSTR>(const_cast<void*>(static_cast<const void*>(* this))), GetLength(), nullptr);
}

[[nodiscard]] UINT64 CUTF8::Size(const bool fWithHeader) const {
	if (IsEmpty()) {
		return 0;
	}

	UINT64 len{ 0U };
	len += WStrToUTF8(*this).GetLength();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT CUTF8::Write(IStream* const pStream){
	if (IsEmpty()) {
		return S_OK;
	}

	HeaderWrite(pStream);
	const CStringA str{ WStrToUTF8(*this) };
	return pStream->Write(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(static_cast<LPCSTR>(str)))), str.GetLength(), nullptr);
}

template<class T, class BASE>
UINT64 CSimpleVar<T, BASE>::Size(const bool fWithHeader) const
{
	if (!m_fSet) {
		return 0;
	}

	UINT64 len{ 0U };
	len += sizeof(T);
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

template<class T, class BASE>
HRESULT CSimpleVar<T, BASE>::Write(IStream* const pStream)
{
	if (!m_fSet) {
		return S_OK;
	}

	HeaderWrite(pStream);
	T val{ m_val };
	bswap(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&val))), sizeof(T));
	return pStream->Write(&val, sizeof(T), nullptr);
}

[[nodiscard]] UINT64 CUInt::Size(const bool fWithHeader) const {
	if (!m_fSet) {
		return 0;
	}

	UINT64 len{ 0U };

	if (m_val == 0) {
		++len;
	} else {
		for (int i{ 8 }; i > 0; --i) {
			if (((0xffi64 << ((i - 1) * 8))&m_val)) {
				len += i;
				break;
			}
		}
	}
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT CUInt::Write(IStream* const pStream){
	if (!m_fSet) {
		return S_OK;
	}

	CID::Write(pStream);
	CLength l(Size(false));
	l.Write(pStream);
	UINT64 val{ static_cast<UINT64>(m_val) };
	bswap(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&val))), static_cast<int>(l));
	return pStream->Write(&val, static_cast<ULONG>(l), nullptr);
}

[[nodiscard]] UINT64 CInt::Size(const bool fWithHeader) const {
	if (!m_fSet) {
		return 0;
	}

	UINT64 len{ 0U };

	if (m_val == 0) {
		++len;
	} else {
		UINT64 val{ static_cast<UINT64>(m_val >= 0 ? m_val : -m_val) };
		for (int i{ 8 }; i > 0; --i) {
			if (((0xffi64 << ((i - 1) * 8))&val)) {
				len += i;
				if ((m_val < 0) && (!(m_val & (0x80 << (i - 1))))) {
					++len;
				}
				break;
			}
		}
	}
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT CInt::Write(IStream* const pStream){
	if (!m_fSet) {
		return S_OK;
	}

	CID::Write(pStream);
	CLength l(Size(false));
	l.Write(pStream);
	UINT64 val{ static_cast<UINT64>(m_val) };
	bswap(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&val))), static_cast<int>(l));
	return pStream->Write(&val, static_cast<ULONG>(l), nullptr);
}

[[nodiscard]] HRESULT CLength::Write(IStream* const pStream) {
	const UINT64 len{ static_cast<UINT64>(Size()) };
	UINT64 val{ static_cast<UINT64>(m_len) };
	bswap(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&val))), static_cast<int>(len));
	*reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&val))) = ((*reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&val)))) & (1 << (8 - len)) - 1) | (1 << (8 - len));
	return pStream->Write(&val, static_cast<ULONG>(len), nullptr);
}

//

EBML::EBML(const DWORD id)
	: CID{id}
	, EBMLVersion{0x4286}
	, EBMLReadVersion{0x42F7}
	, EBMLMaxIDLength{0x42F2}
	, EBMLMaxSizeLength{0x42F3}
	, DocType{0x4282}
	, DocTypeVersion{0x4287}
	, DocTypeReadVersion{0x4285}
{
}

[[nodiscard]] UINT64 EBML::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	len += EBMLVersion.Size();
	len += EBMLReadVersion.Size();
	len += EBMLMaxIDLength.Size();
	len += EBMLMaxSizeLength.Size();
	len += DocType.Size();
	len += DocTypeVersion.Size();
	len += DocTypeReadVersion.Size();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT EBML::Write(IStream* const pStream){
	HeaderWrite(pStream);
	EBMLVersion.Write(pStream);
	EBMLReadVersion.Write(pStream);
	EBMLMaxIDLength.Write(pStream);
	EBMLMaxSizeLength.Write(pStream);
	DocType.Write(pStream);
	DocTypeVersion.Write(pStream);
	DocTypeReadVersion.Write(pStream);
	return S_OK;
}

Info::Info(const DWORD id)
	: CID{id}
	, SegmentUID{0x73A4}
	, SegmentFilename{0x7384}
	, PrevUID{0x3CB923}
	, PrevFilename{0x3C83AB}
	, NextUID{0x3EB923}
	, NextFilename{0x3E83BB}
	, TimeCodeScale{0x2AD7B1, 1000000ui64}
	, Duration{0x4489}
	, DateUTC{0x4461}
	, Title{0x7BA9}
	, MuxingApp{0x4D80}
	, WritingApp{0x5741}
{
}

[[nodiscard]] UINT64 Info::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	len += SegmentUID.Size();
	len += PrevUID.Size();
	len += NextUID.Size();
	len += SegmentFilename.Size();
	len += PrevFilename.Size();
	len += NextFilename.Size();
	len += TimeCodeScale.Size();
	len += Duration.Size();
	len += DateUTC.Size();
	len += Title.Size();
	len += MuxingApp.Size();
	len += WritingApp.Size();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT Info::Write(IStream* const pStream){
	HeaderWrite(pStream);
	SegmentUID.Write(pStream);
	PrevUID.Write(pStream);
	NextUID.Write(pStream);
	SegmentFilename.Write(pStream);
	PrevFilename.Write(pStream);
	NextFilename.Write(pStream);
	TimeCodeScale.Write(pStream);
	Duration.Write(pStream);
	DateUTC.Write(pStream);
	Title.Write(pStream);
	MuxingApp.Write(pStream);
	WritingApp.Write(pStream);
	return S_OK;
}

Segment::Segment(const DWORD id)
	: CID{id}
{
}

[[nodiscard]] UINT64 Segment::Size([[maybe_unused]] const bool fWithHeader) const {
	return 0x00FFFFFFFFFFFFFFi64;
	/*
		UINT64 len = 0;
		if (fWithHeader) len += HeaderSize(len);
		return len;
	*/
}

[[nodiscard]] HRESULT Segment::Write(IStream* const pStream){
	HeaderWrite(pStream);
	return S_OK;
}

Track::Track(const DWORD id)
	: CID{id}
{
}

[[nodiscard]] UINT64 Track::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	len += TrackEntries.Size();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT Track::Write(IStream* const pStream){
	HeaderWrite(pStream);
	TrackEntries.Write(pStream);
	return S_OK;
}

TrackEntry::TrackEntry(const DWORD id)
	: CID{id}
	, TrackNumber{0xD7}
	, TrackUID{0x73C5}
	, TrackType{0x83}
	, FlagEnabled{0xB9}
	, FlagDefault{0x88}
	, FlagLacing{0x9C}
	, MinCache{0x6DE7}
	, MaxCache{0x6DF8}
	, Name{0x536E}
	, Language{0x22B59C}
	, CodecID{0x86}
	, CodecPrivate{0x63A2}
	, CodecName{0x258688}
	, CodecSettings{0x3A9697}
	, CodecInfoURL{0x3B4040}
	, CodecDownloadURL{0x26B240}
	, CodecDecodeAll{0xAA}
	, TrackOverlay{0x6FAB}
	, DefaultDuration{0x23E383}
	, v{0xE0}
	, a{0xE1}
{
	DescType = NoDesc;
}

[[nodiscard]] UINT64 TrackEntry::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	len += TrackNumber.Size();
	len += TrackUID.Size();
	len += TrackType.Size();
	len += FlagEnabled.Size();
	len += FlagDefault.Size();
	len += FlagLacing.Size();
	len += MinCache.Size();
	len += MaxCache.Size();
	len += Name.Size();
	len += Language.Size();
	len += CodecID.Size();
	len += CodecPrivate.Size();
	len += CodecName.Size();
	len += CodecSettings.Size();
	len += CodecInfoURL.Size();
	len += CodecDownloadURL.Size();
	len += CodecDecodeAll.Size();
	len += TrackOverlay.Size();
	len += DefaultDuration.Size();
	if (DescType == TypeVideo) {
		len += v.Size();
	}
	if (DescType == TypeAudio) {
		len += a.Size();
	}
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT TrackEntry::Write(IStream* const pStream){
	HeaderWrite(pStream);
	TrackNumber.Write(pStream);
	TrackUID.Write(pStream);
	TrackType.Write(pStream);
	FlagEnabled.Write(pStream);
	FlagDefault.Write(pStream);
	FlagLacing.Write(pStream);
	MinCache.Write(pStream);
	MaxCache.Write(pStream);
	Name.Write(pStream);
	Language.Write(pStream);
	CodecID.Write(pStream);
	CodecPrivate.Write(pStream);
	CodecName.Write(pStream);
	CodecSettings.Write(pStream);
	CodecInfoURL.Write(pStream);
	CodecDownloadURL.Write(pStream);
	CodecDecodeAll.Write(pStream);
	TrackOverlay.Write(pStream);
	DefaultDuration.Write(pStream);
	if (DescType == TypeVideo) {
		v.Write(pStream);
	}
	if (DescType == TypeAudio) {
		a.Write(pStream);
	}
	return S_OK;
}

Video::Video(const DWORD id)
	: CID{id}
	, FlagInterlaced{0x9A}
	, StereoMode{0x53B8}
	, PixelWidth{0xB0}
	, PixelHeight{0xBA}
	, DisplayWidth{0x54B0}
	, DisplayHeight{0x54BA}
	, DisplayUnit{0x54B2}
	, AspectRatioType{0x54B3}
	, ColourSpace{0x2EB524}
	, GammaValue{0x2FB523}
	, FramePerSec{0x2383E3}
{
}

[[nodiscard]] UINT64 Video::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	len += FlagInterlaced.Size();
	len += StereoMode.Size();
	len += PixelWidth.Size();
	len += PixelHeight.Size();
	len += DisplayWidth.Size();
	len += DisplayHeight.Size();
	len += DisplayUnit.Size();
	len += AspectRatioType.Size();
	len += ColourSpace.Size();
	len += GammaValue.Size();
	len += FramePerSec.Size();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT Video::Write(IStream* const pStream){
	HeaderWrite(pStream);
	FlagInterlaced.Write(pStream);
	StereoMode.Write(pStream);
	PixelWidth.Write(pStream);
	PixelHeight.Write(pStream);
	DisplayWidth.Write(pStream);
	DisplayHeight.Write(pStream);
	DisplayUnit.Write(pStream);
	AspectRatioType.Write(pStream);
	ColourSpace.Write(pStream);
	GammaValue.Write(pStream);
	FramePerSec.Write(pStream);
	return S_OK;
}

Audio::Audio(const DWORD id)
	: CID{id}
	, SamplingFrequency{0xB5}
	, OutputSamplingFrequency{0x78B5}
	, Channels{0x9F}
	, ChannelPositions{0x7D7B}
	, BitDepth{0x6264}
{
}

[[nodiscard]] UINT64 Audio::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	len += SamplingFrequency.Size();
	len += OutputSamplingFrequency.Size();
	len += Channels.Size();
	len += ChannelPositions.Size();
	len += BitDepth.Size();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT Audio::Write(IStream* const pStream){
	HeaderWrite(pStream);
	SamplingFrequency.Write(pStream);
	OutputSamplingFrequency.Write(pStream);
	Channels.Write(pStream);
	ChannelPositions.Write(pStream);
	BitDepth.Write(pStream);
	return S_OK;
}

Cluster::Cluster(const DWORD id)
	: CID{id}
	, TimeCode{0xE7}
	, Position{0xA7}
	, PrevSize{0xAB}
{
}

[[nodiscard]] UINT64 Cluster::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	len += TimeCode.Size();
	len += Position.Size();
	len += PrevSize.Size();
	len += BlockGroups.Size();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT Cluster::Write(IStream* const pStream){
	HeaderWrite(pStream);
	TimeCode.Write(pStream);
	Position.Write(pStream);
	PrevSize.Write(pStream);
	BlockGroups.Write(pStream);
	return S_OK;
}

BlockGroup::BlockGroup(const DWORD id)
	: CID{id}
	, BlockDuration{0x9B}
	, ReferencePriority{0xFA}
	, ReferenceBlock{0xFB}
	, ReferenceVirtual{0xFD}
	, CodecState{0xA4}
{
}

[[nodiscard]] UINT64 BlockGroup::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	len += BlockDuration.Size();
	len += ReferencePriority.Size();
	len += ReferenceBlock.Size();
	len += ReferenceVirtual.Size();
	len += CodecState.Size();
	len += Block.Size();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT BlockGroup::Write(IStream* const pStream){
	HeaderWrite(pStream);
	BlockDuration.Write(pStream);
	ReferencePriority.Write(pStream);
	ReferenceBlock.Write(pStream);
	ReferenceVirtual.Write(pStream);
	CodecState.Write(pStream);
	Block.Write(pStream);
	return S_OK;
}

CBlock::CBlock(const DWORD id)
	: CID{id}
	, TimeCode{0}
	, TimeCodeStop{0}
{
}

[[nodiscard]] UINT64 CBlock::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	len += TrackNumber.Size() + 2 + 1; // TrackNumber + TimeCode + Lacing
	if (BlockData.size() > 1U) {
		len += 1; // nBlockData

		for (auto it{ BlockData.cbegin() }, ce{ std::prev(BlockData.cend()) }; it != ce; ++it) {
			len += (*it)->size() / 255 + 1;
		}
	}
	for (const auto& b : BlockData) {
		len += b->size();
	}
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT CBlock::Write(IStream* const pStream){
	HeaderWrite(pStream);
	TrackNumber.Write(pStream);
	short t{ static_cast<short>(TimeCode) };
	bswap(reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(&t))), 2);
	pStream->Write(&t, 2, nullptr);
	BYTE Lacing{ 0U };
	BYTE n{ static_cast<BYTE>(BlockData.size()) };
	if (n > 1) {
		Lacing |= 2;
	}
	pStream->Write(&Lacing, 1, nullptr);
	if (n > 1) {
		pStream->Write(&n, 1, nullptr);
		for (auto it{ BlockData.cbegin() }, ce{ std::prev(BlockData.cend()) }; it != ce; ++it) {
			INT_PTR len{ static_cast<INT_PTR>((*it)->size()) };
			while (len >= 0) {
				n = static_cast<BYTE>(std::min<INT_PTR>(len, 255));
				pStream->Write(&n, 1, nullptr);
				len -= 255;
			}
		}
	}
	for (const auto& b : BlockData) {
		pStream->Write(b->data(), static_cast<ULONG>(b->size()), nullptr);
	}
	return S_OK;
}

Cue::Cue(const DWORD id)
	: CID{id}
{
}

[[nodiscard]] UINT64 Cue::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	len += CuePoints.Size();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT Cue::Write(IStream* const pStream){
	HeaderWrite(pStream);
	CuePoints.Write(pStream);
	return S_OK;
}

CuePoint::CuePoint(const DWORD id)
	: CID{id}
	, CueTime{0xB3}
{
}

[[nodiscard]] UINT64 CuePoint::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	len += CueTime.Size();
	len += CueTrackPositions.Size();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT CuePoint::Write(IStream* const pStream){
	HeaderWrite(pStream);
	CueTime.Write(pStream);
	CueTrackPositions.Write(pStream);
	return S_OK;
}

CueTrackPosition::CueTrackPosition(const DWORD id)
	: CID{id}
	, CueTrack{0xF7}
	, CueClusterPosition{0xF1}
	, CueBlockNumber{0x5387}
	, CueCodecState{0xEA}
{
}

[[nodiscard]] UINT64 CueTrackPosition::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	len += CueTrack.Size();
	len += CueClusterPosition.Size();
	len += CueBlockNumber.Size();
	len += CueCodecState.Size();
	//len += CueReferences.Size();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT CueTrackPosition::Write(IStream* const pStream){
	HeaderWrite(pStream);
	CueTrack.Write(pStream);
	CueClusterPosition.Write(pStream);
	CueBlockNumber.Write(pStream);
	CueCodecState.Write(pStream);
	//CueReferences.Write(pStream);
	return S_OK;
}

Seek::Seek(const DWORD id)
	: CID{id}
{
}

[[nodiscard]] UINT64 Seek::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	len += SeekHeads.Size();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT Seek::Write(IStream* const pStream){
	HeaderWrite(pStream);
	SeekHeads.Write(pStream);
	return S_OK;
}

SeekID::SeekID(const DWORD id)
	: CID{id}
	, m_cid{0}
{
}

[[nodiscard]] UINT64 SeekID::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	len += m_cid.Size();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT SeekID::Write(IStream* const pStream){
	HeaderWrite(pStream);
	m_cid.Write(pStream);
	return S_OK;
}

SeekHead::SeekHead(const DWORD id)
	: CID{id}
	, Position{0x53AC}
{
}

[[nodiscard]] UINT64 SeekHead::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	len += ID.Size();
	len += Position.Size();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT SeekHead::Write(IStream* const pStream){
	HeaderWrite(pStream);
	ID.Write(pStream);
	Position.Write(pStream);
	return S_OK;
}

Tags::Tags(const DWORD id)
	: CID{id}
{
}

[[nodiscard]] UINT64 Tags::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	//len += .Size();
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT Tags::Write(IStream* const pStream){
	HeaderWrite(pStream);
	//.Write(pStream);
	return S_OK;
}

Void::Void(const UINT64 len, const DWORD id)
	: CID{id}
	, m_len{len}
{
}

[[nodiscard]] UINT64 Void::Size(const bool fWithHeader) const {
	UINT64 len{ 0U };
	len += m_len;
	if (fWithHeader) {
		len += HeaderSize(len);
	}
	return len;
}

[[nodiscard]] HRESULT Void::Write(IStream* const pStream){
	HeaderWrite(pStream);
	std::array<BYTE, 64U> buff{};
	std::memset(buff.data(), 0x80, (sizeof(buff[0]) * buff.size()));
	UINT64 len{ static_cast<UINT64>(m_len) };
	for (; len >= (sizeof(buff[0]) * buff.size()); len -= (sizeof(buff[0]) * buff.size())) {
		pStream->Write(buff.data(), (sizeof(buff[0]) * buff.size()), nullptr);
	}

	if (len > 0) {
		pStream->Write(buff.data(), static_cast<ULONG>(len), nullptr);
	}

	return S_OK;
}
