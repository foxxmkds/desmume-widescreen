// SPDX-License-Identifier: GPL-2.0-or-later
// No ROM or display required. Exercise the same Lua host and MMU as GTK3.
#include "../lua-hud-gtk.h"
#include "../../shared/avout_x264.h"
#include "NDSSystem.h"
#include "GPU.h"
#include "SPU.h"
#include "rasterize.h"
#include <vector>

volatile bool execute = false;
SoundInterface_struct *SNDCoreList[] = {&SNDDummy, nullptr};
GPU3DInterface *core3DList[] = {&gpu3DNull, &gpu3DRasterize, nullptr};

int main(int argc, char **argv)
{
	if (argc != 2 && argc != 3)
		return 1;
	// Input state and main RAM are statically allocated. Avoid opening
	// physical devices (e.g. the ALSA microphone) through NDS_Init.
	NDS_beginProcessingInput();
	NDS_getProcessingUserInput().buttons.A = true;
	NDS_getProcessingUserInput().buttons.E = true; // right shoulder
	NDS_endProcessingInput();
	gtk_lua_hud::start(argv[1]);
	AVOutX264 encoder;
	if (argc == 3 && !encoder.beginBGRA(argv[2], 640, 720))
		return 5;
	for (int i = 0; i < 3; ++i)
	{
		unsigned char pixels[2][8][8][4] = {};
		gtk_lua_hud::afterFrame();
		gtk_lua_hud::paint(&pixels[0][0][0][0], 8, 8);
		const auto &top = pixels[0][4][4];
		const auto &bottom = pixels[1][4][4];
		if (gtk_lua_hud::active() != (i < 2) ||
		    top[2] != (i == 0 ? 255 : 0) || top[0] != 0 ||
		    bottom[0] != (i == 1 ? 255 : 0) || bottom[2] != 0)
			return 2 + i;
		if (argc == 3 && i < 2)
		{
			// A second render at the recording size must retain the commands.
			std::vector<u32> capture(640 * 720, 0xff000000);
			gtk_lua_hud::paint((u8 *)capture.data(), 640, 360);
			encoder.updateVideo(nullptr); // The legacy callback must be ignored.
			if (!encoder.updateBGRA(capture.data(), 640, 720))
				return 6;
			if (i == 1 && (encoder.updateBGRA(capture.data(), 320, 360) || encoder.isRecording()))
				return 7;
		}
	}
	gtk_lua_hud::stop();
	return 0;
}
