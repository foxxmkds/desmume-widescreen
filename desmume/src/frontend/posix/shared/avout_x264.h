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

#ifndef _AVOUT_X264_H_
#define _AVOUT_X264_H_

#include "avout_pipe_base.h"

class AVOutX264 : public AVOutPipeBase {
public:
#ifdef HAVE_GTK_LUA_HUD
	bool beginBGRA(const char* fname, size_t width, size_t height);
	bool isRecordingBGRA() { return isRecording() && type() == TYPE_VIDEO_BGRA; }
	bool updateBGRA(const u32* pixels, size_t width, size_t height);
	void end() override;
#endif
protected:
#ifdef HAVE_GTK_LUA_HUD
	Type type() override { return captureWidth ? TYPE_VIDEO_BGRA : TYPE_VIDEO; }
#else
	Type type() override { return TYPE_VIDEO; }
#endif
	const char* const* getArgv(const char* fname) override;
private:
#ifdef HAVE_GTK_LUA_HUD
	size_t captureWidth = 0, captureHeight = 0;
#endif
	char filename[1024];
	char resolution[48];
	const char* args[19];
};

#endif
