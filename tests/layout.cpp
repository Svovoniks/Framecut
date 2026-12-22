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
                REQUIRE(ui.control(RecordDisplay).right() < ui.control(RecordWindow).left());
                REQUIRE(ui.control(RecordWindow).right() < ui.control(RecordRegion).left());
                for (int mode = ScreenShot; mode < ModeCount; ++mode) {
                    ui.mode = Mode(mode);
                    ui.openMenu(None);
                    ++states;
                    REQUIRE(bar == ui.control(Background));
                    REQUIRE(run == ui.control(Run));
                    for (int id = ScreenShot; id <= Run; ++id) {
                        auto b = ui.control(id);
                        REQUIRE(bar.contains(b));
                        REQUIRE(b.center().y() == bar.center().y());
                        REQUIRE(b.width() >= 26 && b.height() >= 34);
                        for (auto pt : {b.center(), b.topLeft(), b.bottomRight(), b.topRight(), b.bottomLeft()})
                            REQUIRE(ui.hit(pt) == id);
                        for (int j = id + 1; j <= Run; ++j)
                            REQUIRE(!b.intersects(ui.control(j)));
                    }
                    for (auto menu : {OptionsMenu, AudioMenu}) {
                        if (menu == AudioMenu && !ui.video())
                            continue;
                        ui.openMenu(menu);
                        REQUIRE(ui.host.contains(ui.popup));
                        REQUIRE(!ui.popup.intersects(bar));
                        REQUIRE(ui.items.size() == (menu == AudioMenu ? 3 : ui.video() ? 15 : 12));
                        REQUIRE((ui.itemAt(SaveClipboard) >= 0) == !ui.video());
                        REQUIRE((ui.itemAt(CopyShots) >= 0) == !ui.video());
                        REQUIRE(ui.checked(SaveDefault) && !ui.checked(SaveClipboard));
                        REQUIRE((ui.itemAt(ShowClicks) >= 0) == (menu == OptionsMenu && ui.video()));
                        REQUIRE(!ui.checked(ShowClicks));
                        for (int i = 0; i < ui.items.size(); ++i) {
                            ui.focusItem(i);
                            const auto &item = ui.items.at(i);
                            REQUIRE(ui.hit(ui.row(item).center()) == item.id);
                            REQUIRE(ui.popup.contains(ui.row(item)));
                            REQUIRE(ui.scroll >= 0 && ui.scroll <= ui.maxScroll);
                        }
                        ui.focusItem(0);
                        REQUIRE(ui.scroll == 0);
                    }
                    ui.clipboardOnly = true;
                    ui.openMenu(OptionsMenu);
                    REQUIRE(ui.itemAt(CopyShots) == -1);
                    REQUIRE(ui.checked(SaveClipboard) == !ui.video());
                    REQUIRE(ui.checked(SaveDefault) == ui.video());
                    REQUIRE((ui.itemAt(SaveClipboard) >= 0) == !ui.video());
                    ui.clipboardOnly = false;
                    ui.dragging = true;
                    REQUIRE(ui.hit(run.center()) == None);
                    ui.dragging = false;
                }
            }
            ui.openMenu(None);
            ui.mode = RegionShot;
            ui.top = false;
            ui.pointer = ui.control(Run).center();
            ui.positionPanel();
            REQUIRE(ui.top && ui.hit(ui.pointer) == None);
            REQUIRE(ui.edges(ui.selection.bottomRight()) == (Qt::RightEdge | Qt::BottomEdge));
            REQUIRE(ui.edges(ui.selection.topLeft()) == (Qt::LeftEdge | Qt::TopEdge));
            REQUIRE(!ui.edges(ui.selection.center()));
            ui.moveBadge(origin - QPoint(300, 300), ui.host);
            REQUIRE(ui.badge().topLeft() == ui.host.topLeft());
            ui.moveBadge(ui.host.bottomRight(), ui.host);
            REQUIRE(ui.badge().bottomRight() == ui.host.bottomRight());
            ui.badgeOffset = {};
            const auto corner = ui.badge();
            ui.placeBadgeOutside(corner, {ui.host});
            REQUIRE(ui.host.contains(ui.badge()) && !ui.badge().intersects(corner));
            const auto safe = ui.badge();
            ui.moveBadge(corner.topLeft(), ui.host);
            REQUIRE(ui.badge() == safe);
            ui.badgeExclusion = {};
            ui.placeBadgeOutside(ui.host, {ui.host});
            REQUIRE(ui.badge().isEmpty());
            ui.badgeExclusion = {};
            const QRect other = ui.host.translated(ui.host.width(), 0);
            ui.placeBadgeOutside(ui.host, {ui.host, other});
            REQUIRE(other.contains(ui.badge()));
            ui.videoNotice = true;
            for (auto image : {QImage(), QImage(440, 256, QImage::Format_RGB32)}) {
                ui.preview = image;
                REQUIRE(ui.host.contains(ui.card()));
                REQUIRE(ui.card().contains(ui.cardAction()));
            }
        }
    }
    printf("PASS layout  ·  %d placements across 10 sizes, 4 origins, 2 sides, 6 modes\n", states);
}
