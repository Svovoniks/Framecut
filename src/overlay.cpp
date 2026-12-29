// SPDX-License-Identifier: GPL-2.0-or-later
#include "overlay.h"
#include <core/renderviewport.h>
#ifdef FRAMECUT_KWIN_6_3
#include <core/pixelgrid.h>
#include <effect/globals.h>
#endif
#include <opengl/glshadermanager.h>
#include <opengl/glshader.h>
#include <opengl/gltexture.h>
#include <opengl/glframebuffer.h>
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

// Only small UI tiles are rasterized.
class Layer
{
    const KWin::RenderTarget &rt;
    const KWin::RenderViewport &vp;
    QRect output;
    const ScreenRegion &damage;
    KWin::ShaderBinder shader{KWin::ShaderTrait::MapTexture};
    // Adjacent dimming and frame strips can share a single texture for each
    // colour. Discard it before leaving this output's OpenGL context.
    std::unique_ptr<KWin::GLTexture> solidTexture;
    QColor solidColor;

    ScreenRect scaled(const QRectF &rect) const
    {
#ifdef FRAMECUT_KWIN_6_3
        return KWin::snapToPixelGrid(KWin::scaledRect(rect, vp.scale()));
#else
        return ScreenRectF(rect).scaled(vp.scale()).rounded();
#endif
    }
    static ScreenRegion fullRegion()
    {
#ifdef FRAMECUT_KWIN_6_3
        return KWin::infiniteRegion();
#else
        return ScreenRegion::infinite();
#endif
    }

  public:
    Layer(const KWin::RenderTarget &target, const KWin::RenderViewport &v, QRect o, const ScreenRegion &region)
        : rt(target), vp(v), output(o), damage(region)
    {
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }
    ~Layer() { glDisable(GL_BLEND); }
    void paint(QRectF r, const QImage &im)
    {
        if (!r.intersects(output) || im.isNull())
            return;
        // A reused buffer already has the previous shadow outside the painted
        // region. Blending it again there makes its opacity depend on buffer age.
#ifdef FRAMECUT_KWIN_6_3
        // KWin 6.3 reports damage in global logical coordinates. Clip before
        // scaling so adjacent pieces meet on the same device pixel.
        const auto device = scaled(r);
        QRegion clipped;
        for (const QRect &part : damage.intersected(r.toAlignedRect()))
            clipped += scaled(part);
        if (clipped.isEmpty())
            return;
        const bool complete = clipped == device;
#else
        const auto device = vp.mapToDeviceCoordinates(ScreenRectF(r)).rounded();
        if (!damage.intersects(device))
            return;
        const bool complete = damage.contains(device);
#endif
        auto tex = KWin::GLTexture::upload(im);
        if (!tex)
            return;
        if (complete) {
            render(r, tex.get());
            return;
        }
#ifndef FRAMECUT_KWIN_6_3
        const auto intersection = damage.intersected(device);
        const auto clipped = intersection.rects();
#endif
        const auto target = scaled(r);
        const qreal sx = qreal(im.width()) / device.width(), sy = qreal(im.height()) / device.height();
        tex->setFilter(GL_LINEAR);
        tex->bind();
        for (const auto &part : clipped) {
            const QPoint offset = part.topLeft() - device.topLeft();
            auto m = vp.projectionMatrix();
            m.translate(target.x() + offset.x(), target.y() + offset.y());
            shader.shader()->setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, m);
            const ScreenRectF source(offset.x() * sx, offset.y() * sy, part.width() * sx, part.height() * sy);
            tex->render(source, fullRegion(), part.size());
        }
        tex->unbind();
    }
    void render(QRectF r, KWin::GLTexture *tex, bool nativeSize = false)
    {
        if (!tex)
            return;
        auto m = vp.projectionMatrix();
        const auto target = scaled(r);
        m.translate(target.x(), target.y());
        shader.shader()->setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, m);
        tex->setFilter(GL_LINEAR);
        tex->bind();
        tex->render(nativeSize ? tex->size() : target.size());
        tex->unbind();
    }
    // Only the modal selector repaints the whole output. Downsample its two
    // small backdrops on the GPU and discard them before leaving this frame.
    void frost(QRect box, int radius)
    {
        if (!output.contains(box) || epoxy_gl_version() < 30)
            return;
        const QSize size = box.size() / 2;
        auto tex = KWin::GLTexture::allocate(GL_RGBA8, size, 4);
        if (!tex)
            return;
        KWin::GLFramebuffer fbo(tex.get());
        if (!fbo.valid() || !fbo.blitFromRenderTarget(rt, vp, ScreenRect(box), ScreenRect(QPoint(), size)))
            return;
        tex->setFilter(GL_LINEAR);
        tex->setWrapMode(GL_CLAMP_TO_EDGE);
        tex->bind();
        tex->generateMipmaps();
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 3);

        const auto dest = scaled(box);
        QPainterPath clip;
        clip.addRoundedRect(QRectF(QPoint(), dest.size()).adjusted(1, 1, -1, -1), radius * vp.scale(),
                            radius * vp.scale());
        const QRegion bands(clip.toFillPolygon().toPolygon());
        const qreal sx = qreal(size.width()) / dest.width(), sy = qreal(size.height()) / dest.height();
        for (const auto &band : bands) {
            auto m = vp.projectionMatrix();
            m.translate(dest.x() + band.x(), dest.y() + band.y());
            shader.shader()->setUniform(KWin::GLShader::Mat4Uniform::ModelViewProjectionMatrix, m);
            tex->render(ScreenRectF(band.x() * sx, band.y() * sy, band.width() * sx, band.height() * sy),
                        fullRegion(), band.size());
        }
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
        const auto target = scaled(box);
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
    stroke(p, ink, 1.6);
    if (id == WindowShot || id == RecordWindow) {
        p.drawRoundedRect(QRectF(-12.5, -9.5, 25, 19), 3.5, 3.5);
        for (int i = 0; i < 3; ++i)
            circle(p, {-8.5 + 3 * i, -5.5}, .95, ink);
    } else if (id == ScreenShot || id == RecordDisplay) {
        p.drawRoundedRect(QRectF(-13, -9.5, 26, 19), 3, 3);
        p.drawLine(QPointF(-12.5, 5.5), QPointF(12.5, 5.5));
    } else {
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
        circle(p, {11, 8}, 6.5, QColor("#515156"));
        stroke(p, ink, 1.2);
        p.drawEllipse(QPointF(11, 8), 5, 5);
        circle(p, {11, 8}, 3.25, ink);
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

void glass(QPainter &p, QRectF box, int radius)
{
    p.save();
    QPainterPath edge;
    edge.addRect(box.adjusted(-22, -22, 22, 22));
    edge.addRoundedRect(box, radius, radius);
    p.setClipPath(edge);
    for (int i = 15; i > 0; --i)
        roundBox(p, box.adjusted(-i, -i, i, i).translated(0, 5), radius + i, QColor(0, 0, 0, 16 - i));
    roundBox(p, box.adjusted(-1, -1, 1, 1), radius + 1, QColor(0, 0, 0, 85));
    p.restore();
    roundBox(p, box, radius, fade(box, QColor(75, 76, 80, 196), QColor(58, 59, 63, 205)),
             QColor(255, 255, 255, 64));
    p.fillRect(QRectF(box.left() + radius, box.top(), box.width() - 2 * radius, 1), QColor(255, 255, 255, 33));
}

void optionsMenu(Layer &layer, const Overlay &ui)
{
    const auto popup = ui.popup;
    layer.frost(popup, 14);
    layer.tile(
        pad(popup),
        [&](QPainter &p) {
            glass(p, popup, 14);
            p.setClipRect(popup.adjusted(0, 5, 0, -5));
            for (int i = 0; i < ui.items.size(); ++i) {
                const auto &item = ui.items.at(i);
                const QRectF r = ui.row(item);
                const auto text = r.adjusted(26, 0, -8, 0);
                const int align = Qt::AlignVCenter | Qt::AlignLeft;
                if (!item.heading.isEmpty()) {
                    if (i)
                        p.fillRect(QRectF(text.left(), r.y() - 29, text.width(), 1), QColor(255, 255, 255, 42));
                    label(p, text.translated(0, -24), item.heading, 12, QColor(255, 255, 255, 164),
                          QFont::DemiBold, align);
                }
                if (i == ui.menuFocus)
                    roundBox(p, r, 6, QColor("#2275df"));
                if (ui.checked(item.id))
                    checkmark(p, {r.x() + 12, r.center().y()}, Qt::white);
                label(p, text, item.label, 14, paper, QFont::Medium, align);
            }
            if (ui.maxScroll) {
                const qreal height = popup.height() - 26;
                const qreal scale = height / (height + ui.maxScroll);
                roundBox(p, {popup.right() - 4., popup.y() + 13. + ui.scroll * scale, 4., height * scale}, 2,
                         QColor(255, 255, 255, 118));
            }
        },
        &ui.menuTile, QString("%1 %2").arg(ui.menuFocus).arg(ui.scroll));
}

void toolbar(Layer &layer, const Overlay &ui)
{
    const int hover = ui.hit(ui.pointer);
    const auto bar = ui.control(Background);
    const bool small = ui.compact();
    const auto key = QString("%1 %2 %3 %4 %5 %6")
                         .arg(ui.mode)
                         .arg(hover <= Run ? hover : int(None))
                         .arg(ui.pressed <= Run ? ui.pressed : int(None))
                         .arg(ui.menu)
                         .arg(ui.audio)
                         .arg(ui.valid());
    auto box = [&](int id) { return QRectF(ui.control(id)); };
    layer.frost(bar, 15);
    layer.tile(
        pad(bar),
        [&](QPainter &p) {
            glass(p, bar, 15);
            auto separator = [&](int left, int right) {
                const qreal x = qFloor((box(left).right() + box(right).left()) / 2.);
                p.fillRect(QRectF(x, bar.y() + 14, 1, 26), QColor(255, 255, 255, 48));
            };
            separator(Close, ScreenShot);
            separator(RegionShot, RecordDisplay);
            separator(RecordRegion, Options);
            separator(Options, Run);
            const auto close = box(Close).center();
            circle(p, close, 9.5, QColor(255, 255, 255, hover == Close ? 85 : 46));
            p.save();
            p.translate(close);
            stroke(p, paper, 1.6);
            p.drawLine(QPointF(-3.25, -3.25), QPointF(3.25, 3.25));
            p.drawLine(QPointF(-3.25, 3.25), QPointF(3.25, -3.25));
            p.restore();

            for (const auto id : modeOrder) {
                const bool hot = id == hover;
                const bool selected = id == ui.mode;
                const bool down = hot && ui.pressed == id;
                const auto r = box(id);
                if (selected)
                    roundBox(p, r, 9, QColor(255, 255, 255, hot ? 68 : 51), QColor(255, 255, 255, 16));
                else if (hot)
                    roundBox(p, r, 9, QColor(255, 255, 255, down ? 54 : 26));
                p.save();
                p.translate(r.center());
                const qreal scale = qMin(1., r.width() / 36.) * (down ? .91 : 1.);
                p.scale(scale, scale);
                modeIcon(p, {}, id, selected || hot ? paper : QColor("#e0e0e5"));
                p.restore();
            }
            const auto settings = box(Options);
            if (hover == Options || ui.menu != None)
                roundBox(p, settings, 9, QColor(255, 255, 255, ui.menu != None ? 36 : 24));
            const bool audio = !small && ui.video() && ui.audio;
            const bool narrow = settings.width() < 75;
            const auto center = settings.center();
            if (audio)
                audioIcon(p, center - QPointF(38, 0), ui.audio, paper);
            const QPointF v = center + QPointF(narrow ? 14 : audio ? 40 : 31, 0);
            label(p, settings.adjusted(audio ? 19 : 0, 0, -16, 0), narrow ? "•••" : "Options", 14);
            stroke(p, paper, 1.6);
            p.drawPolyline(QPolygonF{v + QPointF(-3.5, -1.5), v + QPointF(0, 2), v + QPointF(3.5, -1.5)});

            const auto run = box(Run);
            if (hover == Run && ui.valid())
                roundBox(p, run, 9, QColor(255, 255, 255, ui.pressed == Run ? 55 : 26));
            const auto ink = ui.valid() ? paper : QColor(255, 255, 255, 125);
            if (!small)
                label(p, run, ui.video() ? "Record" : "Capture", 14, ink, QFont::DemiBold);
            else if (ui.video())
                circle(p, run.center(), 5.25, ink);
            else
                camera(p, run.center(), ink);
        },
        &ui.toolbar, key);

    if (ui.menu != None) {
        optionsMenu(layer, ui);
    } else if (ui.tooltip >= 0 && ui.tooltip <= Run && ui.tooltip == hover) {
        const QString hint = QStringList{"Capture entire screen",
                                         "Capture a window",
                                         "Capture an area",
                                         "Record entire screen",
                                         "Record an area",
                                         "Record a window",
                                         "Cancel   ·   Esc",
                                         "Options   ·   O",
                                         ui.video() ? "Record   ·   Enter" : "Capture   ·   Enter"}[hover];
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
    const QColor edge = ui.window() ? QColor("#83bdff") : paper;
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
    const bool window = ui.window();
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
    const bool hot = r.contains(ui.pointer) && !ui.finishing && !ui.badgeMoved;
    const auto time =
        ui.finishing ? QString("Saving…")
        : ui.seconds < 0
            ? QString("Starting…")
            : QString("%1:%2").arg(ui.seconds / 60, 2, 10, QChar('0')).arg(ui.seconds % 60, 2, 10, QChar('0'));
    layer.tile(
        pad(r),
        [&](QPainter &p) {
            surface(p, r, 22);
            const QPointF c = r.topLeft() + QPointF(23, 22);
            circle(p, c, 14, hot ? QColor("#e73a43") : QColor(255, 90, 90, 44));
            roundBox(p, {c - QPointF(6, 6), QSizeF(12, 12)}, 2.5, hot ? paper : red);
            label(p, r.adjusted(37, 0, -23, 0), hot ? "Stop" : time, ui.seconds < 0 || ui.finishing ? 13 : 15,
                  paper, QFont::DemiBold);
            for (int i : {-1, 0, 1})
                for (int x : {17, 22})
                    circle(p, QPointF(r.right() - x, c.y() + i * 5), 1.25, secondary);
        },
        &ui.message, time + QString::number(hot));
}

void previewCard(Layer &layer, const Overlay &ui)
{
    const auto r = ui.card();
    const bool hot = r.contains(ui.pointer);
    const auto action = ui.cardAction();
    const bool buttonHot = ui.videoNotice ? action.contains(ui.pointer) : hot;
    layer.tile(
        pad(r),
        [&](QPainter &p) {
            surface(p, r, 17);
            if (ui.preview.isNull() && !ui.videoNotice) {
                label(p, r, ui.status, 13);
                return;
            }
            if (!ui.preview.isNull()) {
                const QRect area = r.adjusted(7, 7, -7, -43);
                QPainterPath clip;
                clip.addRoundedRect(area, 11, 11);
                p.save();
                p.setClipPath(clip);
                p.fillRect(area, QColor("#15161c"));
                QRect fit({}, ui.preview.size().scaled(area.size(), Qt::KeepAspectRatio));
                fit.moveCenter(area.center());
                p.drawImage(fit, ui.preview);
                if (ui.videoNotice) {
                    p.translate(area.center());
                    circle(p, {}, 19, QColor(0, 0, 0, hot && !buttonHot ? 190 : 140));
                    p.setBrush(paper);
                    p.drawPolygon(QPolygonF{{-5, -8}, {8, 0}, {-5, 8}});
                }
                p.restore();
                roundBox(p, area, 11, Qt::NoBrush, QColor(255, 255, 255, 38));
            }
            const int y = action.y() + action.height() / 2;
            const QPointF statusMark(r.x() + 22, y);
            if (ui.status == "Saved only" || ui.status == "Copy failed") {
                circle(p, statusMark, 8, QColor("#ffd283"));
                label(p, QRectF(statusMark - QPointF(7, 8), QSizeF(14, 16)), "!", 12, QColor("#382409"),
                      QFont::Bold);
            } else {
                circle(p, statusMark, 8, QColor("#86e0bf"));
                checkmark(p, statusMark, QColor("#162921"));
            }
            label(p, {r.x() + 37., y - 15., action.x() - r.x() - 40., 30.}, ui.status, 12, paper, QFont::Medium,
                  Qt::AlignVCenter | Qt::AlignLeft);
            roundBox(p, action, 9, buttonHot ? QColor("#257dec") : QColor(255, 255, 255, 25));
            const auto button = ui.videoNotice ? "Show in folder" : "Edit";
            label(p, action, button, 12, buttonHot ? paper : accent, QFont::DemiBold);
        },
        &ui.message,
        ui.status + QString::number(ui.preview.cacheKey()) + QString::number(hot) + QString::number(buttonHot));
}
} // namespace

void Overlay::draw(const KWin::RenderTarget &rt, const KWin::RenderViewport &vp, const QRect &screen,
                   const ScreenRegion &damage, KWin::GLTexture *background) const
{
    Layer layer(rt, vp, screen, damage);
    if (background) {
        glDisable(GL_BLEND);
        layer.render(screen, background, true);
        glEnable(GL_BLEND);
    }
    if (remaining) {
        const auto r = badge();
        layer.tile(pad(r), [&](QPainter &p) {
            surface(p, r, 22);
            const auto c = r.topLeft() + QPointF(23, 22);
            circle(p, c, 11, r.contains(pointer) ? red : QColor(255, 255, 255, 50));
            stroke(p, paper);
            p.drawLine(c - QPointF(4, 4), c + QPointF(4, 4));
            p.drawLine(c - QPointF(-4, 4), c + QPointF(-4, 4));
            label(p, r.adjusted(30, 0, -4, 0),
                  QString(video() ? "Record in %1" : "Capture in %1").arg(remaining));
        });
    } else if (recording) {
        for (const auto &click : clicks)
            layer.tile(click.bounds().intersected(clickArea), [&](QPainter &p) { click.paint(p); });
        if (!badge().isEmpty())
            recordingBadge(layer, *this);
    } else if (!status.isEmpty())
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
