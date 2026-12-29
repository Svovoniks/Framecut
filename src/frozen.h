// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "painttypes.h"
#include <QImage>
#include <opengl/gltexture.h>
#include <map>

namespace KWin
{
class RenderTarget;
class RenderViewport;
} // namespace KWin

// One clean frame per display, owned only while the selector is open.
class FrozenDesktop
{
    struct Frame {
        QRect screen;
        qreal scale;
        std::unique_ptr<KWin::GLTexture> texture;
    };
    std::map<ScreenOutput *, Frame> frames;

  public:
    ~FrozenDesktop();
    void clear();
    KWin::GLTexture *background(const KWin::RenderTarget &rt, const KWin::RenderViewport &vp,
                                ScreenOutput *out);
    QImage crop(QRect box, bool wholeScreen, bool cursor) const;
};
