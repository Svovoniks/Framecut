// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "painttypes.h"
#include <effect/effect.h>
#include <effect/effecthandler.h>
#include <config-kwin.h>
#ifndef FRAMECUT_KWIN_6_3
#include <scene/scene.h>
#endif

// Both the overlay and the isolated test driver work on the completed frame.
// KWin 6.8 reports a failed paint (e.g. GPU reset). Do not touch GL in that case.
class ScreenEffect : public KWin::Effect
{
    virtual void beforePaint(KWin::ScreenPrePaintData &data) = 0;
    virtual void afterPaint(const KWin::RenderTarget &, const KWin::RenderViewport &, const ScreenRegion &,
                            ScreenOutput *) = 0;

  protected:
    static bool isDisplayPass(const KWin::ScreenPrePaintData &data)
    {
#ifdef FRAMECUT_KWIN_6_3
        return data.screen != nullptr;
#else
        return data.view && data.view->backendOutput();
#endif
    }

  private:
#if defined(FRAMECUT_KWIN_6_3) || defined(FRAMECUT_KWIN_6_6)
    void prePaintScreen(KWin::ScreenPrePaintData &data, std::chrono::milliseconds presentTime) final
    {
        beforePaint(data);
        KWin::effects->prePaintScreen(data, presentTime);
    }
#else
    void prePaintScreen(KWin::ScreenPrePaintData &data) final
    {
        beforePaint(data);
        KWin::effects->prePaintScreen(data);
    }
#endif

#if PROJECT_VERSION_MAJOR > 6 || (PROJECT_VERSION_MAJOR == 6 && PROJECT_VERSION_MINOR >= 8)
    bool paintScreen(const KWin::RenderTarget &rt, const KWin::RenderViewport &vp, int mask,
                     const ScreenRegion &region, ScreenOutput *out) final
    {
        if (!KWin::effects->paintScreen(rt, vp, mask, region, out))
            return false;
        afterPaint(rt, vp, region, out);
        return true;
    }
#else
    void paintScreen(const KWin::RenderTarget &rt, const KWin::RenderViewport &vp, int mask,
                     const ScreenRegion &region, ScreenOutput *out) final
    {
        KWin::effects->paintScreen(rt, vp, mask, region, out);
        afterPaint(rt, vp, region, out);
    }
#endif
};
