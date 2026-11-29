#include <doctest/doctest.h>
#include "app/axis.hpp"
#include "app/line.hpp"
#include "app/view.hpp"

using le::app::Point;
using le::app::View;

TEST_CASE("view converts between screen and grid"){
    View view;
    view.width=800;
    view.height=600;
    view.fit(200,100);
    CHECK(view.zoom==4);
    CHECK(view.toScreen({100,50}).x==400);
    CHECK(view.toScreen({0,0}).y==100);
    CHECK(view.toGrid({0,100}).x==0);
}

TEST_CASE("zooming keeps the point under the mouse"){
    View view;
    view.width=800;
    view.height=600;
    view.fit(200,100);
    const Point before=view.toGrid({123,456});
    view.zoomAt({123,456},3);
    CHECK(view.toGrid({123,456}).x==doctest::Approx(before.x));
    CHECK(view.toGrid({123,456}).y==doctest::Approx(before.y));
    view.zoomAt({0,0},1e9);
    CHECK(view.zoom==View::kMaxZoom);
}

TEST_CASE("dragging moves with the mouse and the grid stays on screen"){
    View view;
    view.fit(10,10);
    view.zoom=10;
    view.centre={5,5};
    view.drag(20,-10);
    CHECK(view.centre.x==3);
    CHECK(view.centre.y==6);
    view.drag(1e6,-1e6);
    view.keepOnGrid(10,10);
    CHECK(view.centre.x==0);
    CHECK(view.centre.y==10);
}

TEST_CASE("graph axes use round steps"){
    using le::app::Axis;
    CHECK(Axis::fit(97,5).step==20);
    CHECK(Axis::fit(97,5).top==100);
    CHECK(Axis::fit(100,5).top==100);
    CHECK(Axis::fit(0.9,3).step==doctest::Approx(0.5));
    CHECK(Axis::fit(0.9,3).top==doctest::Approx(1));
    CHECK(Axis::fit(0,4).top==doctest::Approx(1));
    CHECK(Axis::fit(0,5).step==doctest::Approx(0.2));
    CHECK(Axis::fit(12345,4).step==5000);
}

TEST_CASE("a stroke covers every square on the way"){
    const auto points=le::app::line({0,0},{4,-2});
    REQUIRE(points.size()==4);
    CHECK(points.back().c==4);
    CHECK(points.back().r==-2);
    CHECK(le::app::line({3,3},{3,3}).empty());
}
