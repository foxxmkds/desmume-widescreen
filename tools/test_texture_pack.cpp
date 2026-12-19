// SPDX-License-Identifier: GPL-2.0-or-later
// 2026-12-19. Exercise the software texture loader with synthetic pixels.
// Substitute plain allocations for the renderer's aligned allocations.
#include <cstdint>
#include <cstdlib>
#include <cstring>
using u32 = std::uint32_t;
static void *malloc_alignedCacheLine(size_t bytes) { return std::malloc(bytes); }
static void free_aligned(void *ptr) { std::free(ptr); }
#include "../desmume/src/texture_pack.h"

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed at line %d\n", __LINE__); return 1; } } while (0)

int main()
{
	gchar *base = g_dir_make_tmp("soft-texture-XXXXXX", nullptr);
	CHECK(base);
	std::string folder(base);
	g_free(base);
	const std::string source = folder + "/native", tiles = folder + "/hd";
	CHECK(g_mkdir(source.c_str(), 0700) == 0 && g_mkdir(tiles.c_str(), 0700) == 0);
	CHECK(g_setenv("NDS_TEXTURE_DUMP", source.c_str(), TRUE));
	CHECK(g_setenv("NDS_TEXTURE_PACK", tiles.c_str(), TRUE));

	unsigned scale = 0;
	u32 native[64] = {};
	const std::string key = "/8x8-5341e6b2646979a70e57653007a1f310169421ec9bdd9f1a5648f75ade005af1.png";
	const std::string file = tiles + key;
	CHECK(!nds_pack::lookup(native, 8, 8, scale));
	CHECK(g_file_test((source + key).c_str(), G_FILE_TEST_IS_REGULAR));

	// An invalid size and a broken image both fall back.
	nds_pack::capture(file, native, 8, 8);
	CHECK(!nds_pack::lookup(native, 8, 8, scale));
	CHECK(g_file_set_contents(file.c_str(), "invalid", 7, nullptr));
	CHECK(!nds_pack::lookup(native, 8, 8, scale));
	CHECK(nds_pack::resident == 0 && g_unlink(file.c_str()) == 0);

	u32 expected[256];
	std::memset(expected, 0xff, sizeof(expected));
	nds_pack::capture(file, expected, 16, 16);
	nds_pack::capture(file, native, 8, 8); // Must not overwrite the valid file.
	nds_pack::resident = nds_pack::budget;
	CHECK(!nds_pack::lookup(native, 8, 8, scale));
	nds_pack::resident = 0;
	auto *actual = nds_pack::lookup(native, 8, 8, scale);
	CHECK(actual && scale == 2 && nds_pack::resident == sizeof(expected));
	CHECK(std::memcmp(actual, expected, sizeof(expected)) == 0);
	free_aligned(actual);
	CHECK(g_unlink(file.c_str()) == 0 && g_unlink((source + key).c_str()) == 0);
	CHECK(g_rmdir(tiles.c_str()) == 0 && g_rmdir(source.c_str()) == 0);
	CHECK(g_rmdir(folder.c_str()) == 0);
	std::puts("Texture pack test passed");
	return 0;
}
