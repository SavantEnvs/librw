// Functional oracle for mayhem/test.sh: parse a file with librw and print what was decoded.
//   rwinfo dff <file>   clump: atomics, frames, per-geometry vertex/triangle/material counts,
//                       material colours and texture names, bounding sphere
//   rwinfo tga <file>   image: size, depth, and a checksum of the unpalettized pixels
//   rwinfo bmp <file>   same, through the BMP decoder
// The output is diffed against golden files in mayhem/test/golden.
#include <rw.h>
#include <stdio.h>
#include <string.h>

using namespace rw;

static int
dumpClump(const char *path)
{
	StreamFile s;
	if(!s.open(path, "rb")){ printf("open failed\n"); return 1; }
	if(!findChunk(&s, ID_CLUMP, nil, nil)){ printf("no clump\n"); return 1; }
	Clump *c = Clump::streamRead(&s);
	s.close();
	if(c == nil){ printf("read failed\n"); return 1; }
	printf("atomics %d lights %d cameras %d\n", c->countAtomics(), c->countLights(), c->countCameras());
	int ai = 0;
	FORLIST(lnk, c->atomics){
		Atomic *a = Atomic::fromClump(lnk);
		Geometry *g = a->geometry;
		printf("atomic %d: verts %d tris %d morphs %d texsets %d flags %x materials %d\n", ai++,
		       g->numVertices, g->numTriangles, g->numMorphTargets, g->numTexCoordSets,
		       g->flags, g->matList.numMaterials);
		Sphere *bs = &g->morphTargets[0].boundingSphere;
		printf("  sphere %.3f %.3f %.3f r %.3f\n", bs->center.x, bs->center.y, bs->center.z, bs->radius);
		uint32 vsum = 0;
		for(int i = 0; i < g->numTriangles; i++)
			vsum = vsum*31 + g->triangles[i].v[0] + g->triangles[i].v[1]*7 + g->triangles[i].v[2]*13 + g->triangles[i].matId;
		printf("  trisum %08x\n", vsum);
		for(int i = 0; i < g->matList.numMaterials; i++){
			Material *m = g->matList.materials[i];
			printf("  mat %d: rgba %d %d %d %d tex %s\n", i, m->color.red, m->color.green,
			       m->color.blue, m->color.alpha, m->texture ? m->texture->name : "-");
		}
	}
	c->destroy();
	return 0;
}

static int
dumpImage(Image *img)
{
	if(img == nil){ printf("read failed\n"); return 1; }
	printf("image %dx%d depth %d\n", img->width, img->height, img->depth);
	img->unpalettize();
	uint32 h = 2166136261u;
	for(int y = 0; y < img->height; y++){
		uint8 *row = img->pixels + y*img->stride;
		for(int x = 0; x < img->width*img->bpp; x++)
			h = (h ^ row[x]) * 16777619u;
	}
	printf("unpalettized depth %d bpp %d hash %08x\n", img->depth, img->bpp, h);
	img->destroy();
	return 0;
}

int
main(int argc, char *argv[])
{
	if(argc != 3){ fprintf(stderr, "usage: rwinfo dff|tga|bmp file\n"); return 2; }
	Engine::init();
	registerMeshPlugin();
	registerNativeDataPlugin();
	registerAtomicRightsPlugin();
	registerMaterialRightsPlugin();
	registerSkinPlugin();
	registerUserDataPlugin();
	registerHAnimPlugin();
	registerMatFXPlugin();
	registerUVAnimPlugin();
	Engine::open(nil);
	Engine::start();
	Texture::setLoadTextures(0);
	Texture::setCreateDummies(1);
	if(strcmp(argv[1], "dff") == 0) return dumpClump(argv[2]);
	if(strcmp(argv[1], "tga") == 0) return dumpImage(readTGA(argv[2]));
	if(strcmp(argv[1], "bmp") == 0) return dumpImage(readBMP(argv[2]));
	return 2;
}
