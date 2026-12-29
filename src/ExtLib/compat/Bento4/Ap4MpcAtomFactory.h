#pragma once

#include "Ap4AtomFactory.h"

class AP4_MpcAtomFactory : public AP4_DefaultAtomFactory
{
public:
	AP4_Result CreateAtomFromStream(AP4_ByteStream& stream,
		AP4_UI32 type,
		AP4_UI32 size_32,
		AP4_UI64 size_64,
		AP4_Atom*& atom) override;
};
