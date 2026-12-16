// SPDX-License-Identifier: GPL-3.0-only
// Build against a kestrel-gnd checkout: g++ -std=c++17 -I<kestrel-gnd> tools/airy_canopy_fixture_gen.cpp
// Generates test/airyfirm_ui/canopy_upstream_fixture.h from kestrel-gnd ui/canopy.hpp (GPL-3.0).
#include "ui/canopy.hpp"
#include <cstdio>
int main() {
    std::printf("/* GENERATED from gehee/kestrel-gnd ui/canopy.hpp (next, 8df3167), GPL-3.0.\n"
                " * Expected outputs of the original C++ projection; do not edit. */\n");
    std::printf("typedef struct { int w, h, left; float x, y, s, px, py, gain; } canopy_fix_t;\n");
    std::printf("static const canopy_fix_t canopy_fix[] = {\n");
    const int sizes[3][2] = {{1280, 720}, {1920, 1080}, {960, 720}};
    const float scales[3] = {0.5f, 1.0f, 1.6f};
    int n = 0;
    for (auto& sz : sizes) for (float s : scales) for (int left = 0; left < 2; left++)
        for (float x = -60; x <= 330; x += 39) for (float y = 400; y <= 620; y += 22) {
            auto p = canopy::project(sz[0], sz[1], left, x, y, s);
            float g = canopy::project_gain(sz[0], sz[1], left, x, y, s);
            std::printf("    {%d, %d, %d, %.3ff, %.3ff, %.2ff, %.5ff, %.5ff, %.7ff},\n", sz[0], sz[1], left, x, y, s, p.x, p.y, g);
            n++;
        }
    std::printf("};\n");
    std::printf("typedef struct { int w, h, left, right_align; float x, y, scale, bw, adv, s; float q[8]; } canopy_quad_fix_t;\n");
    std::printf("static const canopy_quad_fix_t canopy_quad_fix[] = {\n");
    for (int left = 0; left < 2; left++) for (int ra = 0; ra < 2; ra++) for (float sc : {0.04f, 0.125f, 0.185f}) {
        auto q = canopy::text_quad(1280, 720, left, 14, 512, sc, 176, 161.3f, ra, 1.0f, true);
        std::printf("    {1280, 720, %d, %d, 14, 512, %.3ff, 176, 161.3f, 1, {%.5ff, %.5ff, %.5ff, %.5ff, %.5ff, %.5ff, %.5ff, %.5ff}},\n",
                    left, ra, sc, q[0].x, q[0].y, q[1].x, q[1].y, q[2].x, q[2].y, q[3].x, q[3].y);
    }
    std::printf("};\n");
    std::fprintf(stderr, "%d projection points\n", n);
}
