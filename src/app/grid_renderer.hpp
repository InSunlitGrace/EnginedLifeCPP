#pragma once
#include <cstdint>
#include <vector>
#include <raylib.h>
#include "app/view.hpp"
#include "sim/runner.hpp"

namespace le::app{

// draws a frame as one textured rectangle: each texel is a cell, and a shader turns
// its value into a colour. needs an open window for its whole life
class GridRenderer{
public:
    GridRenderer(); // throws if the shader does not compile
    ~GridRenderer();
    GridRenderer(const GridRenderer&)=delete;
    GridRenderer& operator=(const GridRenderer&)=delete;

    // sends the frame's changed rows to the GPU and marks them clean
    void upload(Frame& frame);
    // draws into the area whose top left corner is the window's
    void draw(const View& view) const;

private:
    Texture2D makeTexture(std::vector<uint8_t>& bytes,int cols,int rows) const;
    Shader shader_{};
    Texture2D texture_{};
    Texture2D zones_{};
    Overlay overlay_=Overlay::none;
    int zone_texture_location_=-1;
    int zone_mode_location_=-1;
    int above_location_=-1;
    int below_location_=-1;
    int grid_size_location_=-1;
    int cell_pixels_location_=-1;
};

}
