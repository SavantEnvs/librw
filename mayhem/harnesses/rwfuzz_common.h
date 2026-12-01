// Shared one-time engine setup for the librw fuzz harnesses (headless NULL platform).
// The engine is process-global; it is initialised once and only read afterwards. Per-input state
// (the current texture dictionary that texture lookups add to) is created and torn down per input.
#pragma once
#include <rw.h>
#include <stdlib.h>
#include <string.h>

static bool rwfuzz_started = false;

static void
rwfuzz_init(void)
{
	if(rwfuzz_started)
		return;
	rw::Engine::init();
	rw::registerMeshPlugin();
	rw::registerNativeDataPlugin();
	rw::registerAtomicRightsPlugin();
	rw::registerMaterialRightsPlugin();
	rw::registerSkinPlugin();
	rw::registerUserDataPlugin();
	rw::registerHAnimPlugin();
	rw::registerMatFXPlugin();
	rw::registerUVAnimPlugin();
	rw::Engine::open(nil);
	rw::Engine::start();
	// Texture names inside a DFF must not make the parser open arbitrary files from the
	// filesystem: create dummy textures instead (upstream's own switch).
	rw::Texture::setLoadTextures(0);
	rw::Texture::setCreateDummies(1);
	rwfuzz_started = true;
}

// Copy the input into an rw-owned buffer: StreamMemory takes a non-const pointer.
struct RwFuzzBuf {
	rw::uint8 *p;
	RwFuzzBuf(const uint8_t *data, size_t size) {
		p = (rw::uint8*)::malloc(size ? size : 1);
		if(size) memcpy(p, data, size);
	}
	~RwFuzzBuf() { ::free(p); }
};
