// SPDX-License-Identifier: GPL-2.0-or-later
#include "overlay.h"
#include <core/renderviewport.h>
#include <opengl/glshadermanager.h>
#include <opengl/glshader.h>
#include <opengl/gltexture.h>
#include <QPainter>
#include <QPainterPath>
#include <QRegion>

namespace
{
const QColor paper("#fafbff"), secondary("#d3d5de"), accent("#80baff"), red("#ff5c59");

void font(QPainter &p, int size, QFont::Weight weight = QFont::Medium)
{
    QFont f("Noto Sans");
    f.setPixelSize(size);
    f.setWeight(weight);
    f.setHintingPreference(QFont::PreferNoHinting);
    p.setFont(f);
}

void label(QPainter &p, QRectF box, const QString &s, int px = 13, QColor c = paper,
           QFont::Weight weight = QFont::Medium, int alignment = Qt::AlignCenter)
{
    font(p, px, weight);
    p.setPen(c);
    p.drawText(box, alignment | Qt::TextSingleLine, s);
}

QLinearGradient fade(QRectF box, QColor top, QColor bottom)
{
    QLinearGradient g(box.topLeft(), box.bottomLeft());
    g.setColorAt(0, top);
    g.setColorAt(1, bottom);
    return g;
}

void roundBox(QPainter &p, QRectF box, qreal radius, const QBrush &fill, QColor line = Qt::transparent)
{
    p.setBrush(fill);
    p.setPen(line.alpha() ? QPen(line, 1) : QPen(Qt::NoPen));
    p.drawRoundedRect(box.adjusted(.5, .5, -.5, -.5), radius, radius);
}

void surface(QPainter &p, QRectF box, qreal radius, int shadow = 14)
{
    // A soft contact shadow and fine internal highlight keep the surface legible
    // over both light windows and dark backgrounds, without sampling the scene.
    for (int i = shadow; i >= 1; --i) {
        const auto color = QColor(0, 0, 0, qRound((1. - i / double(shadow + 1)) * 150 / shadow));
        roundBox(p, box.adjusted(-i, -i, i, i).translated(0, shadow * .34), radius + i, color);
    }
    roundBox(p, box.adjusted(-1, -1, 1, 1), radius + 1, QColor(0, 0, 0, 105));
    roundBox(p, box, radius, fade(box, QColor(57, 59, 68, 245), QColor(33, 34, 41, 247)),
             QColor(255, 255, 255, 47));
    p.setPen(QPen(QColor(255, 255, 255, 24), 1));
    p.drawLine(box.topLeft() + QPointF(radius, .5), box.topRight() + QPointF(-radius, .5));
}

void stroke(QPainter &p, QColor ink, qreal width = 1.65)
{
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(ink, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
}

void circle(QPainter &p, QPointF center, qreal r, QColor c)
{
    p.setBrush(c);
    p.setPen(Qt::NoPen);
    p.drawEllipse(center, r, r);
}

void checkmark(QPainter &p, QPointF center, QColor c)
{
    p.save();
    p.translate(center);
    stroke(p, c, 1.9);
    p.drawPolyline(QPolygonF{{-4.5, 0}, {-1.6, 3}, {4.5, -3.3}});
    p.restore();
}

QRect pad(QRect r, int margin = 22)
{
    return r.adjusted(-margin, -margin, margin, margin);
}

// Only small UI tiles are rasterized. The live scene is never copied into a selector.
class Layer
{
    const KWin::RenderViewport &vp;
    QRect output;
    KWin::ShaderBinder shader{KWin::ShaderTrait::MapTexture};
    // Adjacent dimming and frame strips can share a single texture for each
    // colour. Discard it before leaving this output's OpenGL context.
    std::unique_ptr<KWin::GLTexture> solidTexture;
    QColor solidColor;

  public:
    Layer(const KWin::RenderViewport &v, QRect o) : vp(v), output(o)
    {
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }
    ~Layer() { glDisable(GL_BLEND); }
    void paint(QRectF r, const QImage &im)
    {
        if (!r.intersects(output) || im.isNull())
            return;
        auto tex = KWin::GLTexture::upload(im);
        render(r, tex.get());
    }
    void render(QRectF r, KWin::GLTexture *tex)
    {
        if (!tex)
            return;
        auto m = vp.projectionMatrix();
        const auto target = KWin::RectF(r).scaled(vp.scale()).rounded();
        m.translate(target.x(), target.y());
        shader.shader()->setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, m);
        tex->setFilter(GL_LINEAR);
        tex->bind();
        tex->render(target.size());
        tex->unbind();
    }
    void solid(QRect r, QColor c)
    {
        if (!output.intersects(r))
            return;
        if (solidColor != c || !solidTexture) {
            QImage im(1, 1, QImage::Format_ARGB32_Premultiplied);
            im.fill(c);
            solidTexture = KWin::GLTexture::upload(im);
            solidColor = c;
        }
        render(r.intersected(output), solidTexture.get());
    }
    void tile(QRect box, auto draw, Overlay::Tile *cache = nullptr, const QString &key = {})
    {
        if (!box.intersects(output))
            return;
        if (cache && cache->box == box && cache->scale == vp.scale() && cache->key == key) {
            paint(box, cache->pixels);
            return;
        }
        // Round both edges in global device coordinates just as KWin does.
        const auto target = KWin::Rect(box).scaled(vp.scale()).rounded();
        QImage im(target.size(), QImage::Format_ARGB32_Premultiplied);
        im.fill(Qt::transparent);
        QPainter p(&im);
        p.translate(-target.x(), -target.y());
        p.scale(vp.scale(), vp.scale());
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
        draw(p);
        p.end();
        if (cache)
            *cache = {im, key, box, vp.scale()};
        paint(box, im);
    }
};

void modeIcon(QPainter &p, QPointF center, int id, QColor ink)
{
    p.save();
    p.translate(center);
    QColor wash = ink;
    wash.setAlpha(28);
    stroke(p, ink);
    if (id == WindowShot) {
        QPainterPath back;
        back.moveTo(-7, -6);
        back.lineTo(-7, -8);
        back.quadTo(-7, -10, -5, -10);
        back.lineTo(10, -10);
        back.quadTo(13, -10, 13, -7);
        back.lineTo(13, 2);
        back.quadTo(13, 5, 10, 5);
        p.drawPath(back);
        p.setBrush(wash);
        p.drawRoundedRect(QRectF(-13, -5, 22, 15), 2.6, 2.6);
        p.drawLine(-12, 0, 8, 0);
        p.drawPoint(-9, -2);
        p.drawPoint(-6, -2);
    } else if (id == ScreenShot || id == RecordDisplay) {
        p.setBrush(wash);
        p.drawRoundedRect(QRectF(-13, -10, 26, 17), 2.75, 2.75);
        p.drawLine(0, 8, 0, 11);
        p.drawLine(-5, 11, 5, 11);
    } else {
        p.fillRect(QRectF(-12, -9, 24, 18), wash);
        for (int i = 0; i < 2; ++i) {
            QPainterPath corner;
            corner.moveTo(-12, -5);
            corner.lineTo(-12, -7);
            corner.quadTo(-12, -9, -10, -9);
            corner.lineTo(-8, -9);
            corner.moveTo(8, -9);
            corner.lineTo(10, -9);
            corner.quadTo(12, -9, 12, -7);
            corner.lineTo(12, -5);
            p.drawPath(corner);
            p.drawLine(-4, -9, -2, -9);
            p.drawLine(2, -9, 4, -9);
            p.drawLine(-12, -1, -12, 1);
            p.rotate(180);
        }
    }
    if (id >= RecordDisplay) {
        circle(p, {10, 7}, 6.6, QColor("#303139"));
        circle(p, {10, 7}, 4.75, red);
    }
    p.restore();
}

void camera(QPainter &p, QPointF center, QColor ink)
{
    p.save();
    p.translate(center);
    stroke(p, ink, 1.5);
    QPainterPath path;
    path.moveTo(-5, -4);
    path.lineTo(-3.5, -4);
    path.lineTo(-2, -6);
    path.lineTo(2, -6);
    path.lineTo(3.5, -4);
    path.lineTo(5, -4);
    path.quadTo(8, -4, 8, -1);
    path.lineTo(8, 3);
    path.quadTo(8, 6, 5, 6);
    path.lineTo(-5, 6);
    path.quadTo(-8, 6, -8, 3);
    path.lineTo(-8, -1);
    path.quadTo(-8, -4, -5, -4);
    p.drawPath(path);
    p.drawEllipse(QPointF(0, 1), 2.7, 2.7);
    p.restore();
}

void audioIcon(QPainter &p, QPointF center, int audio, QColor ink)
{
    p.save();
    p.translate(center);
    stroke(p, ink, 1.6);
    if (audio == 1) {
        p.drawRoundedRect(QRectF(-3, -8, 6, 11), 3, 3);
        p.drawArc(QRectF(-6, -6, 12, 12), 180 * 16, 180 * 16);
        p.drawLine(0, 6, 0, 9);
    } else {
        p.drawPolygon(QPolygonF{{-8, -2.5}, {-5, -2.5}, {-1, -6}, {-1, 6}, {-5, 2.5}, {-8, 2.5}});
        if (!audio) {
            p.drawLine(3, -2, 7, 2);
            p.drawLine(3, 2, 7, -2);
        } else {
            p.drawArc(QRectF(-3, -4, 7, 8), -48 * 16, 96 * 16);
            p.drawArc(QRectF(-6, -7, 14, 14), -48 * 16, 96 * 16);
        }
    }
    p.restore();
}

QString dimensions(QRect r)
{
    return QString("%1 × %2").arg(r.width()).arg(r.height());
}

void toolbar(Layer &layer, const Overlay &ui)
{
    const int hover = ui.hit(ui.pointer);
    const auto bar = ui.control(Background);
    const bool small = ui.compact();
    const auto key = QString("%1 %2 %3 %4 %5 %6 %7")
                         .arg(ui.mode)
                         .arg(hover)
                         .arg(ui.pressed)
                         .arg(ui.menu)
                         .arg(ui.audio)
                         .arg(ui.selection.width())
                         .arg(ui.selection.height());
    auto box = [&](int id) { return QRectF(ui.control(id)); };
    layer.tile(
        pad(bar),
        [&](QPainter &p) {
            surface(p, bar, 19);
            auto separator = [&](int left, int right) {
                const qreal x = qFloor((box(left).right() + box(right).left()) / 2.) + .5;
                p.fillRect(QRectF(x, bar.y() + 15, 1, 34), QColor(255, 255, 255, 46));
            };
            separator(Close, ScreenShot);
            separator(RegionShot, RecordDisplay);
            separator(RecordRegion, Sound);
            const auto close = box(Close).center();
            const QColor closeColor =
                hover == Close ? (ui.pressed == Close ? QColor("#d94647") : red) : QColor(255, 255, 255, 36);
            circle(p, close, 11.5, closeColor);
            p.save();
            p.translate(close);
            stroke(p, paper, 1.7);
            p.drawLine(QPointF(-3.75, -3.75), QPointF(3.75, 3.75));
            p.drawLine(QPointF(-3.75, 3.75), QPointF(3.75, -3.75));
            p.restore();

            for (int id = ScreenShot; id <= RecordRegion; ++id) {
                const bool hot = id == hover;
                const bool selected = id == ui.mode;
                const bool down = hot && ui.pressed == id;
                const auto r = box(id);
                if (selected) {
                    roundBox(p, r, 12, fade(r, QColor(110, 174, 255, hot ? 105 : 83), QColor(75, 143, 242, 65)),
                             QColor(155, 205, 255, 93));
                } else if (hot)
                    roundBox(p, r, 12, QColor(255, 255, 255, down ? 54 : 26));
                p.save();
                p.translate(r.center());
                const qreal scale = qMin(1., r.width() / 34.) * (down ? .91 : 1.);
                p.scale(scale, scale);
                modeIcon(p, {}, id, selected ? QColor("#b1dbff") : hot ? paper : QColor("#ececf1"));
                p.restore();
            }
            const auto option = box(Sound);
            if (ui.video()) {
                if (hover == Sound || ui.menu)
                    roundBox(p, option, 12, QColor(255, 255, 255, ui.menu ? 38 : 25));
                const auto center = option.center();
                audioIcon(p, {small ? center.x() - 6 : option.x() + 16, center.y()}, ui.audio, paper);
                if (!small)
                    label(p, option.adjusted(24, 0, -17, 0), QStringList{"Off", "Mic", "System"}[ui.audio], 13);
                stroke(p, secondary, 1.6);
                const QPointF v(option.right() - 12, center.y());
                const int d = ui.menu ? -2 : 2;
                p.drawPolyline(QPolygonF{v + QPointF(-4, -d), v + QPointF(0, d), v + QPointF(4, -d)});
            } else if (!small) {
                auto info = ui.region()             ? dimensions(ui.selection)
                            : ui.mode == WindowShot ? (ui.valid() ? QString("Window") : QString("Pick window"))
                                                    : QString("Full screen");
                label(p, option, info, 13, secondary);
            } else {
                if (ui.valid()) {
                    label(p, option.adjusted(0, 0, 0, -15), QString::number(ui.selection.width()), 11,
                          secondary);
                    label(p, option.adjusted(0, 15, 0, 0), QString("× %1").arg(ui.selection.height()), 11,
                          secondary);
                } else
                    label(p, option, "Pick", 11, secondary);
            }

            const auto run = box(Run);
            const bool hot = hover == Run;
            const QColor a = ui.video() ? QColor("#ff7068") : QColor("#489cff");
            const QColor b = ui.video() ? QColor("#df3e43") : QColor("#176eeb");
            const int tint = hot ? (ui.pressed == Run ? 84 : 110) : 100;
            roundBox(p, run, 12,
                     ui.valid() ? QBrush(fade(run, a.lighter(tint), b.lighter(tint)))
                                : QBrush(QColor(255, 255, 255, 21)),
                     QColor(255, 255, 255, 48));
            const auto ink = ui.valid() ? QColor(Qt::white) : QColor(255, 255, 255, 125);
            const auto glyph = small ? run.center() : run.center() - QPointF(ui.video() ? 30 : 32, 0);
            if (ui.video())
                circle(p, glyph, 5.25, ink);
            else
                camera(p, glyph, ink);
            if (!small)
                label(p, run.adjusted(20, 0, 0, 0), ui.video() ? "Record" : "Capture", 14, ink,
                      QFont::DemiBold);
        },
        &ui.toolbar, key);

    if (ui.menu) {
        const auto popup = ui.control(AudioMenu);
        layer.tile(pad(popup), [&](QPainter &p) {
            surface(p, popup, 16);
            for (int i = 0; i < 3; ++i) {
                auto r = box(AudioOff + i);
                if (i == ui.menuFocus)
                    roundBox(p, r, 10, QColor(255, 255, 255, 28));
                audioIcon(p, {r.x() + 19, r.center().y()}, i, paper);
                label(p, r.adjusted(39, 0, -26, 0), QStringList{"No audio", "Microphone", "System audio"}[i],
                      13, paper, QFont::Medium, Qt::AlignVCenter | Qt::AlignLeft);
                if (ui.audio == i)
                    checkmark(p, {r.right() - 17, r.center().y()}, accent);
            }
        });
    } else if (ui.tooltip >= 0 && ui.tooltip <= Run && ui.tooltip == hover) {
        const QString hint = QStringList{
            "Capture entire screen", "Capture a window",
            "Capture an area",       "Record entire screen",
            "Record an area",        "Cancel   ·   Esc",
            "Audio source   ·   A",  ui.video() ? "Record   ·   Enter" : "Capture   ·   Enter"}[hover];
        QFont f("Noto Sans");
        f.setPixelSize(12);
        f.setWeight(QFont::Medium);
        const int width = QFontMetrics(f).horizontalAdvance(hint) + 28;
        QRect rect(0, ui.top ? bar.bottom() + 15 : bar.top() - 44, width, 32);
        rect.moveLeft(qBound(ui.host.left() + 8, ui.control(hover).center().x() - width / 2,
                             ui.host.right() - width - 8));
        layer.tile(pad(rect, 12), [&](QPainter &p) {
            surface(p, rect, 10, 7);
            label(p, rect, hint, 12);
        });
    }
}

void selection(Layer &layer, const Overlay &ui, const QRect &screen)
{
    const auto box = ui.selection;
    for (const QRect &r : QRegion(screen).subtracted(box))
        layer.solid(r, QColor(8, 10, 19, 119));
    if (box.isEmpty())
        return;
    for (const auto &r : QRegion(pad(box, 2)).subtracted(pad(box, 1)))
        layer.solid(r, QColor(0, 0, 0, 110));
    const QColor edge = ui.mode == WindowShot ? QColor("#83bdff") : paper;
    for (const auto &r : QRegion(pad(box, 1)).subtracted(pad(box, -1)))
        layer.solid(r, edge);
    if (!ui.region() || !ui.panel || ui.dragging)
        return;
    // The full edge can be grabbed. Omit middle grips on very small selections.
    const int w = box.width(), h = box.height();
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            if ((i == 1 && j == 1) || (i == 1 && w < 54) || (j == 1 && h < 54))
                continue;
            const QPoint point = box.topLeft() + QPoint(i * w / 2, j * h / 2);
            layer.tile(QRect(point - QPoint(8, 8), QSize(16, 16)), [&](QPainter &p) {
                circle(p, point + QPointF(0, 1), 6, QColor(0, 0, 0, 65));
                circle(p, point, 5.2, QColor(0, 0, 0, 74));
                circle(p, point, 4.35, paper);
            });
        }
}

void readout(Layer &layer, const Overlay &ui, const QRect &screen)
{
    if (!screen.contains(ui.pointer))
        return;
    if (ui.region() && (ui.dragging || !ui.panel)) {
        const QString value = ui.selection.isEmpty() ? QString("%1, %2").arg(ui.pointer.x()).arg(ui.pointer.y())
                                                     : dimensions(ui.selection);
        QFont f("Noto Sans");
        f.setWeight(QFont::DemiBold);
        f.setPixelSize(13);
        const int width = QFontMetrics(f).horizontalAdvance(value) + 28;
        QRect box(ui.pointer + QPoint(21, 22), QSize(width, 32));
        if (box.right() > screen.right() - 8)
            box.moveRight(ui.pointer.x() - 21);
        if (box.bottom() > screen.bottom() - 8)
            box.moveBottom(ui.pointer.y() - 21);
        layer.tile(
            pad(box, 12),
            [&](QPainter &p) {
                surface(p, box, 10, 7);
                label(p, box, value, 13, paper, QFont::DemiBold);
            },
            &ui.marker, value);
    }
    if (ui.panel || ui.dragging || screen != ui.host)
        return;
    const bool window = ui.mode == WindowShot;
    const bool narrow = screen.width() < 410;
    const int width = narrow ? 280 : 387;
    QRect tip(screen.center().x() - width / 2, screen.bottom() - 76, width, 42);
    if (pad(tip, 68).contains(ui.pointer))
        tip.moveTop(screen.top() + 34);
    layer.tile(
        pad(tip),
        [&](QPainter &p) {
            surface(p, tip, 15);
            const auto center = tip.y() + 21;
            label(p, QRect(tip.x() + 10, tip.y(), 124, 42), window ? "Click a window" : "Drag to select", 13,
                  paper, QFont::DemiBold);
            p.fillRect(tip.x() + 139, center - 9, 1, 18, QColor(255, 255, 255, 43));
            auto key = [&](int x, int w, QString text) {
                QRect r(tip.x() + x, center - 11, w, 22);
                roundBox(p, r, 5, QColor(255, 255, 255, 20), QColor(255, 255, 255, 43));
                label(p, r, text, 11, paper, QFont::DemiBold);
            };
            key(153, 47, "Space");
            label(p, QRect(tip.x() + 200, tip.y(), 65, 42), window ? "Area" : "Window", 12, secondary);
            if (!narrow) {
                key(277, 36, "Esc");
                label(p, QRect(tip.x() + 313, tip.y(), 62, 42), "Cancel", 12, secondary);
            }
        },
        &ui.toolbar, window ? "window" : "area");
}

void pointer(Layer &layer, const Overlay &ui)
{
    if (!ui.drawPointer)
        return;
    if (ui.shape() != Qt::CrossCursor && !ui.sprite.isNull()) {
        layer.paint(ui.cursorBox(), ui.sprite);
        return;
    }
    layer.tile(ui.cursorBox().toAlignedRect(), [&](QPainter &p) {
        p.translate(ui.pointer);
        if (ui.shape() != Qt::CrossCursor) {
            // Fallback for an incomplete or unavailable system cursor theme.
            stroke(p, QColor("#15151a"), 1.6);
            p.setBrush(Qt::white);
            p.drawPolygon(QPolygonF{{0, 0}, {.4, 19}, {5, 14}, {9, 22}, {12, 20}, {8, 12}, {15, 12}});
            return;
        }
        p.translate(.5, .5);
        for (auto width : {3.4, 1.45}) {
            stroke(p, width > 2 ? QColor(0, 0, 0, 220) : QColor(Qt::white), width);
            for (int i = 0; i < 4; ++i) {
                p.drawLine(4, 0, 14, 0);
                p.rotate(90);
            }
        }
        circle(p, {}, 1.6, QColor(0, 0, 0, 205));
        circle(p, {}, .9, Qt::white);
    });
}

void recordingBadge(Layer &layer, const Overlay &ui)
{
    auto r = ui.badge();
    const bool hot = r.contains(ui.pointer) && !ui.finishing;
    const auto time =
        ui.finishing ? QString("Saving…")
        : ui.seconds < 0
            ? QString("Starting…")
            : QString("%1:%2").arg(ui.seconds / 60, 2, 10, QChar('0')).arg(ui.seconds % 60, 2, 10, QChar('0'));
    layer.tile(
        pad(r),
        [&](QPainter &p) {
            surface(p, r, 22);
            const QPointF c = r.topLeft() + QPointF(24, 22);
            circle(p, c, 14, hot ? QColor("#e73a43") : QColor(255, 90, 90, 44));
            roundBox(p, {c - QPointF(6, 6), QSizeF(12, 12)}, 2.5, hot ? paper : red);
            label(p, r.adjusted(34, 0, 0, 0), hot ? "Stop" : time, ui.seconds < 0 || ui.finishing ? 13 : 15,
                  paper, QFont::DemiBold);
        },
        &ui.message, time + QString::number(hot));
}

void previewCard(Layer &layer, const Overlay &ui)
{
    const auto r = ui.card();
    const bool hot = r.contains(ui.pointer);
    layer.tile(
        pad(r),
        [&](QPainter &p) {
            surface(p, r, 17);
            if (ui.preview.isNull()) {
                label(p, r, ui.status, 13);
                return;
            }
            const QRect area = r.adjusted(7, 7, -7, -43);
            QPainterPath clip;
            clip.addRoundedRect(area, 11, 11);
            p.save();
            p.setClipPath(clip);
            p.fillRect(area, QColor("#15161c"));
            QRect fit({}, ui.preview.size().scaled(area.size(), Qt::KeepAspectRatio));
            fit.moveCenter(area.center());
            p.drawImage(fit, ui.preview);
            p.restore();
            roundBox(p, area, 11, Qt::NoBrush, QColor(255, 255, 255, 38));
            const int y = r.bottom() - 20;
            const QPointF statusMark(r.x() + 22, y);
            if (ui.status == "Saved only") {
                circle(p, statusMark, 8, QColor("#ffd283"));
                label(p, QRectF(statusMark - QPointF(7, 8), QSizeF(14, 16)), "!", 12, QColor("#382409"),
                      QFont::Bold);
            } else {
                circle(p, statusMark, 8, QColor("#86e0bf"));
                checkmark(p, statusMark, QColor("#162921"));
            }
            label(p, {r.x() + 37., y - 15., 131., 30.}, ui.status, 12, paper, QFont::Medium,
                  Qt::AlignVCenter | Qt::AlignLeft);
            QRect edit(r.right() - 64, y - 13, 54, 26);
            roundBox(p, edit, 9, hot ? QColor("#257dec") : QColor(255, 255, 255, 25));
            label(p, edit, "Edit", 12, hot ? paper : accent, QFont::DemiBold);
        },
        &ui.message, ui.status + QString::number(ui.preview.cacheKey()) + QString::number(hot));
}
} // namespace

void Overlay::draw(const KWin::RenderViewport &vp, const QRect &screen) const
{
    Layer layer(vp, screen);
    if (recording)
        recordingBadge(layer, *this);
    else if (!status.isEmpty())
        previewCard(layer, *this);
    else if (selecting) {
        ::selection(layer, *this, screen);
        readout(layer, *this, screen);
        if (panel && !dragging)
            ::toolbar(layer, *this);
    }
    // This must stay last, including over menu items, hover tips and the stop button.
    ::pointer(layer, *this);
}
