// Fuzz the animation readers the way upstream's tools/ska2anm does: an .anm chunk stream goes to
// rw::Animation::streamRead, anything else to the legacy .ska reader Animation::streamReadLegacy.
// A parsed animation is written back out (to memory) in the other format, like ska2anm.
//
// Throughput workaround, NOT a library precondition: neither reader bounds numFrames by the data
// actually present, so almost every mutated input asks for a multi-GB keyframe array and then
// loops ~2^31/36 times reading past the end; each exec takes seconds and Mayhem's 5-iteration
// sanity check fails. The harness therefore skips inputs whose frame count cannot fit in the
// input, the check a loader that knows the file size does. Nothing else is filtered: an unknown
// interpolator type id still reaches Animation::streamRead (which dereferences the unchecked
// AnimInterpolatorInfo::find result), and the keyframe parsing, prev links and write-back stay
// fully reachable.
#include "rwfuzz_common.h"
#include <vector>

using namespace rw;

extern "C" int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	rwfuzz_init();
	RwFuzzBuf buf(data, size);
	StreamMemory s;
	s.open(buf.p, (uint32)size);
	uint32 firstword = s.readU32();
	s.seek(0, 0);
	Animation *anim = nil;
	if(firstword == ID_ANIMANIMATION){
		uint32 length = 0;
		if(findChunk(&s, ID_ANIMANIMATION, &length, nil)){
			uint32 pos = s.tell();
			if(length > size - pos) length = size - pos;
			s.readI32();	// version, checked by streamRead
			s.readI32();	// interpolator type id, deliberately not checked
			int32 numFrames = s.readI32();
			s.seek(pos, 0);
			// throughput workaround (see top): every keyframe stream stores >= 4 bytes per frame
			if(numFrames >= 0 && length >= 20 &&
			   (uint64)numFrames*4 <= length - 20)
				anim = Animation::streamRead(&s);
		}
	}else{
		// throughput workaround (see top). legacy .ska: 12-byte header, then 36 bytes (quat, trans, time, prev) per frame
		int32 numFrames = (int32)firstword;
		if(size >= 12 && numFrames >= 0 && (uint64)numFrames*36 <= size - 12)
			anim = Animation::streamReadLegacy(&s);
	}
	s.close();
	if(anim == nil)
		return 0;

	StreamMemory out;
	std::vector<uint8> obuf(1 << 16);
	out.open(obuf.data(), 0, (uint32)obuf.size());
	if(firstword == ID_ANIMANIMATION)
		anim->streamWriteLegacy(&out);
	else
		anim->streamWrite(&out);
	out.close();
	anim->destroy();
	return 0;
}
