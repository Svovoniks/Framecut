// SPDX-License-Identifier: GPL-2.0-or-later
#include "frozen.h"
#include <core/rendertarget.h>
#include <core/renderviewport.h>
#include <effect/effecthandler.h>
#include <effect/globals.h>
#include <opengl/glframebuffer.h>
#include <QPainter>

using namespace KWin;

FrozenDesktop::~FrozenDesktop()
{
    clear();
}

void FrozenDesktop::clear()
{
    if (frames.empty())
        return;
    if (effects)
        effects->makeOpenGLContextCurrent();
    frames.clear();
}

GLTexture *FrozenDesktop::background(const RenderTarget &rt, const RenderViewport &vp, ScreenOutput *out)
{
    const QRect screen = out->geometry();
    auto [it, inserted] = frames.try_emplace(out, screen, vp.scale(), nullptr);
    auto &frame = it->second;
    if (!inserted && frame.screen == screen && frame.scale == vp.scale())
        return frame.texture.get();
    if (!inserted)
        frame = {screen, vp.scale(), nullptr};

    // Copy the scene after KWin has painted it and before any selector graphics.
    // Keep the copy on the GPU until the user actually requests a screenshot.
    auto texture = GLTexture::allocate(GL_RGBA8, out->pixelSize());
    if (!texture)
        return nullptr;
    GLFramebuffer fbo(texture.get());
    if (fbo.valid() &&
        fbo.blitFromRenderTarget(rt, vp, ScreenRect(screen), ScreenRect(QPoint(), texture->size())))
        frame.texture = std::move(texture);
    return frame.texture.get();
}

QImage FrozenDesktop::crop(QRect box, bool wholeScreen, bool cursor) const
{
    qreal scale = 0;
    QSize size;
    for (auto *out : effects->screens()) {
        const QRect screen = out->geometry();
        if (!screen.intersects(box))
            continue;
        auto it = frames.find(out);
        if (it == frames.end() || !it->second.texture || it->second.screen != screen)
            return {};
        scale = qMax(scale, it->second.scale);
        if (wholeScreen && screen == box)
            size = it->second.texture->size();
    }
    if (!scale || !effects->makeOpenGLContextCurrent())
        return {};
    if (size.isEmpty())
        size = box.size() * scale;
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return {};
    image.fill(Qt::black);
    QPainter painter(&image);
    for (const auto &[out, frame] : frames) {
        const QRect part = frame.screen.intersected(box);
        if (part.isEmpty())
            continue;
        // Round both sides of each destination relative to the selection,
        // so adjacent monitors meet on exactly the same pixel.
        const auto offset = part.topLeft() - box.topLeft();
        const auto start = offset * scale;
        const auto end = (offset + QPoint(part.width(), part.height())) * scale;
        const QRect target = wholeScreen ? image.rect() : QRect(start, end - QPoint(1, 1));
        const QRect bounds(QPoint(), frame.texture->size());
        const QRect source =
            part == frame.screen
                ? bounds
                : QRect((part.topLeft() - frame.screen.topLeft()) * frame.scale, part.size() * frame.scale)
                      .intersected(bounds);

        // Read only the crop. GL rows start at the bottom of the texture.
        QImage pixels(source.size(), QImage::Format_RGBX8888);
        GLFramebuffer fbo(frame.texture.get());
        if (pixels.isNull() || !fbo.valid())
            return {};
        GLFramebuffer::pushFramebuffer(&fbo);
        glReadPixels(source.x(), bounds.height() - source.y() - source.height(), source.width(),
                     source.height(), GL_RGBA, GL_UNSIGNED_BYTE, pixels.bits());
        GLFramebuffer::popFramebuffer();
        if (glGetError() != GL_NO_ERROR)
            return {};
        painter.save();
        painter.translate(target.x(), target.y() + target.height());
        painter.scale(1, -1);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, frame.scale != scale);
        painter.drawImage(QRect(QPoint(), target.size()), pixels);
        painter.restore();
    }
    if (cursor) {
        const auto sprite = effects->cursorImage();
        painter.scale(scale, scale);
        painter.drawImage(effects->cursorPos() - box.topLeft() - sprite.hotSpot(), sprite.image());
    }
    painter.end();
    return image;
}
