// SPDX-License-Identifier: GPL-2.0-or-later
// Optional software-renderer texture packs, 2026-12-19.
// Portable implementation using DeSmuME's bundled libretro-common (rpng, rhash,
// file_path, retro_stat) and zlib — no libpng or GLib dependency required.
// Include only from rasterize.cpp. Load and release run on the texture
// preparation path or during cache eviction, never inside a pixel worker.
#pragma once

#include "texture_pack_settings.h"
#include <atomic>
#include <mutex>
#include <cerrno>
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
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include <file/file_path.h>
#include <formats/image.h>
#include <formats/rpng.h>
#include <retro_stat.h>
extern "C" void sha256_hash(char *out, const uint8_t *in, size_t size);

namespace nds_pack {
static const size_t budget = 256u * 1024u * 1024u;
static const size_t max_png_file_bytes = 64u * 1024u * 1024u;
static std::atomic<size_t> resident{0}, loaded{0}, captured{0};

static inline u32 swap_rb(u32 p)
{
	return (p & 0xFF00FF00u) | ((p & 0x00FF0000u) >> 16) | ((p & 0x000000FFu) << 16);
}

static inline uint32_t read_be32(const uint8_t *p)
{
	return (uint32_t(p[0]) << 24) |
	       (uint32_t(p[1]) << 16) |
	       (uint32_t(p[2]) << 8) |
	       uint32_t(p[3]);
}

#ifdef _WIN32
static std::wstring wide(const std::string &text)
{
	const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), -1, nullptr, 0);
	if (!length) return {};
	std::wstring result(length, L'\0');
	MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), -1, &result[0], length);
	result.pop_back();
	return result;
}

static std::string environment(const char *variable)
{
	// getenv() returns the ANSI code page, but every path here is UTF-8.
	const std::wstring name = wide(variable);
	const DWORD size = GetEnvironmentVariableW(name.c_str(), nullptr, 0);
	if (size < 2) return {};
	std::wstring value(size, L'\0');
	value.resize(GetEnvironmentVariableW(name.c_str(), &value[0], size));
	const int length = WideCharToMultiByte(CP_UTF8, 0, value.data(), int(value.size()), nullptr, 0, nullptr, nullptr);
	std::string result(length, '\0');
	if (length) WideCharToMultiByte(CP_UTF8, 0, value.data(), int(value.size()), &result[0], length, nullptr, nullptr);
	return result;
}

typedef BY_HANDLE_FILE_INFORMATION DirectoryId;
static bool identify(const std::string &path, DirectoryId &id)
{
	const std::wstring name = wide(path);
	if (name.size() < 3 || !(name.compare(0, 2, L"\\\\") == 0 ||
	    (name[1] == L':' && (name[2] == L'\\' || name[2] == L'/')))) return false;
	HANDLE h = CreateFileW(name.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
		nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
	if (h == INVALID_HANDLE_VALUE) return false;
	const bool ok = GetFileInformationByHandle(h, &id) && (id.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
	CloseHandle(h);
	return ok;
}

static bool same(const DirectoryId &a, const DirectoryId &b)
{
	return a.dwVolumeSerialNumber == b.dwVolumeSerialNumber &&
		a.nFileIndexHigh == b.nFileIndexHigh && a.nFileIndexLow == b.nFileIndexLow;
}
#else
static std::string environment(const char *variable)
{
	const char *value = std::getenv(variable);
	return value ? value : "";
}

typedef struct stat DirectoryId;
static bool identify(const std::string &path, DirectoryId &id)
{
	return !path.empty() && path[0] == '/' && stat(path.c_str(), &id) == 0 && S_ISDIR(id.st_mode);
}

static bool same(const DirectoryId &a, const DirectoryId &b)
{
	return a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}
#endif

static Settings fromEnvironment()
{
	Settings s = {};
	s.packPath = environment("NDS_TEXTURE_PACK");
	s.dumpPath = environment("NDS_TEXTURE_DUMP");
	DirectoryId a, b;
	s.packEnabled = identify(s.packPath, a);
	s.dumpEnabled = identify(s.dumpPath, b);
	if (s.packEnabled && s.dumpEnabled && same(a, b)) s.dumpEnabled = false;
	if (!s.packEnabled && !s.packPath.empty())
		std::fprintf(stderr, "[texture-pack] NDS_TEXTURE_PACK requires an existing absolute directory\n");
	if (!s.dumpEnabled && !s.dumpPath.empty())
		std::fprintf(stderr, "[texture-pack] NDS_TEXTURE_DUMP requires a separate existing absolute directory\n");
	return s;
}

struct Session
{
	Settings active = fromEnvironment(); // Owned by the renderer only.
	Settings requested = active;
	std::mutex mutex;
	std::atomic<bool> pending{false};
};

static Session &session()
{
	static Session instance;
	return instance;
}

Settings settings()
{
	Session &s = session();
	std::lock_guard<std::mutex> guard(s.mutex);
	return s.requested;
}

Stats stats()
{
	return {loaded.load(), resident.load(), captured.load(), session().pending.load()};
}

bool apply(const Settings &request, std::string &error)
{
	error.clear();
	DirectoryId a, b;
	if (request.packEnabled && !identify(request.packPath, a))
		error = "Choose an existing pack folder using an absolute path.";
	else if (request.dumpEnabled && !identify(request.dumpPath, b))
		error = "Choose an existing capture folder using an absolute path.";
	else if (request.packEnabled && request.dumpEnabled && same(a, b))
		error = "Choose separate folders for replacements and captures.";
	if (!error.empty()) return false;
	Session &s = session();
	std::lock_guard<std::mutex> guard(s.mutex);
	s.requested = request;
	s.pending = true;
	return true;
}

// Called after the previous frame's workers finish, before the next texture lookup.
static bool activatePending()
{
	Session &s = session();
	if (!s.pending) return false;
	std::lock_guard<std::mutex> guard(s.mutex);
	s.active = s.requested;
	captured = 0;
	s.pending = false;
	return true;
}

static const char *pack()
{
	const Settings &s = session().active;
	return s.packEnabled ? s.packPath.c_str() : nullptr;
}

static const char *dump()
{
	const Settings &s = session().active;
	return s.dumpEnabled ? s.dumpPath.c_str() : nullptr;
}

static void released(size_t bytes)
{
	resident -= bytes;
	--loaded;
}

static bool reserve_exclusive(const std::string &path, bool &already_exists)
{
	already_exists = false;
#ifdef _WIN32
	HANDLE h = CreateFileW(wide(path).c_str(), GENERIC_WRITE, 0, nullptr,
		CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (h == INVALID_HANDLE_VALUE)
	{
		if (GetLastError() == ERROR_FILE_EXISTS) already_exists = true;
		return false;
	}
	CloseHandle(h);
	return true;
#else
	const int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
	if (fd < 0)
	{
		if (errno == EEXIST) already_exists = true;
		return false;
	}
	close(fd);
	return true;
#endif
}

static bool validate_png_buffer(const uint8_t *buf, size_t len, unsigned &img_w, unsigned &img_h)
{
	static const uint8_t signature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
	if (len < 8 + 12 + 13 + 12) return false;
	if (std::memcmp(buf, signature, sizeof(signature)) != 0) return false;

	size_t offset = 8;
	bool has_ihdr = false;
	bool has_idat = false;
	bool has_iend = false;

	while (offset + 12 <= len)
	{
		const uint32_t chunk_len = read_be32(buf + offset);
		const uint8_t *type = buf + offset + 4;
		if (chunk_len > len - offset - 12) return false;

		if (!has_ihdr)
		{
			if (std::memcmp(type, "IHDR", 4) != 0 || chunk_len != 13)
				return false;
			img_w = read_be32(buf + offset + 8);
			img_h = read_be32(buf + offset + 12);
			if (img_w == 0 || img_h == 0) return false;
			has_ihdr = true;
		}
		else if (std::memcmp(type, "IDAT", 4) == 0)
		{
			has_idat = true;
		}
		else if (std::memcmp(type, "IEND", 4) == 0)
		{
			if (chunk_len != 0) return false;
			has_iend = true;
			break;
		}

		offset += 12u + chunk_len;
	}

	return has_ihdr && has_idat && has_iend;
}

static void capture(const std::string &path, const u32 *rgba, unsigned w, unsigned h)
{
	// Native captures belong in a private folder. Never replace a file.
	bool already_exists = false;
	if (!reserve_exclusive(path, already_exists))
	{
		if (!already_exists)
			std::fprintf(stderr, "[texture-pack] cannot create %s\n", path.c_str());
		return;
	}

	const size_t count = size_t(w) * h;
	std::vector<uint32_t> argb(count);
	for (size_t i = 0; i < count; ++i)
		argb[i] = swap_rb(rgba[i]);

	if (!rpng_save_image_argb(path.c_str(), argb.data(), w, h, w * 4))
	{
#ifdef _WIN32
		_wremove(wide(path).c_str());
#else
		std::remove(path.c_str());
#endif
		std::fprintf(stderr, "[texture-pack] cannot write %s\n", path.c_str());
	}
	else ++captured;
}

static bool read_file_bytes(const std::string &path, std::vector<uint8_t> &out)
{
#ifdef _WIN32
	FILE *fp = _wfopen(wide(path).c_str(), L"rb");
#else
	FILE *fp = std::fopen(path.c_str(), "rb");
#endif
	if (!fp) return false;

	if (std::fseek(fp, 0, SEEK_END) != 0)
	{
		std::fclose(fp);
		return false;
	}
	const long sz = std::ftell(fp);
	if (sz <= 0 || static_cast<size_t>(sz) > max_png_file_bytes || std::fseek(fp, 0, SEEK_SET) != 0)
	{
		std::fclose(fp);
		return false;
	}

	out.resize(static_cast<size_t>(sz));
	const size_t got = std::fread(out.data(), 1, out.size(), fp);
	std::fclose(fp);
	return got == out.size();
}

static u32 *lookup(const u32 *rgba, unsigned w, unsigned h, unsigned &scale)
{
	if (!w || !h) return nullptr;
	char hex[65] = {};
	sha256_hash(hex, reinterpret_cast<const uint8_t *>(rgba), size_t(w) * h * 4);
	const std::string id = std::to_string(w) + "x" + std::to_string(h) + "-" + hex + ".png";

	if (dump()) capture(std::string(dump()) + "/" + id, rgba, w, h);
	if (!pack()) return nullptr;
	const std::string path = std::string(pack()) + "/" + id;
#ifdef _WIN32
	const DWORD attributes = GetFileAttributesW(wide(path).c_str());
	if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY)) return nullptr;
#else
	if (!path_file_exists(path.c_str()) || path_is_directory(path.c_str())) return nullptr;
#endif

	auto skip = [&](const char *why) -> u32 * {
		std::fprintf(stderr, "[texture-pack] skipping %s (%s)\n", id.c_str(), why);
		return nullptr;
	};

	std::vector<uint8_t> file_buf;
	if (!read_file_bytes(path, file_buf)) return skip("cannot read file");

	unsigned img_w = 0, img_h = 0;
	if (!validate_png_buffer(file_buf.data(), file_buf.size(), img_w, img_h))
		return skip("malformed PNG");

	const unsigned k = img_w / w;
	if ((k != 2 && k != 4 && k != 8 && k != 16 && k != 32) ||
	    img_w != w * k || img_h != h * k ||
	    img_w > 4096 || img_h > 4096)
		return skip("invalid dimensions");

	const size_t pixels = size_t(img_w) * img_h;
	const size_t bytes = pixels * sizeof(u32);
	if (bytes > budget - resident) return skip("256 MiB replacement budget");

	rpng_t *rpng = rpng_alloc();
	if (!rpng) return skip("decoder allocation failed");

	uint32_t *decoded = nullptr;
	unsigned dec_w = 0, dec_h = 0;
	int retval = IMAGE_PROCESS_ERROR;
	bool ok = false;

	if (rpng_set_buf_ptr(rpng, file_buf.data()) && rpng_start(rpng))
	{
		while (rpng_iterate_image(rpng)) {}
		if (rpng_is_valid(rpng))
		{
			do
			{
				retval = rpng_process_image(rpng,
					reinterpret_cast<void **>(&decoded), file_buf.size(), &dec_w, &dec_h);
			} while (retval == IMAGE_PROCESS_NEXT);

			ok = (retval != IMAGE_PROCESS_ERROR &&
			      retval != IMAGE_PROCESS_ERROR_END &&
			      decoded != nullptr &&
			      dec_w == img_w && dec_h == img_h);
		}
	}

	rpng_free(rpng);
	if (!ok)
	{
		std::free(decoded);
		return skip("PNG decode failed");
	}

	u32 *result = static_cast<u32 *>(malloc_alignedCacheLine(bytes));
	if (!result)
	{
		std::free(decoded);
		return skip("allocation failed");
	}

	for (size_t i = 0; i < pixels; ++i)
		result[i] = swap_rb(decoded[i]);
	std::free(decoded);

	resident += bytes;
	++loaded;
	scale = k;
	std::fprintf(stderr, "[texture-pack] loaded %s at %ux\n", id.c_str(), k);
	return result;
}
} // namespace nds_pack
