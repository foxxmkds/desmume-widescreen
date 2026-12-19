// SPDX-License-Identifier: GPL-2.0-or-later
// Optional software-renderer texture packs, 2026-12-19.
// Include only from rasterize.cpp. Load and release run on the texture
// preparation path or during cache eviction, never inside a pixel worker.
#pragma once

#include <glib.h>
#include <glib/gstdio.h>
#include <png.h>
#include <cerrno>
#include <cstdio>
#include <string>
#include <fcntl.h>
#include <unistd.h>

namespace nds_pack {
static const size_t budget = 256u * 1024u * 1024u;
static size_t resident = 0;

static std::string directory(const char *variable)
{
	const char *path = g_getenv(variable);
	if (!path || !*path) return {};
	if (g_path_is_absolute(path) && g_file_test(path, G_FILE_TEST_IS_DIR))
		return path;
	std::fprintf(stderr, "[texture-pack] %s requires an existing absolute directory\n", variable);
	return {};
}

static const char *pack()
{
	static const std::string path = directory("NDS_TEXTURE_PACK");
	return path.empty() ? nullptr : path.c_str();
}

static const char *dump()
{
	static const std::string path = directory("NDS_TEXTURE_DUMP");
	return path.empty() ? nullptr : path.c_str();
}

static void capture(const std::string &path, const u32 *rgba, unsigned w, unsigned h)
{
	// Native captures belong in a private folder. Never replace a file.
	const int fd = g_open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
	if (fd < 0)
	{
		if (errno != EEXIST) std::fprintf(stderr, "[texture-pack] cannot create %s\n", path.c_str());
		return;
	}
	FILE *fp = fdopen(fd, "wb");
	png_image image = {};
	image.version = PNG_IMAGE_VERSION;
	image.width = w;
	image.height = h;
	image.format = PNG_FORMAT_RGBA;
	const bool ok = fp && png_image_write_to_stdio(&image, fp, 0, rgba, 0, nullptr);
	png_image_free(&image);
	const int closed = fp ? std::fclose(fp) : close(fd);
	if (!ok || closed)
	{
		g_unlink(path.c_str());
		std::fprintf(stderr, "[texture-pack] cannot write %s\n", path.c_str());
	}
}

static u32 *lookup(const u32 *rgba, unsigned w, unsigned h, unsigned &scale)
{
	gchar *sum = g_compute_checksum_for_data(G_CHECKSUM_SHA256,
		reinterpret_cast<const guchar *>(rgba), size_t(w) * h * 4);
	if (!sum) return nullptr;
	const std::string id = std::to_string(w) + "x" + std::to_string(h) + "-" + sum + ".png";
	g_free(sum);

	if (dump()) capture(std::string(dump()) + "/" + id, rgba, w, h);
	if (!pack()) return nullptr;
	const std::string path = std::string(pack()) + "/" + id;
	if (!g_file_test(path.c_str(), G_FILE_TEST_IS_REGULAR)) return nullptr;

	png_image image = {};
	image.version = PNG_IMAGE_VERSION;
	auto skip = [&](const char *why) -> u32 * {
		std::fprintf(stderr, "[texture-pack] skipping %s (%s)\n", id.c_str(), why);
		png_image_free(&image);
		return nullptr;
	};
	if (!png_image_begin_read_from_file(&image, path.c_str())) return skip(image.message);
	const unsigned k = image.width / w;
	if ((k != 2 && k != 4 && k != 8 && k != 16 && k != 32) ||
	    image.width != w * k || image.height != h * k ||
	    image.width > 4096 || image.height > 4096)
		return skip("invalid dimensions");

	image.format = PNG_FORMAT_RGBA;
	const size_t bytes = PNG_IMAGE_SIZE(image);
	if (bytes > budget - resident) return skip("256 MiB replacement budget");
	u32 *result = static_cast<u32 *>(malloc_alignedCacheLine(bytes));
	if (!result) return skip("allocation failed");
	if (!png_image_finish_read(&image, nullptr, result, 0, nullptr))
	{
		free_aligned(result);
		return skip(image.message);
	}
	png_image_free(&image);
	resident += bytes;
	scale = k;
	std::fprintf(stderr, "[texture-pack] loaded %s at %ux\n", id.c_str(), k);
	return result;
}
} // namespace nds_pack
