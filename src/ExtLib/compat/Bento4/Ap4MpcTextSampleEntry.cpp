#include "Ap4MpcTextSampleEntry.h"

#include "Ap4Atom.h"
#include "Ap4Utils.h"

AP4_TextSampleEntry::AP4_TextSampleEntry(const AP4_Size size, AP4_ByteStream& stream, AP4_AtomFactory& atom_factory)
	: AP4_SampleEntry(AP4_ATOM_TYPE('t', 'e', 'x', 't'), size)
{
	Read(stream, atom_factory);
}

AP4_Size AP4_TextSampleEntry::GetFieldsSize()
{
	return AP4_SampleEntry::GetFieldsSize() + 34;
}

AP4_Result AP4_TextSampleEntry::ReadFields(AP4_ByteStream& stream)
{
	const AP4_Result result = AP4_SampleEntry::ReadFields(stream);
	if (AP4_FAILED(result))
	{
		return result;
	}

	AP4_UI08 fields[34]{};
	return stream.Read(fields, 34);
}

AP4_Result AP4_TextSampleEntry::WriteFields(AP4_ByteStream& stream)
{
	return AP4_SampleEntry::WriteFields(stream);
}

AP4_Tx3gSampleEntry::AP4_Tx3gSampleEntry(const AP4_Size size, AP4_ByteStream& stream, AP4_AtomFactory& atom_factory)
	: AP4_SampleEntry(AP4_ATOM_TYPE('t', 'x', '3', 'g'), size)
{
	Read(stream, atom_factory);
}

AP4_Size AP4_Tx3gSampleEntry::GetFieldsSize()
{
	return AP4_SampleEntry::GetFieldsSize() + 30;
}

AP4_Result AP4_Tx3gSampleEntry::ReadFields(AP4_ByteStream& stream)
{
	const AP4_Result result = AP4_SampleEntry::ReadFields(stream);
	if (AP4_FAILED(result))
	{
		return result;
	}

	stream.ReadUI32(m_Description.DisplayFlags);
	stream.ReadUI08(m_Description.HorizontalJustification);
	stream.ReadUI08(m_Description.VerticalJustification);
	AP4_UI08 background[4]{};
	stream.Read(background, 4);
	m_Description.BackgroundColor = (static_cast<AP4_UI32>(background[0]) << 24)
		| (static_cast<AP4_UI32>(background[1]) << 16)
		| (static_cast<AP4_UI32>(background[2]) << 8)
		| static_cast<AP4_UI32>(background[3]);
	stream.ReadUI16(m_Description.TextBox.Top);
	stream.ReadUI16(m_Description.TextBox.Left);
	stream.ReadUI16(m_Description.TextBox.Bottom);
	stream.ReadUI16(m_Description.TextBox.Right);
	stream.ReadUI16(m_Description.Style.StartChar);
	stream.ReadUI16(m_Description.Style.EndChar);
	stream.ReadUI16(m_Description.Style.Font.Id);
	stream.ReadUI08(m_Description.Style.Font.Face);
	stream.ReadUI08(m_Description.Style.Font.Size);
	AP4_UI08 color[4]{};
	stream.Read(color, 4);
	m_Description.Style.Font.Color = (static_cast<AP4_UI32>(color[0]) << 24)
		| (static_cast<AP4_UI32>(color[1]) << 16)
		| (static_cast<AP4_UI32>(color[2]) << 8)
		| static_cast<AP4_UI32>(color[3]);
	return AP4_SUCCESS;
}

AP4_Result AP4_Tx3gSampleEntry::WriteFields(AP4_ByteStream& stream)
{
	return AP4_SampleEntry::WriteFields(stream);
}
