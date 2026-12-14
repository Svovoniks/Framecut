// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <effect/effect.h>
#include <effect/effecthandler.h>
#include <config-kwin.h>

// Both the overlay and the isolated test driver work on the completed frame.
// KWin 6.8 reports a failed paint (e.g. GPU reset). Do not touch GL in that case.
class ScreenEffect : public KWin::Effect
{
    virtual void afterPaint(const KWin::RenderTarget &, const KWin::RenderViewport &, KWin::LogicalOutput *) = 0;

#if PROJECT_VERSION_MAJOR > 6 || (PROJECT_VERSION_MAJOR == 6 && PROJECT_VERSION_MINOR >= 8)
    bool paintScreen(const KWin::RenderTarget &rt, const KWin::RenderViewport &vp, int mask,
                     const KWin::Region &region, KWin::LogicalOutput *out) final
    {
        if (!KWin::effects->paintScreen(rt, vp, mask, region, out))
            return false;
        afterPaint(rt, vp, out);
        return true;
    }
#else
    void paintScreen(const KWin::RenderTarget &rt, const KWin::RenderViewport &vp, int mask,
                     const KWin::Region &region, KWin::LogicalOutput *out) final
    {
        KWin::effects->paintScreen(rt, vp, mask, region, out);
        afterPaint(rt, vp, out);
    }
#endif
};
