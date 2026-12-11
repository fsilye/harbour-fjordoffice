// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Damaged files can ask for lines millions of pixels away. AGG, which core draws with, turns the
// coordinates into integers before it clips them to the picture; they overflow there, and it writes
// outside its buffers. Its functions for adding a point are replaced here by ones that limit the
// coordinates first: libgraphics.so calls them through the symbol table, where ours come before its
// own, as the app loads this library first. x86 and ARM convert too large numbers differently, so
// a file can be harmless on one and crash on the other.

#include "DesktopEditor/agg-2.4/include/agg_rasterizer_scanline_aa.h"

namespace
{
    // In pixels. The difference between two coordinates, in 1/256 pixel, still fits in an int
    const double Limit = (agg::poly_max_coord >> agg::poly_subpixel_shift) - 1;

    double limited(double value)
    {
        return value > Limit ? Limit : value > -Limit ? value : -Limit; // not a number: -Limit
    }

    template<class Rasterizer>
    void addPoint(Rasterizer &rasterizer, double x, double y, unsigned command)
    {
        if (agg::is_move_to(command))
            rasterizer.move_to_d(limited(x), limited(y));
        else if (agg::is_vertex(command))
            rasterizer.line_to_d(limited(x), limited(y));
        else if (agg::is_close(command))
            rasterizer.close_polygon();
    }
}

namespace agg
{
    template<>
    __attribute__((visibility("default")))
    void rasterizer_scanline_aa<rasterizer_sl_clip_int>::add_vertex(double x, double y, unsigned command)
    {
        addPoint(*this, x, y, command);
    }

    template<>
    __attribute__((visibility("default")))
    void rasterizer_scanline_aa<rasterizer_sl_clip_dbl>::add_vertex(double x, double y, unsigned command)
    {
        addPoint(*this, x, y, command);
    }
}
