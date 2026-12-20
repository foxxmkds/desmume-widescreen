// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

namespace gtk_lua_hud {
void start(const char *script);
void stop();
bool active();
void afterFrame();
void paint(unsigned char *bgra, int width, int screenHeight);
}
