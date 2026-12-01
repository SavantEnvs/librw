// Fuzz the DFF (clump) reader: rw::Clump::streamRead over an RW chunk stream, as a model viewer
// loads a .dff. Reaches frame lists, geometry + material lists (src/geometry.cpp), bin mesh /
// native data, skin, HAnim, MatFX, user data, lights and cameras.
#include "rwfuzz_common.h"

using namespace rw;

extern "C" int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	rwfuzz_init();
	RwFuzzBuf buf(data, size);
	TexDictionary *txd = TexDictionary::create();
	TexDictionary::setCurrent(txd);

	StreamMemory s;
	s.open(buf.p, (uint32)size);
	if(findChunk(&s, ID_CLUMP, nil, nil)){
		Clump *c = Clump::streamRead(&s);
		if(c)
			c->destroy();
	}
	s.close();

	TexDictionary::setCurrent(nil);
	txd->destroy();
	return 0;
}
