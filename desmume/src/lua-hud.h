// SPDX-License-Identifier: GPL-2.0-or-later
// One frame of vector commands. Replay on the display and recorder copies,
// never on emulated video memory or the fixed-size legacy Lua bitmap.
#ifndef DESMUME_LUA_HUD_H
#define DESMUME_LUA_HUD_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include <agg_conv_stroke.h>
#include <agg_ellipse.h>
#include <agg_path_storage.h>
#include <agg_pixfmt_rgba.h>
#include <agg_rasterizer_scanline_aa.h>
#include <agg_renderer_base.h>
#include <agg_renderer_scanline.h>
#include <agg_rounded_rect.h>
#include <agg_scanline_u.h>

namespace lua_hud {

struct Canvas
{
    double width = 640, height = 360;
    bool bottom = false;
};

struct Paint
{
    uint32_t first = 0, middle = 0, last = 0;
    double start = 0, stop = 0;

    static agg::rgba8 unpack(uint32_t c)
    {
        return agg::rgba8(c >> 24, (c >> 16) & 255, (c >> 8) & 255, c & 255);
    }

    agg::rgba8 at(double y) const
    {
        if (stop <= start || y <= start) return unpack(first);
        if (y >= stop) return unpack(last);
        const double t = 2 * (y - start) / (stop - start);
        return t < 1 ? unpack(first).gradient(unpack(middle), t)
                     : unpack(middle).gradient(unpack(last), t - 1);
    }
};

struct Style
{
    Paint fill;
    uint32_t stroke = 0;
    double thickness = 1;
};

struct Point
{
    double x, y;
    bool move;
};

struct Command
{
    enum Shape { Path, Line, Rect, Ellipse };
    Shape shape;
    Canvas canvas;
    Style style;
    double x, y, w, h, radius;
    size_t first, count;
};

class Frame
{
    Canvas canvas;
    bool drawing = false;
    std::vector<Command> commands;
    std::vector<Point> points;

    // Keep outlying coordinates within AGG's fixed-point range before clipping.
    static double bounded(double x)
    {
        return (std::max)(-65536.0, (std::min)(65536.0, x));
    }

    void geometry(const Command& cmd, double sx, double sy, agg::path_storage& path) const
    {
        const double x = bounded(cmd.x * sx), y = bounded(cmd.y * sy);
        if (cmd.shape == Command::Path)
        {
            for (size_t i = cmd.first; i < cmd.first + cmd.count; ++i)
            {
                const Point& p = points[i];
                if (p.move)
                {
                    if (i != cmd.first) path.close_polygon();
                    path.move_to(bounded(p.x * sx), bounded(p.y * sy));
                }
                else path.line_to(bounded(p.x * sx), bounded(p.y * sy));
            }
            path.close_polygon();
        }
        else if (cmd.shape == Command::Line)
        {
            path.move_to(x, y);
            path.line_to(bounded(cmd.w * sx), bounded(cmd.h * sy));
        }
        else
        {
            const double x2 = bounded((cmd.x + cmd.w) * sx);
            const double y2 = bounded((cmd.y + cmd.h) * sy);
            if (x2 <= x || y2 <= y) return;
            if (cmd.shape == Command::Ellipse)
            {
                agg::ellipse e((x+x2)/2, (y+y2)/2, (x2-x)/2, (y2-y)/2);
                path.concat_path(e);
            }
            else if (cmd.radius > 0)
            {
                agg::rounded_rect r(x, y, x2, y2, 0);
                r.radius((std::min)(cmd.radius * sx, (x2-x)/2),
                         (std::min)(cmd.radius * sy, (y2-y)/2));
                path.concat_path(r);
            }
            else
            {
                path.move_to(x, y);
                path.line_to(x2, y);
                path.line_to(x2, y2);
                path.line_to(x, y2);
                path.close_polygon();
            }
        }
    }

    template<class Format>
    void draw(unsigned char* pixels, int width, int height, int stride) const
    {
        agg::rasterizer_scanline_aa<> raster;
        agg::scanline_u8 scan;
        agg::path_storage path;
        raster.clip_box(0, 0, width, height);
        for (const Command& cmd : commands)
        {
            unsigned char* screen = pixels + (cmd.canvas.bottom ? size_t(stride) * height : 0);
            agg::rendering_buffer buffer(screen, width, height, stride);
            Format format(buffer);
            agg::renderer_base<Format> target(format);
            const double sx = width / cmd.canvas.width, sy = height / cmd.canvas.height;
            path.remove_all();
            geometry(cmd, sx, sy, path);
            if (!path.total_vertices()) continue;

            // Stroke first, so a glyph's fill retains its designed dimensions.
            if (cmd.style.stroke & 255)
            {
                agg::conv_stroke<agg::path_storage> outline(path);
                outline.line_join(agg::round_join);
                outline.line_cap(agg::round_cap);
                outline.width((std::min)(4096.0, cmd.style.thickness * (std::min)(sx, sy)));
                raster.reset();
                raster.filling_rule(agg::fill_non_zero);
                raster.add_path(outline);
                agg::render_scanlines_aa_solid(raster, scan, target, Paint::unpack(cmd.style.stroke));
            }
            const Paint& fill = cmd.style.fill;
            if (fill.stop == fill.start && !(fill.first & 255)) continue;
            raster.reset();
            raster.filling_rule(agg::fill_even_odd);
            raster.add_path(path);
            if (raster.rewind_scanlines())
            {
                scan.reset(raster.min_x(), raster.max_x());
                while (raster.sweep_scanline(scan))
                    agg::render_scanline_aa_solid(scan, target, fill.at((scan.y() + 0.5) / sy));
            }
        }
    }

public:
    // Each callback has its own canvas, but scripts share one frame in draw order.
    void begin() { canvas = Canvas(); drawing = true; }
    void end() { drawing = false; }
    bool active() const { return drawing; }
    void setCanvas(Canvas c) { canvas = c; }
    void clear() { end(); commands.clear(); points.clear(); }
    bool empty() const { return commands.empty(); }
    bool fits(size_t vertices) const
    {
        return commands.size() < 4096 && vertices <= 65536 - points.size();
    }
    void add(Command::Shape shape, const Style& style, double x, double y,
             double w, double h, double radius = 0)
    {
        commands.push_back({shape, canvas, style, x, y, w, h, radius, points.size(), 0});
    }
    void vertex(double x, double y, bool move)
    {
        points.push_back({x, y, move});
        ++commands.back().count;
    }

    // Two stacked opaque screens. Stride is measured in bytes and height is per screen.
    void render(unsigned char* pixels, int width, int height, int stride, bool bgra) const
    {
        if (empty() || !pixels || width < 1 || height < 1 || width > 16384 ||
            height > 16384 || stride < width * 4) return;
        if (bgra) draw<agg::pixfmt_bgra32>(pixels, width, height, stride);
        else draw<agg::pixfmt_rgba32>(pixels, width, height, stride);
    }
};

// The Windows frontend shares this command list across Lua states.
inline Frame& current()
{
    static Frame frame;
    return frame;
}

} // namespace lua_hud
#endif
