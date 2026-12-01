// Fuzz the UV animation dictionary reader: rw::UVAnimDictionary::streamRead (UV keyframes and
// the per-animation custom data).
#include "rwfuzz_common.h"

using namespace rw;

extern "C" int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	rwfuzz_init();
	RwFuzzBuf buf(data, size);
	StreamMemory s;
	s.open(buf.p, (uint32)size);
	if(findChunk(&s, ID_UVANIMDICT, nil, nil)){
		UVAnimDictionary *dict = UVAnimDictionary::streamRead(&s);
		if(dict){
			if(currentUVAnimDictionary == dict)
				currentUVAnimDictionary = nil;
			dict->destroy();
		}
	}
	s.close();
	return 0;
}
