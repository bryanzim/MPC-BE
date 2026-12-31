#pragma once

#include "Ap4Array.h"
#include "Ap4File.h"
#include "Ap4MpcFragmentTable.h"
#include "Ap4Movie.h"
#include "Ap4Sample.h"
#include "Ap4Track.h"

#include <cstdint>
#include <map>

#ifndef REFERENCE_TIME
using REFERENCE_TIME = std::int64_t;
#endif

using AP4_Duration = unsigned long long;

class AP4_IndexTableEntry
{
public:
	AP4_IndexTableEntry() = default;
	AP4_IndexTableEntry(const AP4_Ordinal index,
		const AP4_SI64 cts,
		const REFERENCE_TIME rt,
		const AP4_Offset offset)
		: m_index(index)
		, m_cts(cts)
		, m_rt(rt)
		, m_offset(offset)
	{
	}

	AP4_Ordinal m_index{ 0 };
	AP4_SI64 m_cts{ 0 };
	REFERENCE_TIME m_rt{ 0 };
	AP4_Offset m_offset{ 0 };
};

class AP4_MpcPlayback
{
public:
	explicit AP4_MpcPlayback(AP4_ByteStream& stream, AP4_AtomFactory& atom_factory, bool url, AP4_Position start);
	~AP4_MpcPlayback();

	AP4_MpcPlayback(const AP4_MpcPlayback&) = delete;
	AP4_MpcPlayback& operator=(const AP4_MpcPlayback&) = delete;

	[[nodiscard]] AP4_Movie* GetMovie() const;
	[[nodiscard]] bool IsSubpicture(const AP4_Track* track) const;
	[[nodiscard]] AP4_Cardinal GetSampleCount(const AP4_Track* track) const;
	[[nodiscard]] AP4_UI64 GetDuration(const AP4_Track* track) const;
	[[nodiscard]] double GetDurationHighPrecision(const AP4_Track* track) const;
	AP4_Result GetSample(AP4_Track* track, AP4_Ordinal index, AP4_Sample& sample);
	AP4_Result ReadSample(AP4_Track* track, AP4_Ordinal index, AP4_Sample& sample, AP4_DataBuffer& data);
	AP4_Result GetSampleIndexForRefTime(AP4_Track* track, REFERENCE_TIME rt, AP4_Ordinal& index);
	[[nodiscard]] bool HasIndex(const AP4_Track* track) const;
	[[nodiscard]] const AP4_Array<AP4_IndexTableEntry>& GetIndexEntries(const AP4_Track* track) const;
	AP4_Result GetIndexForRefTime(const AP4_Track* track, REFERENCE_TIME rt, AP4_Ordinal& index, AP4_SI64& cts, AP4_Offset& offset);

	[[nodiscard]] AP4_Duration GetFragmentsDurationMs() const;
	[[nodiscard]] bool HasFragmentsIndex() const;
	[[nodiscard]] const AP4_Array<AP4_IndexTableEntry>& GetFragmentsIndexEntries() const;
	AP4_Result SelectMoof(REFERENCE_TIME rt);
	AP4_Result SwitchNextMoof();

private:
	struct FragmentRef
	{
		AP4_UI64 offset{ 0 };
		AP4_UI32 size{ 0 };
		AP4_UI64 start_time{ 0 };
		AP4_UI64 duration{ 0 };
	};

	struct FragmentsData
	{
		AP4_UI32 time_scale{ 0 };
		AP4_UI64 duration{ 0 };
		AP4_Cardinal current_moof{ 0 };
		AP4_Array<AP4_IndexTableEntry> index_entries;
		AP4_Array<FragmentRef> fragments;
		AP4_Array<AP4_ContainerAtom*> moof_atoms;
		AP4_Array<AP4_Offset> moof_offsets;
	};

	struct TrackState
	{
		AP4_Array<AP4_IndexTableEntry> index_entries;
		AP4_MpcFragmentSampleTable fragments;
	};

	void BuildTrackIndexes();
	void ScanFragments(bool url);
	void ProcessMoof(AP4_ContainerAtom* moof, AP4_Offset offset, AP4_UI64 dts, bool clear_sample_table);
	AP4_Result SwitchMoof(AP4_UI32 id, AP4_Cardinal index, AP4_UI64 offset, AP4_UI64 size, AP4_UI64 dts);
	AP4_Result SwitchFirstMoof();
	void CreateFragmentFromStdSamples(AP4_Track* track, TrackState& state);
	void CreateIndexFromFragment(AP4_Track* track, TrackState& state);
	[[nodiscard]] TrackState& State(const AP4_Track* track);
	[[nodiscard]] const TrackState& State(const AP4_Track* track) const;
	[[nodiscard]] FragmentsData* FragmentsForFirstTrack();
	[[nodiscard]] const FragmentsData* FragmentsForFirstTrack() const;

	AP4_ByteStream* m_Stream{ nullptr };
	AP4_AtomFactory* m_Factory{ nullptr };
	AP4_File* m_File{ nullptr };
	AP4_Position m_Start{ 0 };
	std::map<AP4_UI32, TrackState> m_Tracks;
	std::map<AP4_UI32, FragmentsData> m_Fragments;
	AP4_Array<AP4_IndexTableEntry> m_EmptyIndex;
};
