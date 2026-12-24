// SPDX-License-Identifier: GPL-2.0-or-later
// 2026-12-19. Portable software texture pack loader test using synthetic pixels.
// Runs on Windows, Linux, and macOS with zero libpng or GLib dependencies.
// Substitute plain allocations for the renderer's aligned allocations.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <direct.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

using u32 = std::uint32_t;
static void *malloc_alignedCacheLine(size_t bytes) { return std::malloc(bytes); }
static void free_aligned(void *ptr) { std::free(ptr); }
#include "../desmume/src/texture_pack.h"

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed at line %d\n", __LINE__); return 1; } } while (0)

static std::string make_temp_dir()
{
#ifdef _WIN32
	wchar_t base[MAX_PATH] = {};
	const DWORD len = GetTempPathW(MAX_PATH, base);
	if (len == 0 || len >= MAX_PATH) return {};
	const DWORD pid = GetCurrentProcessId();
	for (unsigned i = 0; i < 1000; ++i)
	{
		const std::wstring dir = std::wstring(base) + L"soft-texture-" + std::to_wstring(pid) + L"-" + std::to_wstring(i);
		if (!CreateDirectoryW(dir.c_str(), nullptr)) continue;
		char utf8[MAX_PATH * 3] = {};
		if (!WideCharToMultiByte(CP_UTF8, 0, dir.c_str(), -1, utf8, sizeof(utf8), nullptr, nullptr)) return {};
		return utf8;
	}
	return {};
#else
	char tmpl[] = "/tmp/soft-texture-XXXXXX";
	char *dir = mkdtemp(tmpl);
	return dir ? std::string(dir) : std::string();
#endif
}

static bool make_dir(const std::string &path)
{
#ifdef _WIN32
	return _wmkdir(nds_pack::wide(path).c_str()) == 0;
#else
	return mkdir(path.c_str(), 0700) == 0;
#endif
}

static bool remove_dir(const std::string &path)
{
#ifdef _WIN32
	return _wrmdir(nds_pack::wide(path).c_str()) == 0;
#else
	return rmdir(path.c_str()) == 0;
#endif
}

static bool remove_file(const std::string &path)
{
#ifdef _WIN32
	return _wremove(nds_pack::wide(path).c_str()) == 0;
#else
	return std::remove(path.c_str()) == 0;
#endif
}

static bool file_exists(const std::string &path)
{
	std::vector<uint8_t> bytes;
	return nds_pack::read_file_bytes(path, bytes);
}

static bool set_env(const char *name, const char *value)
{
#ifdef _WIN32
	return SetEnvironmentVariableW(nds_pack::wide(name).c_str(), nds_pack::wide(value).c_str()) != 0;
#else
	return setenv(name, value, 1) == 0;
#endif
}

static bool write_bytes(const std::string &path, const void *data, size_t len)
{
#ifdef _WIN32
	FILE *fp = _wfopen(nds_pack::wide(path).c_str(), L"wb");
#else
	FILE *fp = std::fopen(path.c_str(), "wb");
#endif
	if (!fp) return false;
	const size_t wrote = std::fwrite(data, 1, len, fp);
	const int closed = std::fclose(fp);
	return wrote == len && closed == 0;
}

static void write_be32(std::vector<uint8_t> &buf, uint32_t v)
{
	buf.push_back(uint8_t(v >> 24));
	buf.push_back(uint8_t(v >> 16));
	buf.push_back(uint8_t(v >> 8));
	buf.push_back(uint8_t(v));
}

static void append_chunk(std::vector<uint8_t> &buf, const char type[4], const std::vector<uint8_t> &payload)
{
	write_be32(buf, uint32_t(payload.size()));
	buf.insert(buf.end(), type, type + 4);
	buf.insert(buf.end(), payload.begin(), payload.end());
	// Dummy CRC (rpng validates framing/inflate; CRC isn't needed to trigger corrupt zlib).
	write_be32(buf, 0);
}

static std::vector<uint8_t> make_corrupt_idat_png(uint32_t w, uint32_t h)
{
	std::vector<uint8_t> png = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
	std::vector<uint8_t> ihdr;
	write_be32(ihdr, w);
	write_be32(ihdr, h);
	ihdr.push_back(8); // bit depth
	ihdr.push_back(6); // RGBA
	ihdr.push_back(0); // compression
	ihdr.push_back(0); // filter
	ihdr.push_back(0); // interlace
	append_chunk(png, "IHDR", ihdr);
	const std::vector<uint8_t> bad_idat = { 0x78, 0x9c, 0xff, 0xff, 0x00, 0x01, 0xde, 0xad, 0xbe, 0xef };
	append_chunk(png, "IDAT", bad_idat);
	append_chunk(png, "IEND", {});
	return png;
}

int main()
{
	const std::string folder = make_temp_dir();
	CHECK(!folder.empty());
	// "J\u00fcrgen \u30c6" in UTF-8: Windows user names are often not ASCII.
	const std::string source = folder + "/native J\xc3\xbcrgen \xe3\x83\x86";
	const std::string tiles = folder + "/hd J\xc3\xbcrgen \xe3\x83\x86";
	CHECK(make_dir(source) && make_dir(tiles));
	CHECK(set_env("NDS_TEXTURE_DUMP", source.c_str()));
	CHECK(set_env("NDS_TEXTURE_PACK", tiles.c_str()));

	unsigned scale = 0;
	u32 native[64] = {};
	const std::string key = "/8x8-5341e6b2646979a70e57653007a1f310169421ec9bdd9f1a5648f75ade005af1.png";
	const std::string file = tiles + key;

	// 1. All-zero 8x8 texture hashes to the exact 1.1.0 key and captures to NDS_TEXTURE_DUMP.
	CHECK(!nds_pack::lookup(native, 8, 8, scale));
	CHECK(file_exists(source + key));

	// 2. Invalid 1x scale falls back.
	nds_pack::capture(file, native, 8, 8);
	CHECK(!nds_pack::lookup(native, 8, 8, scale));
	CHECK(nds_pack::resident == 0 && remove_file(file));

	// 3. Truncated/malformed file falls back safely.
	CHECK(write_bytes(file, "invalid", 7));
	CHECK(!nds_pack::lookup(native, 8, 8, scale));
	CHECK(nds_pack::resident == 0 && remove_file(file));

	// 4. Valid PNG framing with corrupt zlib IDAT payload falls back safely without double-free.
	const std::vector<uint8_t> corrupt = make_corrupt_idat_png(16, 16);
	CHECK(write_bytes(file, corrupt.data(), corrupt.size()));
	CHECK(!nds_pack::lookup(native, 8, 8, scale));
	CHECK(nds_pack::resident == 0 && remove_file(file));

	// 5. Valid 2x (16x16) asymmetric RGBA pixels roundtrip bit-for-bit identically.
	u32 expected[256];
	const u32 palette[4] = { 0x78563412u, 0xFF112233u, 0x00AABBCCu, 0x80F0E0D0u };
	for (size_t i = 0; i < 256; ++i)
		expected[i] = palette[i % 4];
	nds_pack::capture(file, expected, 16, 16);

	// 6. capture() must NOT overwrite an existing valid file.
	nds_pack::capture(file, native, 8, 8);

	// 7. Exhausted 256 MiB budget falls back without changing resident.
	nds_pack::resident = nds_pack::budget;
	CHECK(!nds_pack::lookup(native, 8, 8, scale));
	CHECK(nds_pack::resident == nds_pack::budget);

	nds_pack::resident = 0;
	auto *actual = nds_pack::lookup(native, 8, 8, scale);
	CHECK(actual && scale == 2 && nds_pack::resident == sizeof(expected));
	CHECK(std::memcmp(actual, expected, sizeof(expected)) == 0);
	CHECK(nds_pack::stats().loaded == 1 && nds_pack::stats().residentBytes == sizeof(expected));
	nds_pack::released(sizeof(expected));
	free_aligned(actual);
	CHECK(nds_pack::stats().loaded == 0 && nds_pack::stats().residentBytes == 0);

	// GUI requests are validated on submission and switch atomically at a frame boundary.
	const nds_pack::Settings original = nds_pack::settings();
	CHECK(original.packEnabled && original.dumpEnabled && original.packPath == tiles && original.dumpPath == source);
	CHECK(nds_pack::stats().captured == 3);
	std::string error;
	CHECK(!nds_pack::apply({true, false, "relative", ""}, error) && !error.empty());
	CHECK(!nds_pack::apply({false, true, "", file}, error));
	CHECK(!nds_pack::apply({true, true, tiles, tiles + "/."}, error));
	CHECK(!nds_pack::stats().pending && !nds_pack::activatePending());
	CHECK(nds_pack::apply({false, false, tiles, source}, error) && error.empty());
	CHECK(!nds_pack::settings().packEnabled && nds_pack::stats().pending && nds_pack::pack());
	CHECK(nds_pack::activatePending() && !nds_pack::pack() && !nds_pack::dump());
	CHECK(!nds_pack::stats().pending && !nds_pack::stats().captured);
	CHECK(!nds_pack::lookup(native, 8, 8, scale));
	CHECK(nds_pack::apply({false, true, "", source}, error));
	CHECK(nds_pack::apply(original, error) && nds_pack::activatePending());
	CHECK(nds_pack::pack() && nds_pack::dump());
	CHECK(nds_pack::apply(original, error) && nds_pack::activatePending());
	CHECK(!nds_pack::activatePending());

	CHECK(remove_file(file) && remove_file(source + key));
	CHECK(remove_dir(tiles) && remove_dir(source) && remove_dir(folder));
	std::puts("Texture pack test passed");
	return 0;
}
