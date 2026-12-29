#pragma once

#include "Ap4SampleEntry.h"

class AP4_TextSampleEntry : public AP4_SampleEntry
{
public:
	explicit AP4_TextSampleEntry(AP4_Size size, AP4_ByteStream& stream, AP4_AtomFactory& atom_factory);

	AP4_Result WriteFields(AP4_ByteStream& stream) override;

protected:
	AP4_Size GetFieldsSize() override;
	AP4_Result ReadFields(AP4_ByteStream& stream) override;
};

class AP4_Tx3gSampleEntry : public AP4_SampleEntry
{
public:
	struct AP4_Tx3gDescription
	{
		AP4_UI32 DisplayFlags;
		AP4_UI08 HorizontalJustification;
		AP4_UI08 VerticalJustification;
		AP4_UI32 BackgroundColor;
		struct
		{
			AP4_UI16 Top;
			AP4_UI16 Left;
			AP4_UI16 Bottom;
			AP4_UI16 Right;
		} TextBox;
		struct
		{
			AP4_UI16 StartChar;
			AP4_UI16 EndChar;
			struct
			{
				AP4_UI16 Id;
				AP4_UI08 Face;
				AP4_UI08 Size;
				AP4_UI32 Color;
			} Font;
		} Style;
	};

	explicit AP4_Tx3gSampleEntry(AP4_Size size, AP4_ByteStream& stream, AP4_AtomFactory& atom_factory);

	[[nodiscard]] const AP4_Tx3gDescription& GetDescription() const
	{
		return m_Description;
	}

	AP4_Result WriteFields(AP4_ByteStream& stream) override;

protected:
	AP4_Size GetFieldsSize() override;
	AP4_Result ReadFields(AP4_ByteStream& stream) override;

private:
	AP4_Tx3gDescription m_Description{};
};
