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

#include <unistd.h>
#include <cerrno>
#ifdef HAVE_GTK_LUA_HUD
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#endif

#include "types.h"
#include "SPU.h"

#include "avout_pipe_base.h"

static inline int writeAll(int fd, const void* buf, size_t count) {
	ssize_t written = 0, writtenTotal = 0;
	do {
		written = write(fd, ((u8*)buf) + writtenTotal, count - writtenTotal);
	} while (written >= 0 && (writtenTotal += written) < count);
	return written;
}

bool AVOutPipeBase::begin(const char* fname) {
	if (this->recording) {
		return false;
	}
	const char* const* args = this->getArgv(fname);
	if (args == NULL) {
		return false;
	}
	int pipefd[2];
#ifdef HAVE_GTK_LUA_HUD
	// A socket lets the HUD writer suppress SIGPIPE per send, without
	// changing signal handling for the emulator or the other recorders.
	if (this->type() == TYPE_VIDEO_BGRA) {
		if (socketpair(AF_UNIX, SOCK_STREAM, 0, pipefd) < 0)
			return false;
		// A subsequently started FLAC process must not hold x264 open.
		if (fcntl(pipefd[1], F_SETFD, FD_CLOEXEC) < 0) {
			close(pipefd[0]);
			close(pipefd[1]);
			return false;
		}
	} else
#endif
	if (pipe(pipefd) < 0) {
		fprintf(stderr, "Fail to open pipe\n");
		return false;
	}
	pid_t pid = fork();
	if (pid < 0) {
		close(pipefd[0]);
		close(pipefd[1]);
		return false;
	}
	if (pid == 0) {
		close(pipefd[1]);
		if (dup2(pipefd[0], STDIN_FILENO) < 0)
			_exit(1);
		if (pipefd[0] != STDIN_FILENO)
			close(pipefd[0]);
		execvp(args[0], (char* const*)args);
		fprintf(stderr, "Fail to start %s: %d %s\n", args[0], errno, strerror(errno));
		_exit(1);
	}
	close(pipefd[0]);
#ifdef HAVE_GTK_LUA_HUD
	this->encoder = pid;
#endif
	this->pipe_fd = pipefd[1];
	this->recording = true;
	return true;
}

void AVOutPipeBase::end() {
	if (this->recording) {
		close(this->pipe_fd);
		this->pipe_fd = -1;
		this->recording = false;
#ifdef HAVE_GTK_LUA_HUD
		if (this->type() == TYPE_VIDEO_BGRA) {
			// Wait for the encoder to flush the last frame and container.
			int status;
			pid_t result;
			do {
				result = waitpid(this->encoder, &status, 0);
			} while (result < 0 && errno == EINTR);
			if (result < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
				fprintf(stderr, "x264 failed while recording the Lua HUD\n");
		}
		this->encoder = -1;
#endif
	}
}

bool AVOutPipeBase::isRecording() {
	return this->recording;
}

#ifdef HAVE_GTK_LUA_HUD
bool AVOutPipeBase::writeBGRA(const u32* pixels, size_t count) {
	const u8* data = reinterpret_cast<const u8*>(pixels);
	size_t remaining = count * sizeof(*pixels);
	while (remaining) {
		const ssize_t n = send(this->pipe_fd, data, remaining, MSG_NOSIGNAL);
		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0)
			return false;
		remaining -= n;
		data += n;
	}
	return true;
}
#endif

void AVOutPipeBase::updateAudio(void* soundData, int soundLen) {
	if(!this->recording || this->type() != TYPE_AUDIO) {
		return;
	}
	if (writeAll(this->pipe_fd, soundData, soundLen * 2 * 2) == -1) {
		fprintf(stderr, "Error on writing audio: %d %s\n", errno, strerror(errno));
		this->end();
	}
}

void AVOutPipeBase::updateVideo(const u16* buffer) {
	if(!this->recording || this->type() != TYPE_VIDEO) {
		return;
	}
	u8 rgb[256 * 384 * 3];
	u8* cur = rgb;
	for (int i = 0; i < 256 * 384; i++) {
		u16 gpu_pixel = buffer[i];
		*cur = ((gpu_pixel >> 0) & 0x1f) << 3;
		cur++;
		*cur = ((gpu_pixel >> 5) & 0x1f) << 3;
		cur++;
		*cur = ((gpu_pixel >> 10) & 0x1f) << 3;
		cur++;
	}
	if (write(this->pipe_fd, rgb, 256 * 384 * 3) == -1) {
		fprintf(stderr, "Error on writing video: %d %s\n", errno, strerror(errno));
		this->end();
	}
}

