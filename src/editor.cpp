// SPDX-License-Identifier: GPL-2.0-or-later
#include "files.h"
#include <QActionGroup>
#include <QApplication>
#include <QColorDialog>
#include <QFile>
#include <QInputDialog>
#include <QMainWindow>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <functional>
#include <QScreen>
#include <QSpinBox>
#include <QStatusBar>
#include <QToolBar>
#include <QToolButton>
#include <unistd.h>

namespace
{
enum Tool { Pen, Arrow, Box, Highlight, Cover, Text };
enum Symbol { Undo = Text + 1, Redo, Swatch, Save, Copy };
QIcon toolIcon(int id, QColor color = {})
{
    QIcon result;
    for (auto state : {QIcon::Off, QIcon::On}) {
        // Keep enough source pixels for a crisp high-DPI toolbar.
        QPixmap pix(66, 66);
        pix.setDevicePixelRatio(3);
        pix.fill(Qt::transparent);
        QPainter p(&pix);
        p.setRenderHint(QPainter::Antialiasing);
        const QColor fg(state == QIcon::On ? "#b1dbff" : "#f2f3fa");
        p.setPen(QPen(fg, 1.65, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        switch (id) {
        case Pen:
            p.drawPolygon(QPolygonF{{3, 19}, {4, 14}, {15.5, 2.5}, {19.5, 6.5}, {8, 18}});
            p.drawLine(13, 5, 17, 9);
            break;
        case Arrow:
            p.drawLine(4, 18, 18, 4);
            p.drawPolyline(QPolygonF{{9, 4}, {18, 4}, {18, 13}});
            break;
        case Box:
            p.drawRoundedRect(QRectF(2.5, 4, 17, 14), 2, 2);
            break;
        case Highlight:
            p.drawPolygon(QPolygonF{{4, 12}, {14, 2}, {19, 7}, {9, 17}});
            p.drawLine(6, 10, 11, 15);
            p.drawLine(4, 15, 3, 16);
            p.setPen(QPen(QColor("#ffd05d"), 2.4, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(3, 20, 19, 20);
            break;
        case Cover:
            p.setBrush(fg);
            p.drawRoundedRect(QRectF(3, 5, 16, 12), 2, 2);
            p.setPen(QPen(QColor("#343940"), 1.4));
            for (int i = 0; i < 3; ++i)
                p.drawLine(4 + i * 4, 13, 9 + i * 4, 8);
            break;
        case Text:
            p.drawPolyline(QPolygonF{{4, 7}, {4, 4}, {18, 4}, {18, 7}});
            p.drawLine(11, 4, 11, 18);
            p.drawLine(8, 18, 14, 18);
            break;
        case Undo:
        case Redo: {
            if (id == Redo) {
                p.translate(22, 0);
                p.scale(-1, 1);
            }
            QPainterPath arc;
            arc.moveTo(3, 8);
            arc.lineTo(13, 8);
            arc.cubicTo(21, 8, 21, 18, 13, 18);
            arc.lineTo(11, 18);
            p.drawPath(arc);
            p.drawPolyline(QPolygonF{{7, 4}, {3, 8}, {7, 12}});
            break;
        }
        case Swatch:
            p.setBrush(color);
            p.drawEllipse(QPointF(11, 11), 8.5, 8.5);
            break;
        case Save:
            p.drawLine(11, 3, 11, 14);
            p.drawPolyline(QPolygonF{{7, 10}, {11, 14}, {15, 10}});
            p.drawPolyline(QPolygonF{{3, 14}, {3, 18}, {19, 18}, {19, 14}});
            break;
        case Copy:
            p.drawRoundedRect(QRectF(8, 8, 11, 12), 2, 2);
            p.drawPolyline(QPolygonF{{5, 14}, {3, 14}, {3, 3}, {14, 3}, {14, 5}});
            break;
        }
        p.end();
        result.addPixmap(pix, QIcon::Normal, state);
    }
    return result;
}

struct Mark {
    Tool tool;
    QPolygonF points;
    QColor color;
    int width;
    QString label;
    void paint(QPainter &p) const
    {
        if (points.isEmpty())
            return;
        auto a = points.first(), b = points.last();
        QRectF rect = QRectF(a, b).normalized();
        p.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        switch (tool) {
        case Pen:
            if (points.size() == 1)
                p.drawPoint(a);
            else
                p.drawPolyline(points);
            break;
        case Arrow: {
            QLineF line(b, a);
            if (line.isNull())
                return;
            p.drawLine(line);
            line.setLength(qMin(line.length() * .45, 4. * width + 9));
            line.setAngle(line.angle() + 28);
            p.drawLine(line);
            line.setAngle(line.angle() - 56);
            p.drawLine(line);
            break;
        }
        case Box:
            p.drawRect(rect);
            break;
        case Highlight:
            p.fillRect(rect, QColor(255, 212, 31, 105));
            break;
        case Cover:
            p.fillRect(rect.toAlignedRect(), Qt::black);
            break;
        case Text: {
            QFont font("Noto Sans");
            font.setPixelSize(16 + width * 3);
            font.setBold(true);
            p.setFont(font);
            p.drawText(a, label);
            break;
        }
        }
    }
};
class Canvas : public QWidget
{
    QImage original;
    QList<Mark> marks, undone;
    bool drawing = false;
    QRectF area() const
    {
        QSizeF size = original.size();
        size.scale(QSizeF(width() - 64, height() - 64), Qt::KeepAspectRatio);
        QRectF area({}, size);
        area.moveCenter(QRectF(rect()).center());
        return area;
    }
    QPointF map(QPointF screen) const
    {
        auto pt = (screen - area().topLeft()) * (original.width() / area().width());
        return {qBound(0., pt.x(), double(original.width())), qBound(0., pt.y(), double(original.height()))};
    }
    void renderMarks(QPainter &p) const
    {
        p.setClipRect(original.rect());
        p.setRenderHint(QPainter::Antialiasing);
        for (auto &mark : marks)
            mark.paint(p);
    }

  public:
    std::function<void(bool, bool)> changed;
    Tool tool = Pen;
    QColor ink{"#ff5349"};
    int stroke = 6;
    explicit Canvas(QImage image) : original(std::move(image))
    {
        setCursor(Qt::CrossCursor);
        setFocusPolicy(Qt::StrongFocus);
        setMinimumSize(360, 220);
    }
    void undo()
    {
        if (!drawing && !marks.isEmpty()) {
            undone.append(marks.takeLast());
            changed(!marks.isEmpty(), !undone.isEmpty());
            update();
        }
    }
    void redo()
    {
        if (!drawing && !undone.isEmpty()) {
            marks.append(undone.takeLast());
            changed(!marks.isEmpty(), !undone.isEmpty());
            update();
        }
    }
    QImage result() const
    {
        auto im = original.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        QPainter p(&im);
        renderMarks(p);
        p.end();
        return im;
    }

  protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), QColor("#1b1c22"));
        const auto target = area();
        for (int i = 11; i > 0; --i)
            p.fillRect(target.adjusted(-i, -i, i, i).translated(0, 3), QColor(0, 0, 0, 12 - i));
        p.fillRect(target.adjusted(-1, -1, 1, 1), QColor(255, 255, 255, 35));
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.translate(area().topLeft());
        const auto factor = area().width() / original.width();
        p.scale(factor, factor);
        p.drawImage(0, 0, original);
        renderMarks(p);
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton || !area().contains(e->position()))
            return;
        Mark mark{tool, {map(e->position())}, ink, stroke, {}};
        if (tool == Text) {
            mark.label = QInputDialog::getText(this, "Add text", "Text");
            if (mark.label.isEmpty())
                return;
        } else
            drawing = true;
        undone.clear();
        marks.append(mark);
        changed(!marks.isEmpty(), !undone.isEmpty());
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!drawing)
            return;
        auto &m = marks.last();
        if (m.tool == Pen || m.points.size() == 1)
            m.points.append(map(e->position()));
        else
            m.points.last() = map(e->position());
        update();
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton) {
            mouseMoveEvent(e);
            drawing = false;
        }
    }
};
} // namespace
int editShot(const QString &path)
{
    const bool clipboardOnly = path.isEmpty();
    QImage image;
    if (clipboardOnly) {
        // wl-copy has already consumed this descriptor. Rewind the original
        // capture even if another application has since replaced the clipboard.
        QFile png;
        if (!png.open(STDIN_FILENO, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle) || !png.seek(0))
            return 1;
        image.load(&png, "PNG");
    } else
        image.load(path);
    if (image.isNull())
        return 1;
    QMainWindow window;
    window.setWindowTitle("Framecut — Annotate");
    auto canvas = new Canvas(image);
    window.setCentralWidget(canvas);
    canvas->stroke = qBound(3, image.width() / 240, 14);
    auto bar = window.addToolBar("Markup");
    bar->setMovable(false);
    bar->setIconSize(QSize(21, 21));
    window.setStyleSheet(R"(
      QMainWindow, QToolBar, QStatusBar { background:#27282f; color:#d5d7e1; border:none; font:13px "Noto Sans"; }
      QToolBar { padding:9px 14px; spacing:4px; background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #34353d,stop:1 #292a31); border-bottom:1px solid #13141a; }
      QToolButton, QSpinBox { color:#f4f4f7; background:transparent; border:1px solid transparent; border-radius:9px; padding:7px; min-height:22px; }
      QToolButton:hover { background:#44464f; }
      QToolButton:pressed { background:#4d505d; }
      QToolButton:checked { background:#405c82; border:1px solid #597aa1; }
      QToolButton#save { padding:7px 13px; color:white; background:#2378ee; border:1px solid #4d94ff; font-weight:600; }
      QToolButton#save:hover { background:#378cff; }
      QToolButton#save:pressed { background:#175fc9; }
      QSpinBox { background:#1d1e24; selection-background-color:#3768a3; min-width:58px; }
      QSpinBox:focus { border:1px solid #659ce2; }
      QToolBar::separator { width:1px; background:#52545e; margin:6px 8px; }
      QStatusBar { padding:5px 13px; color:#c1c5d0; font-size:12px; }
      QStatusBar::item { border:none; }
    )");
    auto undo = bar->addAction(toolIcon(Undo), "Undo", QKeySequence::Undo, canvas, &Canvas::undo);
    auto redo = bar->addAction(toolIcon(Redo), "Redo", QKeySequence::Redo, canvas, &Canvas::redo);
    auto history = [=](bool canUndo, bool canRedo) {
        undo->setEnabled(canUndo);
        redo->setEnabled(canRedo);
    };
    canvas->changed = history;
    history(false, false);
    bar->addSeparator();
    auto group = new QActionGroup(bar);
    int i = 0;
    for (auto name : {"Pen", "Arrow", "Box", "Highlight", "Cover", "Text"}) {
        const auto key = QString::number(i + 1);
        auto action = bar->addAction(toolIcon(i), name);
        group->addAction(action);
        action->setCheckable(true);
        action->setShortcut(QKeySequence(key));
        action->setShortcutContext(Qt::WidgetShortcut);
        canvas->addAction(action);
        action->setToolTip(QString("%1   ·   %2").arg(name, key));
        action->setChecked(i == 0);
        QObject::connect(action, &QAction::triggered, canvas, [canvas, i] { canvas->tool = Tool(i); });
        ++i;
    }
    bar->addSeparator();
    auto color = bar->addAction("Ink color");
    auto swatch = [=] { color->setIcon(toolIcon(Swatch, canvas->ink)); };
    swatch();
    QObject::connect(color, &QAction::triggered, canvas, [=] {
        auto c = QColorDialog::getColor(canvas->ink, canvas, "Ink color");
        if (c.isValid()) {
            canvas->ink = c;
            swatch();
        }
    });
    auto width = new QSpinBox;
    width->setFixedSize(94, 40);
    width->setRange(1, 48);
    width->setSuffix(" px");
    width->setValue(canvas->stroke);
    width->setAlignment(Qt::AlignCenter);
    width->setToolTip("Stroke width");
    width->setAccessibleName("Stroke width");
    bar->addWidget(width);
    QObject::connect(width, &QSpinBox::valueChanged, canvas, [canvas](int n) { canvas->stroke = n; });
    QObject::connect(width, &QSpinBox::editingFinished, canvas, [canvas] { canvas->setFocus(); });
    auto stretch = new QWidget(bar);
    stretch->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    bar->addWidget(stretch);
    auto save = bar->addAction(toolIcon(clipboardOnly ? Copy : Save), clipboardOnly ? "Copy" : "Save copy");
    if (clipboardOnly)
        save->setShortcuts({QKeySequence::Copy, QKeySequence::Save});
    else
        save->setShortcut(QKeySequence::Save);
    QObject::connect(save, &QAction::triggered, &window, [&] {
        if (clipboardOnly) {
            window.statusBar()->showMessage(copyPng({}, canvas->result()) ? "Copied to clipboard"
                                                                          : "Could not copy to clipboard");
            return;
        }
        const auto name = destination(false, true);
        if (!savePng(canvas->result(), name)) {
            window.statusBar()->showMessage("Could not save the image");
            return;
        }
        window.statusBar()->showMessage(
            (copyPng(name) ? "Saved and copied  ·  " : "Saved, clipboard unavailable  ·  ") + name);
    });
    auto saveButton = qobject_cast<QToolButton *>(bar->widgetForAction(save));
    saveButton->setObjectName("save");
    saveButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    window.statusBar()->showMessage(
        QString("%1 × %2 px     ·     1–6 choose a tool     ·     %3")
            .arg(image.width())
            .arg(image.height())
            .arg(clipboardOnly ? "Ctrl+C or Ctrl+S copies to clipboard" : "Ctrl+S saves and copies a new PNG"));
    window.resize(QSize(1080, 740).boundedTo(QGuiApplication::primaryScreen()->availableSize() * 0.92));
    window.show();
    canvas->setFocus();
    return QApplication::exec();
}
