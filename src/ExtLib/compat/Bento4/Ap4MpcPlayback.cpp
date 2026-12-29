#include "Ap4MpcPlayback.h"

#include "Ap4Atom.h"
#include "Ap4AtomFactory.h"
#include "Ap4ContainerAtom.h"
#include "Ap4HdlrAtom.h"
#include "Ap4MfhdAtom.h"
#include "Ap4SbgpAtom.h"
#include "Ap4SidxAtom.h"
#include "Ap4StssAtom.h"
#include "Ap4TfdtAtom.h"
#include "Ap4TfhdAtom.h"
#include "Ap4SampleTable.h"
#include "Ap4TrakAtom.h"
#include "Ap4TrexAtom.h"
#include "Ap4TrunAtom.h"
#include "Ap4Utils.h"

#include <Windows.h>

namespace
{
	constexpr AP4_UI32 kHandlerSubp = AP4_ATOM_TYPE('s', 'u', 'b', 'p');
	constexpr ULONGLONG kUrlTimeoutMs = 5000ULL;

	AP4_Track* FindTrack(AP4_Movie* movie, const AP4_UI32 id)
	{
		return (movie != nullptr) ? movie->GetTrack(id) : nullptr;
	}
}

AP4_MpcPlayback::AP4_MpcPlayback(AP4_ByteStream& stream, AP4_AtomFactory& atom_factory, const bool url, const AP4_Position start)
	: m_Stream(&stream)
	, m_Factory(&atom_factory)
	, m_Start(start)
{
	m_Stream->AddReference();
	m_File = new AP4_File(stream, atom_factory, false);
	if (GetMovie() == nullptr)
	{
		return;
	}

	BuildTrackIndexes();
	ScanFragments(url);
}

AP4_MpcPlayback::~AP4_MpcPlayback()
{
	for (auto& entry : m_Fragments)
	{
		for (AP4_Cardinal i = 0; i < entry.second.moof_atoms.ItemCount(); ++i)
		{
			delete entry.second.moof_atoms[i];
			entry.second.moof_atoms[i] = nullptr;
		}
	}
	delete m_File;
	if (m_Stream != nullptr)
	{
		m_Stream->Release();
	}
}

AP4_Movie* AP4_MpcPlayback::GetMovie() const
{
	return (m_File != nullptr) ? m_File->GetMovie() : nullptr;
}

bool AP4_MpcPlayback::IsSubpicture(const AP4_Track* track) const
{
	return (track != nullptr) && (track->GetHandlerType() == kHandlerSubp);
}

AP4_MpcPlayback::TrackState& AP4_MpcPlayback::State(const AP4_Track* track)
{
	return m_Tracks[track->GetId()];
}

const AP4_MpcPlayback::TrackState& AP4_MpcPlayback::State(const AP4_Track* track) const
{
	return m_Tracks.at(track->GetId());
}

AP4_Cardinal AP4_MpcPlayback::GetSampleCount(const AP4_Track* track) const
{
	if (track == nullptr)
	{
		return 0;
	}
	const TrackState& state = State(track);
	if (state.fragments.GetDuration() != 0)
	{
		return state.fragments.GetSampleCount();
	}
	return track->GetSampleCount();
}

AP4_UI64 AP4_MpcPlayback::GetDuration(const AP4_Track* track) const
{
	if (track == nullptr)
	{
		return 0;
	}
	const TrackState& state = State(track);
	if (state.fragments.GetDuration() != 0)
	{
		return state.fragments.GetDuration();
	}
	return track->GetDuration();
}

double AP4_MpcPlayback::GetDurationHighPrecision(const AP4_Track* track) const
{
	if (track == nullptr)
	{
		return 0.0;
	}
	const TrackState& state = State(track);
	const AP4_UI64 duration = GetDuration(track);
	const AP4_UI32 units = (state.fragments.GetDuration() != 0) ? track->GetMediaTimeScale() : track->GetMovieTimeScale();
	return (units != 0) ? (static_cast<double>(duration) * 1000.0 / units) : 0.0;
}

AP4_Result AP4_MpcPlayback::GetSample(AP4_Track* track, const AP4_Ordinal index, AP4_Sample& sample)
{
	if (track == nullptr)
	{
		return AP4_FAILURE;
	}
	TrackState& state = State(track);
	if (state.fragments.GetDuration() != 0)
	{
		return state.fragments.GetSample(index, sample);
	}
	return track->GetSample(index, sample);
}

AP4_Result AP4_MpcPlayback::ReadSample(AP4_Track* track, const AP4_Ordinal index, AP4_Sample& sample, AP4_DataBuffer& data)
{
	const AP4_Result result = GetSample(track, index, sample);
	if (AP4_FAILED(result))
	{
		return result;
	}
	return sample.ReadData(data);
}

AP4_Result AP4_MpcPlayback::GetSampleIndexForRefTime(AP4_Track* track, const REFERENCE_TIME rt, AP4_Ordinal& index)
{
	if (track == nullptr)
	{
		return AP4_FAILURE;
	}

	const AP4_UI64 ts = static_cast<AP4_UI64>((static_cast<double>(rt) * track->GetMediaTimeScale() + 5000000.0) / 10000000.0);
	TrackState& state = State(track);
	if (state.fragments.GetDuration() != 0)
	{
		return state.fragments.GetSampleIndexForTimeStamp(static_cast<AP4_SI64>(ts), index);
	}
	if (track->GetSampleTable() == nullptr)
	{
		return AP4_FAILURE;
	}
	return track->GetSampleTable()->GetSampleIndexForTimeStamp(ts, index);
}

bool AP4_MpcPlayback::HasIndex(const AP4_Track* track) const
{
	return (track != nullptr) && (State(track).index_entries.ItemCount() > 0);
}

const AP4_Array<AP4_IndexTableEntry>& AP4_MpcPlayback::GetIndexEntries(const AP4_Track* track) const
{
	if (track == nullptr)
	{
		return m_EmptyIndex;
	}
	return State(track).index_entries;
}

AP4_Result AP4_MpcPlayback::GetIndexForRefTime(const AP4_Track* track,
	const REFERENCE_TIME rt,
	AP4_Ordinal& index,
	AP4_SI64& cts,
	AP4_Offset& offset)
{
	if ((track == nullptr) || (State(track).index_entries.ItemCount() == 0))
	{
		return AP4_FAILURE;
	}

	const AP4_Array<AP4_IndexTableEntry>& entries = State(track).index_entries;
	for (AP4_Ordinal i = 0; i < entries.ItemCount(); ++i)
	{
		if (entries[i].m_rt > rt)
		{
			const AP4_IndexTableEntry& entry = entries[(i != 0) ? (i - 1) : 0];
			index = entry.m_index;
			cts = entry.m_cts;
			offset = entry.m_offset;
			return AP4_SUCCESS;
		}
	}

	const AP4_IndexTableEntry& entry = entries[entries.ItemCount() - 1];
	index = entry.m_index;
	cts = entry.m_cts;
	offset = entry.m_offset;
	return AP4_SUCCESS;
}

void AP4_MpcPlayback::BuildTrackIndexes()
{
	AP4_Movie* movie = GetMovie();
	if (movie == nullptr)
	{
		return;
	}

	for (AP4_List<AP4_Track>::Item* item = movie->GetTracks().FirstItem(); item != nullptr; item = item->GetNext())
	{
		AP4_Track* track = item->GetData();
		TrackState& state = m_Tracks[track->GetId()];
		if (track->GetType() != AP4_Track::TYPE_VIDEO)
		{
			continue;
		}

		AP4_ContainerAtom* stbl = nullptr;
		if (track->GetTrakAtom() != nullptr)
		{
			stbl = dynamic_cast<AP4_ContainerAtom*>(const_cast<AP4_TrakAtom*>(track->GetTrakAtom())->FindChild("mdia/minf/stbl"));
		}
		if (stbl == nullptr)
		{
			continue;
		}

		if (auto* stss = dynamic_cast<AP4_StssAtom*>(stbl->FindChild("stss")))
		{
			const AP4_Array<AP4_UI32>& entries = stss->GetEntries();
			if (AP4_SUCCEEDED(state.index_entries.EnsureCapacity(entries.ItemCount())))
			{
				for (AP4_Cardinal i = 0; i < entries.ItemCount(); ++i)
				{
					const AP4_UI32 sample_index = entries[i] - 1U;
					AP4_Sample sample;
					if (AP4_SUCCEEDED(track->GetSample(sample_index, sample)))
					{
						const REFERENCE_TIME rt = static_cast<REFERENCE_TIME>(10000000.0 / track->GetMediaTimeScale() * sample.GetCts());
						if (AP4_FAILED(state.index_entries.Append(AP4_IndexTableEntry(sample_index, static_cast<AP4_SI64>(sample.GetCts()), rt, sample.GetOffset()))))
						{
							break;
						}
					}
				}
			}
		}

		if (state.index_entries.ItemCount() <= 1)
		{
			if (auto* sbgp = dynamic_cast<AP4_SbgpAtom*>(stbl->FindChild("sbgp")))
			{
				if (sbgp->GetGroupingType() == AP4_ATOM_TYPE('r', 'a', 'p', ' '))
				{
					const auto& entries = sbgp->GetEntries();
					AP4_Cardinal sample_index = 0;
					for (AP4_Cardinal i = 0; i < entries.ItemCount(); ++i)
					{
						if (entries[i].group_description_index > 0)
						{
							for (AP4_UI32 k = 0; k < entries[i].sample_count; ++k)
							{
								AP4_Sample sample;
								if (AP4_SUCCEEDED(track->GetSample(sample_index, sample)))
								{
									const REFERENCE_TIME rt = static_cast<REFERENCE_TIME>(10000000.0 / track->GetMediaTimeScale() * sample.GetCts());
									if (AP4_FAILED(state.index_entries.Append(AP4_IndexTableEntry(sample_index, static_cast<AP4_SI64>(sample.GetCts()), rt, sample.GetOffset()))))
									{
										break;
									}
								}
								++sample_index;
							}
						}
						else
						{
							sample_index += entries[i].sample_count;
						}
					}
				}
			}
		}
	}
}

void AP4_MpcPlayback::ScanFragments(const bool url)
{
	AP4_Movie* movie = GetMovie();
	if ((movie == nullptr) || (m_Stream == nullptr) || (m_Factory == nullptr))
	{
		return;
	}

	m_Stream->Seek(m_Start);
	const ULONGLONG start_tick = GetTickCount64();
	std::map<AP4_UI32, FragmentsData> sidx_atoms;
	AP4_Atom* atom = nullptr;
	while (AP4_SUCCEEDED(m_Factory->CreateAtomFromStream(*m_Stream, atom)))
	{
		AP4_Position atom_end = 0;
		m_Stream->Tell(atom_end);
		const AP4_Position atom_start = atom_end - static_cast<AP4_Position>(atom->GetSize());

		if (atom->GetType() == AP4_ATOM_TYPE_SIDX)
		{
			auto* sidx = dynamic_cast<AP4_SidxAtom*>(atom);
			if (sidx != nullptr)
			{
				FragmentsData& data = sidx_atoms[sidx->GetReferenceId()];
				if (data.fragments.ItemCount() == 0)
				{
					data.time_scale = sidx->GetTimeScale();
				}
				AP4_UI64 offset = atom_end + sidx->GetFirstOffset();
				AP4_UI64 start_time = sidx->GetEarliestPresentationTime();
				const AP4_Array<AP4_SidxAtom::Reference>& refs = sidx->GetReferences();
				for (AP4_Cardinal i = 0; i < refs.ItemCount(); ++i)
				{
					FragmentRef fragment;
					fragment.offset = offset;
					fragment.size = refs[i].m_ReferencedSize & 0x7FFFFFFFU;
					fragment.start_time = start_time;
					fragment.duration = refs[i].m_SubsegmentDuration;
					data.fragments.Append(fragment);
					data.duration += fragment.duration;
					start_time += fragment.duration;
					offset += fragment.size;
				}
			}
			delete atom;
			if (url && ((GetTickCount64() - start_tick) >= kUrlTimeoutMs))
			{
				break;
			}
			continue;
		}

		if ((atom->GetType() == AP4_ATOM_TYPE_MOOF) && sidx_atoms.empty())
		{
			ProcessMoof(dynamic_cast<AP4_ContainerAtom*>(atom), atom_end, 0, false);
			if (url && ((GetTickCount64() - start_tick) >= kUrlTimeoutMs))
			{
				delete atom;
				break;
			}
		}

		delete atom;
	}

	if (!sidx_atoms.empty())
	{
		m_Fragments = std::move(sidx_atoms);
		for (auto& entry : m_Fragments)
		{
			FragmentsData& data = entry.second;
			AP4_UI32 media_time_scale = data.time_scale;
			if (AP4_Track* track = FindTrack(movie, entry.first))
			{
				media_time_scale = track->GetMediaTimeScale();
			}
			data.index_entries.SetItemCount(data.fragments.ItemCount());
			data.moof_atoms.SetItemCount(data.fragments.ItemCount());
			data.moof_offsets.SetItemCount(data.fragments.ItemCount());
			for (AP4_Cardinal i = 0; i < data.fragments.ItemCount(); ++i)
			{
				FragmentRef fragment = data.fragments[i];
				fragment.start_time = AP4_ConvertTime(fragment.start_time, data.time_scale, media_time_scale);
				fragment.duration = AP4_ConvertTime(fragment.duration, data.time_scale, media_time_scale);
				data.fragments[i] = fragment;
				AP4_IndexTableEntry& index = data.index_entries[i];
				index.m_cts = static_cast<AP4_SI64>(fragment.start_time);
				index.m_index = i;
				index.m_offset = fragment.offset;
				index.m_rt = static_cast<REFERENCE_TIME>(10000000.0 / data.time_scale * data.fragments[i].start_time);
			}
		}
		SwitchFirstMoof();
		return;
	}

	if (movie->HasFragments())
	{
		for (AP4_List<AP4_Track>::Item* item = movie->GetTracks().FirstItem(); item != nullptr; item = item->GetNext())
		{
			AP4_Track* track = item->GetData();
			if (track->GetType() == AP4_Track::TYPE_VIDEO)
			{
				CreateIndexFromFragment(track, State(track));
				if (HasIndex(track))
				{
					break;
				}
			}
		}
	}
}

void AP4_MpcPlayback::ProcessMoof(AP4_ContainerAtom* moof, const AP4_Offset offset, const AP4_UI64 dts, const bool clear_sample_table)
{
	AP4_Movie* movie = GetMovie();
	if ((moof == nullptr) || (movie == nullptr) || (m_Stream == nullptr))
	{
		return;
	}

	const AP4_Offset moof_offset = offset - static_cast<AP4_Offset>(moof->GetSize());
	AP4_Offset mdat_payload_offset = offset + AP4_ATOM_HEADER_SIZE;
	auto* mfhd = dynamic_cast<AP4_MfhdAtom*>(moof->GetChild(AP4_ATOM_TYPE_MFHD));
	if (mfhd == nullptr)
	{
		return;
	}

	for (AP4_List<AP4_Atom>::Item* item = moof->GetChildren().FirstItem(); item != nullptr; item = item->GetNext())
	{
		auto* traf = dynamic_cast<AP4_ContainerAtom*>(item->GetData());
		if ((traf == nullptr) || (traf->GetType() != AP4_ATOM_TYPE_TRAF))
		{
			continue;
		}
		auto* tfhd = dynamic_cast<AP4_TfhdAtom*>(traf->GetChild(AP4_ATOM_TYPE_TFHD));
		if (tfhd == nullptr)
		{
			continue;
		}
		AP4_Track* track = movie->GetTrack(tfhd->GetTrackId());
		if (track == nullptr)
		{
			continue;
		}

		auto* tfdt = dynamic_cast<AP4_TfdtAtom*>(traf->GetChild(AP4_ATOM_TYPE_TFDT));
		AP4_TrexAtom* trex = nullptr;
		if (auto* mvex = dynamic_cast<AP4_ContainerAtom*>(movie->GetMoovAtom()->GetChild(AP4_ATOM_TYPE_MVEX)))
		{
			for (AP4_List<AP4_Atom>::Item* child = mvex->GetChildren().FirstItem(); child != nullptr; child = child->GetNext())
			{
				auto* candidate = dynamic_cast<AP4_TrexAtom*>(child->GetData());
				if ((candidate != nullptr) && (candidate->GetTrackId() == tfhd->GetTrackId()))
				{
					trex = candidate;
					break;
				}
			}
		}

		TrackState& state = State(track);
		if (clear_sample_table)
		{
			state.fragments.Clear();
		}

		AP4_Cardinal sample_count = 0;
		for (AP4_List<AP4_Atom>::Item* child = traf->GetChildren().FirstItem(); child != nullptr; child = child->GetNext())
		{
			if (auto* trun = dynamic_cast<AP4_TrunAtom*>(child->GetData()))
			{
				sample_count += trun->GetEntries().ItemCount();
			}
		}
		if (sample_count == 0)
		{
			return;
		}
		if (state.fragments.GetSampleCount() == 0)
		{
			CreateFragmentFromStdSamples(track, state);
		}
		if (AP4_FAILED(state.fragments.EnsureCapacity(sample_count + state.fragments.GetSampleCount())))
		{
			return;
		}

		AP4_UI64 dts_origin = (tfdt != nullptr) ? tfdt->GetBaseMediaDecodeTime() : dts;
		for (AP4_List<AP4_Atom>::Item* child = traf->GetChildren().FirstItem(); child != nullptr; child = child->GetNext())
		{
			if (auto* trun = dynamic_cast<AP4_TrunAtom*>(child->GetData()))
			{
				state.fragments.AddTrun(trun, tfhd, trex, *m_Stream, dts_origin, moof_offset, mdat_payload_offset);
			}
		}
	}
}

AP4_MpcPlayback::FragmentsData* AP4_MpcPlayback::FragmentsForFirstTrack()
{
	AP4_Movie* movie = GetMovie();
	if ((movie == nullptr) || (movie->GetTracks().FirstItem() == nullptr) || m_Fragments.empty())
	{
		return nullptr;
	}
	const AP4_UI32 id = movie->GetTracks().FirstItem()->GetData()->GetId();
	const auto it = m_Fragments.find(id);
	return (it != m_Fragments.end()) ? &it->second : nullptr;
}

const AP4_MpcPlayback::FragmentsData* AP4_MpcPlayback::FragmentsForFirstTrack() const
{
	AP4_Movie* movie = GetMovie();
	if ((movie == nullptr) || (movie->GetTracks().FirstItem() == nullptr) || m_Fragments.empty())
	{
		return nullptr;
	}
	const AP4_UI32 id = movie->GetTracks().FirstItem()->GetData()->GetId();
	const auto it = m_Fragments.find(id);
	return (it != m_Fragments.end()) ? &it->second : nullptr;
}

AP4_Duration AP4_MpcPlayback::GetFragmentsDurationMs() const
{
	if (const FragmentsData* data = FragmentsForFirstTrack())
	{
		return AP4_ConvertTime(data->duration, data->time_scale, 1000);
	}
	return 0;
}

bool AP4_MpcPlayback::HasFragmentsIndex() const
{
	const FragmentsData* data = FragmentsForFirstTrack();
	return (data != nullptr) && (data->index_entries.ItemCount() > 0);
}

const AP4_Array<AP4_IndexTableEntry>& AP4_MpcPlayback::GetFragmentsIndexEntries() const
{
	if (const FragmentsData* data = FragmentsForFirstTrack())
	{
		return data->index_entries;
	}
	return m_EmptyIndex;
}

AP4_Result AP4_MpcPlayback::SelectMoof(const REFERENCE_TIME rt)
{
	if (m_Fragments.empty())
	{
		return AP4_FAILURE;
	}

	std::size_t switched = 0;
	for (auto& entry : m_Fragments)
	{
		FragmentsData& data = entry.second;
		const AP4_UI64 ts = static_cast<AP4_UI64>((static_cast<double>(rt) * data.time_scale + 5000000.0) / 10000000.0);
		for (AP4_Cardinal index = data.fragments.ItemCount(); index > 0; --index)
		{
			const AP4_Cardinal current = index - 1;
			if ((data.fragments[current].start_time <= ts) || (current == 0))
			{
				if (data.current_moof == current)
				{
					++switched;
					break;
				}
				if (AP4_SUCCEEDED(SwitchMoof(entry.first, current, data.fragments[current].offset, data.fragments[current].size, data.fragments[current].start_time)))
				{
					data.current_moof = current;
					++switched;
				}
				break;
			}
		}
	}

	return (switched == m_Fragments.size()) ? AP4_SUCCESS : AP4_FAILURE;
}

AP4_Result AP4_MpcPlayback::SwitchMoof(const AP4_UI32 id,
	const AP4_Cardinal index,
	AP4_UI64 offset,
	const AP4_UI64 size,
	const AP4_UI64 dts)
{
	const auto it = m_Fragments.find(id);
	if ((it == m_Fragments.end()) || (m_Stream == nullptr) || (m_Factory == nullptr))
	{
		return AP4_FAILURE;
	}

	FragmentsData& data = it->second;
	AP4_UI64 segment_size = size;
	AP4_Atom* atom = data.moof_atoms[index];
	if (atom != nullptr)
	{
		offset = data.moof_offsets[index];
	}
	else
	{
		m_Stream->Seek(offset);
		AP4_LargeSize available = size;
		if (AP4_SUCCEEDED(m_Factory->CreateAtomFromStream(*m_Stream, available, atom)))
		{
			m_Stream->Tell(offset);
		}
	}

	if ((atom != nullptr) && (atom->GetType() == AP4_ATOM_TYPE_MOOF))
	{
		ProcessMoof(dynamic_cast<AP4_ContainerAtom*>(atom), offset, dts, true);
		if (data.moof_atoms[index] == nullptr)
		{
			data.moof_atoms[index] = dynamic_cast<AP4_ContainerAtom*>(atom);
			data.moof_offsets[index] = offset;
		}
		segment_size -= atom->GetSize();

		for (;;)
		{
			m_Stream->Seek(offset);
			AP4_Atom* next_atom = nullptr;
			AP4_LargeSize available = segment_size;
			if (AP4_SUCCEEDED(m_Factory->CreateAtomFromStream(*m_Stream, available, next_atom)))
			{
				if ((next_atom->GetType() == AP4_ATOM_TYPE_MDAT) && (segment_size != 0))
				{
					delete next_atom;
					available = segment_size;
					if (AP4_SUCCEEDED(m_Factory->CreateAtomFromStream(*m_Stream, available, next_atom)))
					{
						m_Stream->Tell(offset);
						if (next_atom->GetType() == AP4_ATOM_TYPE_MOOF)
						{
							ProcessMoof(dynamic_cast<AP4_ContainerAtom*>(next_atom), offset, dts, false);
							delete next_atom;
							continue;
						}
					}
				}
				delete next_atom;
			}
			break;
		}
		return AP4_SUCCESS;
	}

	delete atom;
	return AP4_FAILURE;
}

AP4_Result AP4_MpcPlayback::SwitchNextMoof()
{
	if (m_Fragments.empty())
	{
		return AP4_FAILURE;
	}

	std::size_t switched = 0;
	for (auto& entry : m_Fragments)
	{
		FragmentsData& data = entry.second;
		if ((data.current_moof + 1) < data.fragments.ItemCount())
		{
			const FragmentRef& fragment = data.fragments[data.current_moof + 1];
			if (AP4_SUCCEEDED(SwitchMoof(entry.first, data.current_moof + 1, fragment.offset, fragment.size, fragment.start_time)))
			{
				++data.current_moof;
				++switched;
			}
		}
	}
	return (switched == m_Fragments.size()) ? AP4_SUCCESS : AP4_FAILURE;
}

AP4_Result AP4_MpcPlayback::SwitchFirstMoof()
{
	if (m_Fragments.empty())
	{
		return AP4_FAILURE;
	}

	std::size_t switched = 0;
	for (auto& entry : m_Fragments)
	{
		FragmentsData& data = entry.second;
		if (data.fragments.ItemCount() != 0)
		{
			const FragmentRef& fragment = data.fragments[0];
			if (AP4_SUCCEEDED(SwitchMoof(entry.first, 0, fragment.offset, fragment.size, fragment.start_time)))
			{
				data.current_moof = 0;
				++switched;
			}
		}
	}
	return (switched == m_Fragments.size()) ? AP4_SUCCESS : AP4_FAILURE;
}

void AP4_MpcPlayback::CreateFragmentFromStdSamples(AP4_Track* track, TrackState& state)
{
	if ((track == nullptr) || (track->GetSampleCount() == 0) || (state.fragments.GetSampleCount() != 0))
	{
		return;
	}

	AP4_Array<AP4_Sample>& samples = state.fragments.GetSampleTable();
	if (AP4_FAILED(samples.SetItemCount(track->GetSampleCount())))
	{
		return;
	}

	AP4_UI64 duration = state.fragments.GetDuration();
	for (AP4_Cardinal i = 0; i < track->GetSampleCount(); ++i)
	{
		AP4_Sample sample;
		if (AP4_SUCCEEDED(track->GetSample(i, sample)))
		{
			samples[i] = sample;
			duration += sample.GetDuration();
		}
	}
	if (duration > state.fragments.GetDuration())
	{
		state.fragments.SetDuration(duration);
	}
}

void AP4_MpcPlayback::CreateIndexFromFragment(AP4_Track* track, TrackState& state)
{
	if ((track == nullptr) || (state.fragments.GetSampleCount() == 0))
	{
		return;
	}

	state.index_entries.Clear();
	for (AP4_Cardinal index = 0; index < state.fragments.GetSampleCount(); ++index)
	{
		AP4_Sample sample;
		if (AP4_SUCCEEDED(state.fragments.GetSample(index, sample)) && sample.IsSync())
		{
			const REFERENCE_TIME rt = static_cast<REFERENCE_TIME>(10000000.0 / track->GetMediaTimeScale() * sample.GetCts());
			if (AP4_FAILED(state.index_entries.Append(AP4_IndexTableEntry(index, static_cast<AP4_SI64>(sample.GetCts()), rt, sample.GetOffset()))))
			{
				return;
			}
		}
	}
}
