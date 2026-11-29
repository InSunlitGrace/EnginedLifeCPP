#pragma once
#include <algorithm>

namespace le::app{

struct Point{
    double x;
    double y;
};

// which part of the grid is on screen. grid positions are in cells, screen ones in
// pixels from the top left of the area the grid is drawn in
struct View{
    static constexpr double kMinZoom=0.05;
    static constexpr double kMaxZoom=128;

    Point centre{0,0}; // grid position in the middle of the area
    double zoom=5; // pixels per cell
    double width=1;
    double height=1;

    Point toScreen(Point grid) const{
        return {(grid.x-centre.x)*zoom+width/2,(grid.y-centre.y)*zoom+height/2};
    }
    Point toGrid(Point screen) const{
        return {(screen.x-width/2)/zoom+centre.x,(screen.y-height/2)/zoom+centre.y};
    }
    // shows the whole grid
    void fit(int cols,int rows){
        centre={cols/2.0,rows/2.0};
        zoom=std::clamp(std::min(width/cols,height/rows),kMinZoom,kMaxZoom);
    }
    // keeps the grid position under this screen point where it is
    void zoomAt(Point screen,double factor){
        const Point held=toGrid(screen);
        zoom=std::clamp(zoom*factor,kMinZoom,kMaxZoom);
        centre={held.x-(screen.x-width/2)/zoom,held.y-(screen.y-height/2)/zoom};
    }
    // moves the picture by this many pixels
    void drag(double dx,double dy){
        centre.x-=dx/zoom;
        centre.y-=dy/zoom;
    }
    // stops the grid leaving the screen: the middle always shows part of it
    void keepOnGrid(int cols,int rows){
        centre.x=std::clamp(centre.x,0.0,static_cast<double>(cols));
        centre.y=std::clamp(centre.y,0.0,static_cast<double>(rows));
    }
};

}
