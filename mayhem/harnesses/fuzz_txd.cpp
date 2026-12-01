// Fuzz the TXD (texture dictionary) reader: rw::TexDictionary::streamRead, which dispatches each
// native texture to the PS2/D3D8/D3D9/Xbox/GL3 native raster readers.
#include "rwfuzz_common.h"

using namespace rw;

extern "C" int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	rwfuzz_init();
	RwFuzzBuf buf(data, size);
	StreamMemory s;
	s.open(buf.p, (uint32)size);
	if(findChunk(&s, ID_TEXDICTIONARY, nil, nil)){
		TexDictionary *txd = TexDictionary::streamRead(&s);
		if(txd){
			if(TexDictionary::getCurrent() == txd)
				TexDictionary::setCurrent(nil);
			txd->destroy();
		}
	}
	s.close();
	return 0;
}
