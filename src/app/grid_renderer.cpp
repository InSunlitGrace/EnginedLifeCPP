#include "app/grid_renderer.hpp"
#include <array>
#include <stdexcept>
#include <string>
#include "app/palette.hpp"

namespace le::app{

namespace{

std::string fragmentShader(){
    return "#version 330\n"
        "const int TYPES="+std::to_string(kCellTypes)+";\n"
        "const int EYE="+std::to_string(typeIndex(CellType::eye))+";\n"
        R"(
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec3 palette[TYPES];
uniform vec3 slitColour;
uniform vec2 gridSize;
uniform float cellPixels;

void main(){
    int value=int(texture(texture0,fragTexCoord).r*255.0+0.5);
    int type=value%32;
    vec3 colour=palette[min(type,TYPES-1)];
    // eyes get a slit showing where they look, once a cell is big enough to see it
    if(type==EYE&&cellPixels>=4.0){
        vec2 p=fract(fragTexCoord*gridSize)-0.5;
        int facing=value/32; // up, right, down, left
        if(facing==1)
            p=vec2(p.y,-p.x);
        else if(facing==2)
            p=-p;
        else if(facing==3)
            p=vec2(-p.y,p.x);
        if(abs(p.x)<0.125&&p.y<0.25)
            colour=slitColour;
    }
    finalColor=vec4(colour,1.0);
}
)";
}

std::array<float,3> toVector(uint32_t rgb){
    return {((rgb>>16)&255)/255.0f,((rgb>>8)&255)/255.0f,(rgb&255)/255.0f};
}

}

GridRenderer::GridRenderer(){
    shader_=LoadShaderFromMemory(nullptr,fragmentShader().c_str());
    const int palette=GetShaderLocation(shader_,"palette");
    // raylib falls back to its default shader on failure, which lacks the palette
    if(!IsShaderValid(shader_)||palette<0){
        UnloadShader(shader_);
        throw std::runtime_error("the grid shader did not compile (OpenGL 3.3 is needed)");
    }
    std::array<std::array<float,3>,kCellTypes> colours;
    for(int i=0;i<kCellTypes;i++)
        colours[i]=toVector(kCellColours[i]);
    SetShaderValueV(shader_,palette,colours.data(),SHADER_UNIFORM_VEC3,kCellTypes);
    const auto slit=toVector(kEyeSlitColour);
    SetShaderValue(shader_,GetShaderLocation(shader_,"slitColour"),slit.data(),SHADER_UNIFORM_VEC3);
    grid_size_location_=GetShaderLocation(shader_,"gridSize");
    cell_pixels_location_=GetShaderLocation(shader_,"cellPixels");
}

GridRenderer::~GridRenderer(){
    if(texture_.id!=0)
        UnloadTexture(texture_);
    UnloadShader(shader_);
}

void GridRenderer::upload(Frame& frame){
    if(frame.cols<=0||frame.rows<=0)
        return;
    if(texture_.width!=frame.cols||texture_.height!=frame.rows){
        if(frame.cols>kMaxSide||frame.rows>kMaxSide)
            throw std::runtime_error("the grid is too large to draw");
        if(texture_.id!=0)
            UnloadTexture(texture_);
        const Image image{frame.cells.data(),frame.cols,frame.rows,1,PIXELFORMAT_UNCOMPRESSED_GRAYSCALE};
        texture_=LoadTextureFromImage(image);
        if(texture_.id==0)
            throw std::runtime_error("cannot create a texture for the grid");
        SetTextureFilter(texture_,TEXTURE_FILTER_POINT);
        SetTextureWrap(texture_,TEXTURE_WRAP_CLAMP);
        frame.dirty.assign(frame.rows,0);
        return;
    }
    // neighbouring changed rows go in one call
    for(int r=0;r<frame.rows;){
        if(!frame.dirty[r]){
            r++;
            continue;
        }
        const int first=r;
        for(;r<frame.rows&&frame.dirty[r];r++)
            frame.dirty[r]=0;
        const Rectangle rows{0,static_cast<float>(first),static_cast<float>(frame.cols),static_cast<float>(r-first)};
        UpdateTextureRec(texture_,rows,&frame.cells[static_cast<size_t>(first)*frame.cols]);
    }
}

void GridRenderer::draw(const View& view) const{
    if(texture_.id==0)
        return;
    const float size[2]={static_cast<float>(texture_.width),static_cast<float>(texture_.height)};
    const float pixels=static_cast<float>(view.zoom);
    SetShaderValue(shader_,grid_size_location_,size,SHADER_UNIFORM_VEC2);
    SetShaderValue(shader_,cell_pixels_location_,&pixels,SHADER_UNIFORM_FLOAT);
    const Point corner=view.toScreen({0,0});
    const Rectangle source{0,0,size[0],size[1]};
    const Rectangle target{static_cast<float>(corner.x),static_cast<float>(corner.y),size[0]*pixels,size[1]*pixels};
    BeginShaderMode(shader_);
    DrawTexturePro(texture_,source,target,{0,0},0,WHITE);
    EndShaderMode();
}

}
