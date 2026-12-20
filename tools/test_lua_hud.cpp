// SPDX-License-Identifier: GPL-2.0-or-later
// No ROM, window or emulator required.
extern "C" {
#include <lua.h>
#include <lualib.h>
#include <lauxlib.h>
}
#include "lua-hud-bindings.h"
#include <cstdio>
#include <cstdlib>

static void check(bool pass, const char* message)
{
    if (!pass)
    {
        std::fprintf(stderr, "%s\n", message);
        std::exit(1);
    }
}

static void run(lua_State* L, const char* script)
{
    if (luaL_dostring(L, script) != 0) check(false, lua_tostring(L, -1));
}

static void test(const lua_hud::Frame& frame, int scale, bool bgra)
{
    const int w = 640 * scale, h = 360 * scale, pitch = w * 4 + 16;
    std::vector<unsigned char> data(pitch * h * 2, 0);
    for (int i = 3; i < int(data.size()); i += 4) data[i] = 255;
    frame.render(data.data(), w, h, pitch, bgra);
    auto at = [&](int x, int y, int c) {
        return data[y * scale * pitch + x * scale * 4 + (bgra ? 2-c : c)];
    };
    check(at(20, 20, 0) == 255 && !at(20, 20, 2), "red channel");
    check(at(20, 380, 2) == 255 && !at(20, 380, 0), "blue on lower screen");
    check(!at(20, 359, 2) && !at(40, 360, 0), "screen isolation");
    check(at(110, 110, 1) == 255 && !at(130, 130, 1), "even-odd hole");
    check(at(250, 12, 0) > 220 && at(250, 40, 1) > 225 && at(250, 68, 2) > 220, "gradient");
    check(at(310, 40, 0) >= 126 && at(310, 40, 0) <= 129, "alpha blend");
    check(at(430, 50, 0) == 255, "line stroke");
    check(at(500, 60, 0) == 255 && at(502, 60, 2) == 255, "outline behind fill");
    for (int y = 0; y < 2 * h; ++y)
        check(data[y * pitch + w * 4] == 0, "row padding");

    // A subpixel edge at 610.25 must move within a six-pixel cell at 4K.
    // Nearest-neighbor upscaling would give all six samples the same value.
    const unsigned char* edge = &data[20 * scale * pitch + 610 * scale * 4];
    if (scale == 6) check(edge[0] == 0 && edge[4] > 0 && edge[4] < 255 && edge[8] == 255, "native 4K coverage");
    else check(edge[0] > 0 && edge[0] < 255, "native 1x antialiasing");
}

int main()
{
    lua_State* L = luaL_newstate();
    check(L != nullptr, "Lua state");
    luaL_openlibs(L);
    lua_hud::Frame frame;
    run(L, "gui = {drawpixel = true}");
    lua_hud::install(L, frame);
    run(L, "assert(gui.drawpixel and gui.hd.version == 1 and not pcall(gui.hd.canvas, 640, 360))");
    frame.begin();
    run(L, R"(
        local g = gui.hd
        assert(not pcall(g.canvas, 0, 360))
        assert(not pcall(g.canvas, 640, 360, "side"))
        assert(not pcall(g.rect, 0/0, 2, 5, 5, 1))
        assert(not pcall(g.rect, 1, 2, 5, 5, -1))
        assert(not pcall(g.ellipse, 0, 0, 5, 5, {10, 4, 1, 2, 3}))
        assert(not pcall(g.path, {{0,0,10,0,10,10},{1,1}}, 1))
    )");
    check(frame.empty(), "failed calls must be atomic");
    run(L, R"(
        local g = gui.hd
        g.canvas(320,180,"bottom")
        g.rect(0,-10,20,30,0x0000ffff)
    )");
    frame.end();
    frame.begin();
    run(L, R"(
        local g = gui.hd
        g.rect(10,10,40,40,0xff0000ff,nil,nil,6)
        g.rect(30,355,20,20,0xff0000ff)
        g.path({{100,100,160,100,160,160,100,160},{120,120,140,120,140,140,120,140}},0x00ff00ff)
        g.ellipse(220,10,60,60,{10,70,0xff0000ff,0x00ff00ff,0x0000ffff})
        g.rect(300,20,20,40,0xffffff80)
        g.line(400,20,460,80,0xffffffff,2)
        g.rect(502,50,20,20,0x0000ffff,0xff0000ff,6)
        g.rect(610.25,10,20,20,0xffffffff)
    )");
    frame.end();
    for (bool bgra : {false, true})
        for (int scale : {1, 6}) test(frame, scale, bgra);
    frame.clear();
    check(frame.empty() && !frame.active(), "stale frame");
    frame.begin();
    run(L, "for i=1,4096 do gui.hd.rect(0,0,1,1,0) end; assert(not pcall(gui.hd.rect,0,0,1,1,0))");
    frame.end();
    lua_close(L);
    std::puts(LUA_VERSION " HUD OK (640x360 and 3840x2160, RGBA and BGRA)");
}
