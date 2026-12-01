// Fuzz librw's own TGA decoder, rw::readTGA. Its public API takes a file name (the file is
// read through the engine's file functions), so the input is written to a private temp file in
// $TMPDIR first. The decoded image is then unpalettized and converted, like Texture::read does.
#include "rwfuzz_common.h"
#include <stdio.h>
#include <unistd.h>

using namespace rw;

static char path[4096];

extern "C" int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	rwfuzz_init();
	if(path[0] == '\0'){
		const char *tmp = getenv("TMPDIR");
		if(tmp == nil || *tmp == '\0')
			tmp = "/tmp";
		snprintf(path, sizeof(path), "%s/rwfuzz_tga_XXXXXX", tmp);
		int fd = mkstemp(path);
		if(fd < 0)
			abort();
		close(fd);
	}
	FILE *f = fopen(path, "wb");
	if(f == nil)
		abort();
	if(size && fwrite(data, 1, size, f) != size)
		abort();
	fclose(f);

	Image *img = readTGA(path);
	if(img){
		img->unpalettize();
		img->removeMask();
		img->destroy();
	}
	return 0;
}
