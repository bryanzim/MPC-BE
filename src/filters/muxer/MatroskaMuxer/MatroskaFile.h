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

namespace MatroskaWriter
{
	class CID
	{
	protected:
		DWORD m_id;
		[[nodiscard]] UINT64 HeaderSize(const UINT64 len) const;
		[[nodiscard]] HRESULT HeaderWrite(IStream* const pStream);

	public:
		explicit CID(const DWORD id);
		[[nodiscard]] constexpr DWORD GetID() const noexcept { return m_id; }
		[[nodiscard]] virtual UINT64 Size(const bool fWithHeader = true) const;
		[[nodiscard]] virtual HRESULT Write(IStream* const pStream);
	};

	class CLength final
	{
		UINT64 m_len;
	public:
		explicit CLength(const UINT64 len = 0U) : m_len{len} {}
		CLength& operator=(const UINT64 len) {
			m_len = len;
			return *this;
		}
		[[nodiscard]] constexpr operator UINT64() const noexcept {
			return m_len;
		}
		[[nodiscard]] constexpr UINT64 Size() const noexcept {
			if (m_len == 0x00FFFFFFFFFFFFFFULL) {
				return 8;
			}

			UINT64 len{ 0U };
			for (int i{ 1 }; i <= 8; ++i) {
				if ((!(m_len & (~((static_cast<UINT64>(1) << (7 * i)) - 1)))) && ((m_len & ((static_cast<UINT64>(1) << (7 * i)) - 1)) != ((static_cast<UINT64>(1) << (7 * i)) - 1))) {
					len += i;
					break;
				}
			}
			return len;
		}
		[[nodiscard]] HRESULT Write(IStream* const pStream);
	};

	class CBinary : public std::vector<BYTE>, public CID
	{
	public:
		explicit CBinary(const DWORD id) : CID{id} {}
		CBinary& operator = (const CBinary& b) {
			assign(b.cbegin(), b.cend());
			return *this;
		}
		operator BYTE* () {
			return reinterpret_cast<BYTE*>(const_cast<void*>(static_cast<const void*>(data())));
		}
		[[nodiscard]] CBinary& Set(const CStringA str) {
			resize(str.GetLength() + 1);
			::strcpy_s(reinterpret_cast<char*>(const_cast<void*>(static_cast<const void*>(data()))), str.GetLength() + 1, str);
			return *this;
		}
		//CBinary& Set(CStringA str) {SetCount(str.GetLength()); memcpy((char*)GetData(), str, str.GetLength()); return *this;}
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class CANSI : public CStringA, public CID
	{
	public:
		explicit CANSI(const DWORD id) : CID{id} {}
		[[nodiscard]] CANSI& Set(const CStringA str) {
			CStringA::operator = (str);
			return *this;
		}
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class CUTF8 : public CStringW, public CID
	{
	public:
		explicit CUTF8(const DWORD id) : CID{id} {}
		[[nodiscard]] CUTF8& Set(const CStringW str) {
			CStringW::operator = (str);
			return *this;
		}
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	template<class T, class BASE>
	class CSimpleVar : public CID
	{
	protected:
		T m_val;
		bool m_fSet;
	public:
		explicit CSimpleVar(const DWORD id, const T val = 0) : CID{id}, m_val{val} {
			m_fSet = !!val;
		}
		BASE& operator=(const T val) {
			return Set(val);
		}
		[[nodiscard]] constexpr operator T() const noexcept {
			return m_val;
		}
		[[nodiscard]] BASE& Set(const T val) {
			m_val = val;
			m_fSet = true;
			return (*reinterpret_cast<BASE*>(const_cast<void*>(static_cast<const void*>(this))));
		}
		void UnSet() {
			m_fSet = false;
		}
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class CUInt : public CSimpleVar<UINT64, CUInt>
	{
	public:
		explicit CUInt(const DWORD id, const UINT64 val = 0U) : CSimpleVar<UINT64, CUInt>(id, val) {}
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class CInt : public CSimpleVar<INT64, CInt>
	{
	public:
		explicit CInt(const DWORD id, const INT64 val = 0) : CSimpleVar<INT64, CInt>(id, val) {}
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class CByte : public CSimpleVar<BYTE, CByte>
	{
	public:
		explicit CByte(const DWORD id, const BYTE val = 0U) : CSimpleVar<BYTE, CByte>(id, val) {}
	};

	class CShort : public CSimpleVar<short, CShort>
	{
	public:
		explicit CShort(const DWORD id, const short val = 0) : CSimpleVar<short, CShort>(id, val) {}
	};

	class CFloat : public CSimpleVar<float, CFloat>
	{
	public:
		explicit CFloat(const DWORD id, const float val = 0) : CSimpleVar<float, CFloat>(id, val) {}
	};

	template<class T>
	class CNode : public std::list<std::unique_ptr<T>>
	{
	public:
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const {
			UINT64 len{ 0U };
			for (const auto& item : *this) {
				len += item->Size(fWithHeader);
			}
			return len;
		}
		[[nodiscard]] HRESULT Write(IStream* const pStream){
			for (const auto& item : *this) {
				const HRESULT hr{ static_cast<HRESULT>(item->Write(pStream)) };
				if (FAILED(hr)) {
					return hr;
				}
			}
			return S_OK;
		}
	};

	class EBML : public CID
	{
	public:
		CUInt EBMLVersion, EBMLReadVersion;
		CUInt EBMLMaxIDLength, EBMLMaxSizeLength;
		CANSI DocType;
		CUInt DocTypeVersion, DocTypeReadVersion;

		explicit EBML(const DWORD id = 0x1A45DFA3U);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class Info : public CID
	{
	public:
		CBinary SegmentUID, PrevUID, NextUID;
		CUTF8 SegmentFilename, PrevFilename, NextFilename;
		CUInt TimeCodeScale; // [ns], default: 1.000.000
		CFloat Duration;
		CInt DateUTC;
		CUTF8 Title, MuxingApp, WritingApp;

		explicit Info(const DWORD id = 0x1549A966U);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class Video : public CID
	{
	public:
		CUInt FlagInterlaced, StereoMode;
		CUInt PixelWidth, PixelHeight, DisplayWidth, DisplayHeight, DisplayUnit;
		CUInt AspectRatioType;
		CUInt ColourSpace;
		CFloat GammaValue;
		CFloat FramePerSec;

		explicit Video(const DWORD id = 0xE0U);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class Audio : public CID
	{
	public:
		CFloat SamplingFrequency;
		CFloat OutputSamplingFrequency;
		CUInt Channels;
		CBinary ChannelPositions;
		CUInt BitDepth;

		explicit Audio(const DWORD id = 0xE1U);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class TrackEntry : public CID
	{
	public:
		enum {
			TypeVideo = 1,
			TypeAudio = 2,
			TypeComplex = 3,
			TypeLogo = 0x10,
			TypeSubtitle = 0x11,
			TypeControl = 0x20
		};
		CUInt TrackNumber, TrackUID, TrackType;
		CUInt FlagEnabled, FlagDefault, FlagLacing;
		CUInt MinCache, MaxCache;
		CUTF8 Name;
		CANSI Language;
		CBinary CodecID;
		CBinary CodecPrivate;
		CUTF8 CodecName;
		CUTF8 CodecSettings;
		CANSI CodecInfoURL;
		CANSI CodecDownloadURL;
		CUInt CodecDecodeAll;
		CUInt TrackOverlay;
		CUInt DefaultDuration;
		enum { NoDesc = 0, DescVideo = 1, DescAudio = 2 };
		int DescType;
		Video v;
		Audio a;

		explicit TrackEntry(const DWORD id = 0xAEU);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class Track : public CID
	{
	public:
		CNode<TrackEntry> TrackEntries;

		explicit Track(const DWORD id = 0x1654AE6BU);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class CBlock : public CID
	{
	public:
		CLength TrackNumber;
		REFERENCE_TIME TimeCode, TimeCodeStop;
		CNode<CBinary> BlockData;

		explicit CBlock(const DWORD id = 0xA1U);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class BlockGroup : public CID
	{
	public:
		CUInt BlockDuration;
		CUInt ReferencePriority;
		CInt ReferenceBlock;
		CInt ReferenceVirtual;
		CBinary CodecState;
		CBlock Block;
		//CNode<TimeSlice> TimeSlices;

		explicit BlockGroup(const DWORD id = 0xA0U);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class Cluster : public CID
	{
	public:
		CUInt TimeCode, Position, PrevSize;
		CNode<BlockGroup> BlockGroups;

		explicit Cluster(const DWORD id = 0x1F43B675U);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	/*class CueReference : public CID
	{
	public:
		CUInt CueRefTime, CueRefCluster, CueRefNumber, CueRefCodecState;

		CueReference(DWORD id = 0xDB);
		UINT64 Size(bool fWithHeader = true) override;
		HRESULT Write(IStream* pStream) override;
	};*/

	class CueTrackPosition : public CID
	{
	public:
		CUInt CueTrack, CueClusterPosition, CueBlockNumber, CueCodecState;
		//CNode<CueReference> CueReferences;

		explicit CueTrackPosition(const DWORD id = 0xB7U);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class CuePoint : public CID
	{
	public:
		CUInt CueTime;
		CNode<CueTrackPosition> CueTrackPositions;

		explicit CuePoint(const DWORD id = 0xBBU);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class Cue : public CID
	{
	public:
		CNode<CuePoint> CuePoints;

		explicit Cue(const DWORD id = 0x1C53BB6BU);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class SeekID : public CID
	{
		CID m_cid;
	public:
		explicit SeekID(const DWORD id = 0x53ABU);
		void Set(const DWORD id) {
			m_cid = CID(id);
		}
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class SeekHead : public CID
	{
	public:
		SeekID ID;
		CUInt Position;

		explicit SeekHead(const DWORD id = 0x4DBBU);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class Seek : public CID
	{
	public:
		CNode<SeekHead> SeekHeads;

		explicit Seek(const DWORD id = 0x114D9B74U);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class Segment : public CID
	{
	public:
		explicit Segment(const DWORD id = 0x18538067U);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class Tags : public CID
	{
	public:
		// TODO

		explicit Tags(const DWORD id = 0x1254C367U);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};

	class Void : public CID
	{
		UINT64 m_len;
	public:
		explicit Void(const UINT64 len, const DWORD id = 0xECU);
		[[nodiscard]] UINT64 Size(const bool fWithHeader = true) const override;
		[[nodiscard]] HRESULT Write(IStream* const pStream)override;
	};
}
