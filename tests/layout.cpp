// SPDX-License-Identifier: GPL-2.0-or-later
#include "overlay.h"
#include <cstdio>
#include <cstdlib>

static void check(bool valid, int line)
{
    if (!valid) {
        fprintf(stderr, "layout failed at line %d\n", line);
        std::abort();
    }
}
#define REQUIRE(expr) check(bool(expr), __LINE__)

int main()
{
    int states = 0;
    for (QSize sz : {QSize(320, 240),
                     {413, 394},
                     {480, 600},
                     {601, 800},
                     {602, 780},
                     {800, 600},
                     {1200, 800},
                     {1862, 1164},
                     {1980, 1320},
                     {3440, 1440}}) {
        for (const QPoint origin : {QPoint(), {1200, 0}, {-1920, 300}, {230, -1080}}) {
            Overlay ui;
            ui.host = {origin, sz};
            ui.selection = QRect(origin + QPoint(40, 70), QSize(160, 94));
            ui.panel = ui.selecting = true;
            for (const bool top : {false, true}) {
                ui.top = top;
                const auto bar = ui.control(Background);
                REQUIRE(ui.host.contains(bar));
                const auto run = ui.control(Run);
                for (int mode = ScreenShot; mode <= RecordRegion; ++mode) {
                    ui.mode = Mode(mode);
                    ui.menu = ui.video();
                    ++states;
                    REQUIRE(bar == ui.control(Background));
                    REQUIRE(run == ui.control(Run));
                    for (int id = ScreenShot; id <= Run; ++id) {
                        auto b = ui.control(id);
                        REQUIRE(bar.contains(b));
                        REQUIRE(b.center().y() == bar.center().y());
                        REQUIRE(b.width() >= 26 && b.height() >= 34);
                        for (auto pt : {b.center(), b.topLeft(), b.bottomRight(), b.topRight(), b.bottomLeft()})
                            REQUIRE(ui.hit(pt) == ((id == Sound && !ui.video()) ? int(Background) : id));
                        for (int j = id + 1; j <= Run; ++j)
                            REQUIRE(!b.intersects(ui.control(j)));
                    }
                    if (ui.menu) {
                        const auto popup = ui.control(AudioMenu);
                        REQUIRE(ui.host.contains(popup));
                        REQUIRE(!popup.intersects(bar));
                        for (int id = AudioOff; id <= SystemAudio; ++id) {
                            REQUIRE(ui.hit(ui.control(id).center()) == id);
                            REQUIRE(popup.contains(ui.control(id)));
                        }
                    }
                    ui.dragging = true;
                    REQUIRE(ui.hit(run.center()) == None);
                    ui.dragging = false;
                }
            }
            ui.menu = false;
            ui.mode = RegionShot;
            ui.top = false;
            ui.pointer = ui.control(Run).center();
            ui.positionPanel();
            REQUIRE(ui.top && ui.hit(ui.pointer) == None);
            REQUIRE(ui.edges(ui.selection.bottomRight()) == (Qt::RightEdge | Qt::BottomEdge));
            REQUIRE(ui.edges(ui.selection.topLeft()) == (Qt::LeftEdge | Qt::TopEdge));
            REQUIRE(!ui.edges(ui.selection.center()));
        }
    }
    printf("PASS layout  ·  %d placements across 10 sizes, 4 origins, 2 sides, 5 modes\n", states);
}
