#include "app/grid_renderer.hpp"
#include <array>
#include <stdexcept>
#include <string>
#include "app/palette.hpp"
#include "sim/session.hpp"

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
uniform sampler2D zoneTexture;
uniform int zoneMode; // 0 when no map is shown
uniform vec3 aboveColour;
uniform vec3 belowColour;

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
    if(zoneMode>0){
        int zone=int(texture(zoneTexture,fragTexCoord).r*255.0+0.5);
        if(zone!=128){
            float strength=zone>128?float(zone-128)/127.0:float(128-zone)/128.0;
            colour=mix(colour,zone>128?aboveColour:belowColour,0.12+0.5*strength);
        }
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
    zone_texture_location_=GetShaderLocation(shader_,"zoneTexture");
    zone_mode_location_=GetShaderLocation(shader_,"zoneMode");
    above_location_=GetShaderLocation(shader_,"aboveColour");
    below_location_=GetShaderLocation(shader_,"belowColour");
}

GridRenderer::~GridRenderer(){
    if(texture_.id!=0)
        UnloadTexture(texture_);
    if(zones_.id!=0)
        UnloadTexture(zones_);
    UnloadShader(shader_);
}

Texture2D GridRenderer::makeTexture(std::vector<uint8_t>& bytes,int cols,int rows) const{
    const Image image{bytes.data(),cols,rows,1,PIXELFORMAT_UNCOMPRESSED_GRAYSCALE};
    const Texture2D texture=LoadTextureFromImage(image);
    if(texture.id==0)
        throw std::runtime_error("cannot create a texture for the grid");
    SetTextureFilter(texture,TEXTURE_FILTER_POINT);
    SetTextureWrap(texture,TEXTURE_WRAP_CLAMP);
    return texture;
}

void GridRenderer::upload(Frame& frame){
    if(frame.cols<=0||frame.rows<=0)
        return;
    const auto drop=[](Texture2D& texture){
        if(texture.id!=0)
            UnloadTexture(texture);
        texture={};
    };
    const bool resized=texture_.width!=frame.cols||texture_.height!=frame.rows;
    if(resized){
        if(frame.cols>Session::kMaxSide||frame.rows>Session::kMaxSide)
            throw std::runtime_error("the grid is too large to draw");
        drop(texture_);
        drop(zones_);
        texture_=makeTexture(frame.cells,frame.cols,frame.rows);
    }
    overlay_=frame.zones.empty()?Overlay::none:frame.overlay;
    const bool new_zones=overlay_!=Overlay::none&&zones_.id==0;
    if(new_zones)
        zones_=makeTexture(frame.zones,frame.cols,frame.rows);
    // neighbouring changed rows go in one call
    for(int r=0;r<frame.rows;){
        if(!frame.dirty[r]){
            r++;
            continue;
        }
        const int first=r;
        for(;r<frame.rows&&frame.dirty[r];r++)
            frame.dirty[r]=0;
        const Rectangle area{0,static_cast<float>(first),static_cast<float>(frame.cols),static_cast<float>(r-first)};
        const size_t start=static_cast<size_t>(first)*frame.cols;
        if(!resized)
            UpdateTextureRec(texture_,area,&frame.cells[start]);
        if(overlay_!=Overlay::none&&!new_zones)
            UpdateTextureRec(zones_,area,&frame.zones[start]);
    }
}

void GridRenderer::draw(const View& view) const{
    if(texture_.id==0)
        return;
    const float size[2]={static_cast<float>(texture_.width),static_cast<float>(texture_.height)};
    const float pixels=static_cast<float>(view.zoom);
    const int mode=static_cast<int>(overlay_);
    SetShaderValue(shader_,grid_size_location_,size,SHADER_UNIFORM_VEC2);
    SetShaderValue(shader_,cell_pixels_location_,&pixels,SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader_,zone_mode_location_,&mode,SHADER_UNIFORM_INT);
    const bool fertility=overlay_==Overlay::fertility;
    const auto above=toVector(fertility?kFertileColour:kMutableColour);
    const auto below=toVector(fertility?kBarrenColour:kStableColour);
    SetShaderValue(shader_,above_location_,above.data(),SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_,below_location_,below.data(),SHADER_UNIFORM_VEC3);
    const Point corner=view.toScreen({0,0});
    const Rectangle source{0,0,size[0],size[1]};
    const Rectangle target{static_cast<float>(corner.x),static_cast<float>(corner.y),size[0]*pixels,size[1]*pixels};
    BeginShaderMode(shader_);
    if(overlay_!=Overlay::none)
        SetShaderValueTexture(shader_,zone_texture_location_,zones_);
    DrawTexturePro(texture_,source,target,{0,0},0,WHITE);
    EndShaderMode();
}

}
