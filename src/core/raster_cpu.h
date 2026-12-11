// PocketGames. Copyright (c) 2026 MatyanKass. Apache-2.0.
// Software rasterizer for the DrawList: used on PC for tests and screenshots (no GPU needed).
#pragma once
#include "draw.h"
#include <string>

namespace pg {
// Renders `dl` into `out` (size = dl.width x dl.height). ss = supersampling factor for anti-aliasing.
void rasterize(const DrawList& dl, Image& out, int ss = 2);
bool writePng(const std::string& path, const Image& img);
}
