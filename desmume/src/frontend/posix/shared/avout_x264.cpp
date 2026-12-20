/*
	Copyright (C) 2014 DeSmuME team

	This file is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 2 of the License, or
	(at your option) any later version.

	This file is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with the this software.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cstdint>

#include "avout_x264.h"

const char* const* AVOutX264::getArgv(const char* fname) {
	if (!fname || strlen(fname) >= sizeof(this->filename)) {
		return NULL;
	}
	strncpy(this->filename, fname, sizeof(this->filename));
	// x264 supports BGRA directly with lossless RGB output, including
	// builds without libswscale. Keep the legacy RGB-to-I444 path intact.
	const bool bgra = type() == TYPE_VIDEO_BGRA;
	const char* const args[] = {
		"x264",
		"--qp", "0",
		"--demuxer", "raw",
		"--input-csp", bgra ? "bgra" : "rgb",
		"--input-depth", "8",
		"--input-res", bgra ? this->resolution : "256x384",
		"--fps", "60",
		"--output-csp", bgra ? "rgb" : "i444",
		"-o", this->filename,
		"-",
		NULL
	};
	memcpy(this->args, args, sizeof(args));
	return this->args;
}

#ifdef HAVE_GTK_LUA_HUD
bool AVOutX264::beginBGRA(const char* fname, size_t width, size_t height) {
	if (isRecording() || !fname || !width || !height || width > SIZE_MAX / height / sizeof(u32))
		return false;
	captureWidth = width;
	captureHeight = height;
	snprintf(resolution, sizeof(resolution), "%zux%zu", width, height);
	if (begin(fname))
		return true;
	end();
	return false;
}

bool AVOutX264::updateBGRA(const u32* pixels, size_t width, size_t height) {
	if (!isRecordingBGRA())
		return false;
	if (pixels && width == captureWidth && height == captureHeight && writeBGRA(pixels, width * height))
		return true;
	end();
	return false;
}

void AVOutX264::end() {
	AVOutPipeBase::end();
	captureWidth = captureHeight = 0;
}
#endif

