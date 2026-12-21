// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// KWin 6.3 uses Qt geometry and exposes physical outputs to effects.
// Keep the layout code independent of KWin's private headers.
#ifdef FRAMECUT_KWIN_6_3
#include <QRegion>
namespace KWin
{
class Output;
}
using ScreenOutput = KWin::Output;
using ScreenRegion = QRegion;
using ScreenRect = QRect;
using ScreenRectF = QRectF;
#else
namespace KWin
{
class LogicalOutput;
class Region;
class Rect;
class RectF;
}
using ScreenOutput = KWin::LogicalOutput;
using ScreenRegion = KWin::Region;
using ScreenRect = KWin::Rect;
using ScreenRectF = KWin::RectF;
#endif
