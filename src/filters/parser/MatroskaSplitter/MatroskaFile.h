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

#include "../BaseSplitter/BaseSplitter.h"

/* top-level master-IDs */
#define EBML_ID_HEADER			0x1A45DFA3

/* toplevel segment */
#define MATROSKA_ID_SEGMENT		0x18538067

/* Matroska top-level master IDs */
#define MATROSKA_ID_INFO		0x1549A966
#define MATROSKA_ID_TRACKS		0x1654AE6B
#define MATROSKA_ID_CUES		0x1C53BB6B
#define MATROSKA_ID_TAGS		0x1254C367
#define MATROSKA_ID_SEEKHEAD	0x114D9B74
#define MATROSKA_ID_ATTACHMENTS	0x1941A469
#define MATROSKA_ID_CLUSTER		0x1F43B675
#define MATROSKA_ID_CHAPTERS	0x1043A770

/* IDs in the cluster master */
#define MATROSKA_ID_BLOCKGROUP	0xA0
#define MATROSKA_ID_SIMPLEBLOCK	0xA3

namespace MatroskaReader
{
	class CMatroskaNode;

	class CANSI : public CStringA
	{
	public:
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};
	class CUTF8 : public CStringW
	{
	public:
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	template<class T, class BASE>
	class CSimpleVar
	{
	protected:
		T m_val;
		bool m_fValid;
	public:
		explicit CSimpleVar(const T val = 0) : m_val{val}, m_fValid{false} {}
		BASE& operator = (const BASE& v) {
			m_val = v.m_val;
			m_fValid = true;
			return *this;
		}
		BASE& operator = (T val) {
			m_val = val;
			m_fValid = true;
			return *this;
		}
		[[nodiscard]] constexpr operator T() const noexcept { return m_val; }
		[[nodiscard]] BASE& Set(const T val) {
			m_val = val;
			m_fValid = true;
			return (*reinterpret_cast<BASE*>(const_cast<void*>(static_cast<const void*>(this))));
		}
		[[nodiscard]] constexpr bool IsValid() const noexcept { return m_fValid; }
		[[nodiscard]] virtual HRESULT Parse(CMatroskaNode* const pMN);
	};

	class CUInt : public CSimpleVar<UINT64, CUInt>
	{
	public:
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};
	class CInt : public CSimpleVar<INT64, CInt>
	{
	public:
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};
	class CByte : public CSimpleVar<BYTE, CByte> {};
	class CShort : public CSimpleVar<short, CShort> {};
	class CFloat : public CSimpleVar<double, CFloat>
	{
	public:
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};
	class CID : public CSimpleVar<DWORD, CID>
	{
	public:
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};
	class CLength : public CSimpleVar<UINT64, CLength>
	{
		bool m_fSigned;
	public:
		explicit CLength(const bool fSigned = false) : m_fSigned{fSigned} {} HRESULT Parse(CMatroskaNode* const pMN);
	};
	class CSignedLength : public CLength
	{
	public:
		explicit CSignedLength() : CLength{true} {}
	};

	class ContentCompression;

	class CBinary : public std::vector<BYTE>
	{
	public:
		[[nodiscard]] CStringA ToString() const {
			return CStringA(reinterpret_cast<LPCSTR>(const_cast<void*>(static_cast<const void*>(data()))), static_cast<int>(size()));
		}
		[[nodiscard]] bool Compress(ContentCompression& cc);
		[[nodiscard]] bool Decompress(ContentCompression& cc);
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	template<class T>
	class CNode : public std::list<std::unique_ptr<T>>
	{
	public:
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class EBML
	{
	public:
		CUInt EBMLVersion, EBMLReadVersion;
		CUInt EBMLMaxIDLength, EBMLMaxSizeLength;
		CANSI DocType;
		CUInt DocTypeVersion, DocTypeReadVersion;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class Info
	{
	public:
		CBinary SegmentUID, PrevUID, NextUID;
		CUTF8 SegmentFilename, PrevFilename, NextFilename;
		CUInt TimeCodeScale; // [ns], default: 1.000.000
		CFloat Duration;
		CInt DateUTC;
		CUTF8 Title, MuxingApp, WritingApp;

		explicit Info() {
			TimeCodeScale.Set(1000000ui64);
		}
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class SeekHead
	{
	public:
		CID SeekID;
		CUInt SeekPosition;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class Seek
	{
	public:
		CNode<SeekHead> SeekHeads;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class TimeSlice
	{
	public:
		CUInt LaceNumber, FrameNumber;
		CUInt Delay, Duration;

		explicit TimeSlice() {
			LaceNumber.Set(0);
			FrameNumber.Set(0);
			Delay.Set(0);
			Duration.Set(0);
		}
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class SimpleBlock
	{
	public:
		CLength TrackNumber;
		CInt TimeCode;
		CByte Lacing;
		std::list<std::unique_ptr<CBinary>> BlockData;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN, const bool fFull);
	};

	class BlockMore
	{
	public:
		CInt BlockAddID;
		CBinary BlockAdditional;

		explicit BlockMore() {
			BlockAddID.Set(1);
		}
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class BlockAdditions
	{
	public:
		CNode<BlockMore> bm;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class BlockGroup
	{
	public:
		SimpleBlock Block;
		//				BlockVirtual
		CUInt BlockDuration;
		CUInt ReferencePriority;
		CInt ReferenceBlock;
		CInt ReferenceVirtual;
		CBinary CodecState;
		CNode<TimeSlice> TimeSlices;
		BlockAdditions ba;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN, const bool fFull);
	};

	class CBlockGroupNode : public CNode<BlockGroup>
	{
	public:
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN, const bool fFull);
	};

	class CSimpleBlockNode : public CNode<SimpleBlock>
	{
	public:
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN, const bool fFull);
	};

	class Cluster
	{
	public:
		CUInt TimeCode, Position, PrevSize;
		CBlockGroupNode BlockGroups;
		CSimpleBlockNode SimpleBlocks;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
		[[nodiscard]] HRESULT ParseTimeCode(CMatroskaNode* const pMN);
	};

	class CMasteringMetadata
	{
		bool m_bValid{ false };
	public:
		CFloat PrimaryRChromaticityX, PrimaryRChromaticityY;
		CFloat PrimaryGChromaticityX, PrimaryGChromaticityY;
		CFloat PrimaryBChromaticityX, PrimaryBChromaticityY;
		CFloat WhitePointChromaticityX, WhitePointChromaticityY;
		CFloat LuminanceMax, LuminanceMin;

		explicit CMasteringMetadata() {
			PrimaryRChromaticityX.Set(0.0); PrimaryRChromaticityY.Set(0.0);
			PrimaryGChromaticityX.Set(0.0); PrimaryGChromaticityY.Set(0.0);
			PrimaryBChromaticityX.Set(0.0); PrimaryBChromaticityX.Set(0.0);
			WhitePointChromaticityX.Set(0.0); WhitePointChromaticityY.Set(0.0);
			LuminanceMax.Set(0.0); LuminanceMin.Set(0.0);
		}
		[[nodiscard]] constexpr bool IsValid() const noexcept { return m_bValid; }
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class CColour
	{
		bool m_bValid{ false };
	public:
		CUInt MatrixCoefficients;
		CUInt ChromaSitingHorz;
		CUInt ChromaSitingVert;
		CUInt Range;
		CUInt TransferCharacteristics;
		CUInt Primaries;
		CUInt MaxCLL;
		CUInt MaxFALL;
		CMasteringMetadata MasteringMetadata;

		explicit CColour() {
			MatrixCoefficients.Set(0);
			ChromaSitingHorz.Set(0); ChromaSitingHorz.Set(0);
			Range.Set(0);
			TransferCharacteristics.Set(0);
			Primaries.Set(0);
		}
		[[nodiscard]] constexpr bool IsValid() const noexcept { return m_bValid; }
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class CProjection
	{
	public:
		CUInt   ProjectionType;
		CBinary ProjectionPrivate;
		CFloat  ProjectionPoseYaw;
		CFloat  ProjectionPosePitch;
		CFloat  ProjectionPoseRoll;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class Video
	{
	public:
		CUInt FlagInterlaced, FieldOrder, StereoMode;
		CUInt PixelWidth, PixelHeight, DisplayWidth, DisplayHeight, DisplayUnit;
		CUInt VideoPixelCropBottom, VideoPixelCropTop, VideoPixelCropLeft, VideoPixelCropRight;
		CUInt AspectRatioType;
		CUInt ColourSpace;
		CFloat GammaValue;
		CFloat FrameRate; // Number of frames per second. Informational only.

		CColour Colour;
		CProjection Projection;

		explicit Video() {
			FlagInterlaced.Set(0);
			FieldOrder.Set(-1);
			StereoMode.Set(0);
			DisplayUnit.Set(0);
			AspectRatioType.Set(0);
		}
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class Audio
	{
	public:
		CFloat SamplingFrequency;
		CFloat OutputSamplingFrequency;
		CUInt Channels;
		CBinary ChannelPositions;
		CUInt BitDepth;

		explicit Audio() {
			SamplingFrequency.Set(8000.0);
			Channels.Set(1);
		}
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class ContentCompression
	{
	public:
		CUInt ContentCompAlgo;
		enum {ZLIB, BZLIB, LZO1X, HDRSTRIP};
		CBinary ContentCompSettings;

		explicit ContentCompression() {
			ContentCompAlgo.Set(ZLIB);
		}
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class ContentEncryption
	{
	public:
		CUInt ContentEncAlgo;
		enum {UNKE, DES, THREEDES, TWOFISH, BLOWFISH, AES};
		CBinary ContentEncKeyID, ContentSignature, ContentSigKeyID;
		CUInt ContentSigAlgo;
		enum {UNKS, RSA};
		CUInt ContentSigHashAlgo;
		enum {UNKSH, SHA1_160, MD5};

		explicit ContentEncryption() {
			ContentEncAlgo.Set(0);
			ContentSigAlgo.Set(0);
			ContentSigHashAlgo.Set(0);
		}
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class ContentEncoding
	{
	public:
		CUInt ContentEncodingOrder;
		CUInt ContentEncodingScope;
		enum {AllFrameContents = 1, TracksPrivateData = 2};
		CUInt ContentEncodingType;
		enum {Compression, Encryption};
		ContentCompression cc;
		ContentEncryption ce;

		explicit ContentEncoding() {
			ContentEncodingOrder.Set(0);
			ContentEncodingScope.Set(AllFrameContents);
			ContentEncodingType.Set(Compression);
		}
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class ContentEncodings
	{
	public:
		CNode<ContentEncoding> ce;

		explicit ContentEncodings() = default;
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class BlockAdditionMapping
	{
	public:
		CUInt Value;
		CANSI Name;
		CUInt Type;
		CBinary ExtraData;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class TrackEntry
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
		CUInt FlagEnabled, FlagDefault, FlagLacing, FlagForced;
		CUInt MinCache, MaxCache;
		CUTF8 Name;
		CANSI Language{ "eng" };
		CANSI LanguageBCP47;
		CBinary CodecID;
		CBinary CodecPrivate;
		CUTF8 CodecName;
		CUTF8 CodecSettings;
		CANSI CodecInfoURL;
		CANSI CodecDownloadURL;
		CUInt CodecDecodeAll;
		CUInt TrackOverlay;
		CUInt DefaultDuration;
		CUInt MaxBlockAdditionID;
		CFloat TrackTimecodeScale;
		enum {NoDesc = 0, DescVideo = 1, DescAudio = 2};
		unsigned int DescType;
		Video v;
		Audio a;
		ContentEncodings ces;
		CNode<BlockAdditionMapping> BlockAdditionMappings;

		explicit TrackEntry() {
			DescType = NoDesc;
			FlagEnabled.Set(1);
			FlagDefault.Set(1);
			FlagLacing.Set(1);
			FlagForced.Set(0);
			MinCache.Set(0);
			TrackTimecodeScale.Set(1.0f);
			MaxBlockAdditionID.Set(0);
			CodecDecodeAll.Set(1);
		}
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);

		[[nodiscard]] bool Expand(CBinary& data, const UINT64 Scope);
	};

	class Track
	{
	public:
		CNode<TrackEntry> TrackEntries;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class CueReference
	{
	public:
		CUInt CueRefTime, CueRefCluster, CueRefNumber, CueRefCodecState;

		explicit CueReference() {
			CueRefNumber.Set(1);
			CueRefCodecState.Set(0);
		}
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class CueTrackPosition
	{
	public:
		CUInt CueTrack, CueDuration, CueRelativePosition, CueClusterPosition, CueBlockNumber, CueCodecState;
		CNode<CueReference> CueReferences;

		explicit CueTrackPosition() {
			CueBlockNumber.Set(1);
			CueCodecState.Set(0);
		}
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class CuePoint
	{
	public:
		CUInt CueTime;
		CNode<CueTrackPosition> CueTrackPositions;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class Cue
	{
	public:
		CNode<CuePoint> CuePoints;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class AttachedFile
	{
	public:
		CUTF8 FileDescription;
		CUTF8 FileName;
		CANSI FileMimeType;
		UINT64 FileDataPos, FileDataLen; // BYTE* FileData
		CUInt FileUID;

		explicit AttachedFile() {
			FileDataPos = FileDataLen = 0;
		}
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class Attachment
	{
	public:
		CNode<AttachedFile> AttachedFiles;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class ChapterDisplay
	{
	public:
		CUTF8 ChapString;
		CANSI ChapLanguage{ "eng" };
		CANSI ChapLanguageBCP47;
		CANSI ChapCountry;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class ChapterAtom
	{
	public:
		CUInt ChapterUID;
		CUInt ChapterTimeStart, ChapterTimeEnd, ChapterFlagHidden, ChapterFlagEnabled;
		//CNode<CUInt> ChapterTracks; // TODO
		CNode<ChapterDisplay> ChapterDisplays;
		CNode<ChapterAtom> ChapterAtoms;

		explicit ChapterAtom() {
			ChapterUID.Set(0);// 0 = not set (ChapUID zero not allow by Matroska specs)
			ChapterFlagHidden.Set(0);
			ChapterFlagEnabled.Set(1);
		}
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
		[[nodiscard]] ChapterAtom* FindChapterAtom(const UINT64 id);
	};

	class EditionEntry : public ChapterAtom
	{
	public:
		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class Chapter
	{
	public:
		CNode<EditionEntry> EditionEntries;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class Targets
	{
	public:
		CUInt TargetTypeValue;
		CANSI TargetType;
		CUInt TrackUID;
		CUInt EditionUID;
		CUInt ChapterUID;
		CUInt AttachmentUID;

		explicit Targets() {
			TargetTypeValue.Set(50);
		}

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class SimpleTag
	{
	public:
		CUTF8 TagName;
		CANSI TagLanguage{ "und" };
		CANSI TagLanguageBCP47;
		CUTF8 TagString;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class Tag
	{
	public:
		CNode<SimpleTag> SimpleTag;
		CNode<Targets> Targets;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class Tags
	{
	public:
		CNode<Tag> Tag;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class Segment
	{
	public:
		UINT64 pos, len;
		Info SegmentInfo;
		CNode<Seek> MetaSeekInfo;
		CNode<Cluster> Clusters;
		CNode<Track> Tracks;
		CNode<Cue> Cues;
		CNode<Attachment> Attachments;
		CNode<Chapter> Chapters;
		CNode<Tags> Tags;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
		[[nodiscard]] HRESULT ParseMinimal(CMatroskaNode* const pMN);

		[[nodiscard]] UINT64 GetMasterTrack() const;

		[[nodiscard]] REFERENCE_TIME GetRefTime(const INT64 t) const   {
			return llMulDiv(t, SegmentInfo.TimeCodeScale, 100, 0);
		}
		[[nodiscard]] ChapterAtom* FindChapterAtom(const UINT64 id, const int nEditionEntry = 0) const;
	};

	class CMatroskaFile : public CBaseSplitterFileEx
	{
	public:
		CMatroskaFile(IAsyncReader* const pAsyncReader, HRESULT& hr);
		virtual ~CMatroskaFile() {}

		[[nodiscard]] HRESULT Init();

		//using CBaseSplitterFile::Read;
		template <class T> HRESULT Read(T& var);

		EBML m_ebml;
		Segment m_segment;
		REFERENCE_TIME m_rtOffset;

		[[nodiscard]] HRESULT Parse(CMatroskaNode* const pMN);
	};

	class CMatroskaNode
	{
		CMatroskaNode* m_pParent;
		CMatroskaFile* m_pMF;

		[[nodiscard]] bool Resync();

	public:
		CID m_id;
		CLength m_len;
		UINT64 m_filepos, m_start;

		[[nodiscard]] HRESULT Parse();

	public:
		explicit CMatroskaNode(CMatroskaFile* const pMF); // creates the root
		explicit CMatroskaNode(CMatroskaNode* const pParent);

		[[nodiscard]] CMatroskaNode* Parent() const {
			return m_pParent;
		}
		std::unique_ptr<CMatroskaNode> Child(const DWORD id = 0U, const bool fSearch = true);
		[[nodiscard]] bool Next(const bool fSame = false);
		[[nodiscard]] bool Find(const DWORD id, const bool fSearch = true);

		[[nodiscard]] UINT64 FindPos(const DWORD id, const UINT64 start = 0U) const;

		void SeekTo(const UINT64 pos);
		[[nodiscard]] UINT64 GetPos() const;
		[[nodiscard]] UINT64 GetLength() const;
		template <class T> HRESULT Read(T& var);
		[[nodiscard]] HRESULT Read(BYTE* const pData, const UINT64 len);

		std::unique_ptr<CMatroskaNode> Copy();

		[[nodiscard]] std::unique_ptr<CMatroskaNode> GetFirstBlock();
		[[nodiscard]] bool NextBlock();

		[[nodiscard]] bool IsRandomAccess() const {
			return m_pMF->IsRandomAccess();
		}
	};
}
