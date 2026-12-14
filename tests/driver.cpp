// SPDX-License-Identifier: GPL-2.0-or-later
#include <effect/effect.h>
#include <effect/effecthandler.h>
#include <core/rendertarget.h>
#include <core/renderviewport.h>
#include <input.h>
#include <pointer_input.h>
#include <QDBusConnection>
#include <QTimer>
#include <scene/scene.h>
#include <epoxy/gl.h>
using namespace KWin;

class Device : public InputDevice
{
  public:
    QString name() const override { return "Framecut test seat"; }
    void setEnabled(bool) override {}
    bool isEnabled() const override { return true; }
    bool isPointer() const override { return true; }
    bool isKeyboard() const override { return true; }
    bool isTouchpad() const override { return false; }
    bool isTouch() const override { return false; }
    bool isTabletTool() const override { return false; }
    bool isTabletPad() const override { return false; }
    bool isTabletModeSwitch() const override { return false; }
    bool isLidSwitch() const override { return false; }
};

class Driver : public Effect
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.framecut.Driver")
    Device device;
    QTimer filmTimer;
    int frame = 0;
    QString dump;
    QString which;
    bool displayPass = false;
    auto now()
    {
        return std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now().time_since_epoch());
    }

  public:
    Driver()
    {
        input()->addInputDevice(&device);
        filmTimer.setTimerType(Qt::PreciseTimer);
        connect(&filmTimer, &QTimer::timeout, this, [this] {
            if (dump.isEmpty())
                snap(QString("frames/%1").arg(frame++, 5, 10, QChar('0')));
        });
        connect(effects, &EffectsHandler::activeFullScreenEffectChanged, this,
                [this] { qWarning() << "Full-screen effect changed" << state(); });
        QDBusConnection::sessionBus().registerObject("/Driver", this, QDBusConnection::ExportScriptableSlots);
    }
    ~Driver() override
    {
        if (input())
            input()->removeInputDevice(&device);
    }
    bool isActive() const override { return !dump.isEmpty(); }
    int requestedEffectChainPosition() const override { return -5; }
    void prePaintScreen(ScreenPrePaintData &data) override
    {
        displayPass = data.view && data.view->backendOutput();
        effects->prePaintScreen(data);
    }
    void paintScreen(const RenderTarget &rt, const RenderViewport &vp, int mask, const Region &r,
                     LogicalOutput *out) override
    {
        effects->paintScreen(rt, vp, mask, r, out);
        if (!displayPass || dump.isEmpty() || !out || (!which.isEmpty() && which != out->name()))
            return;
        QImage im(rt.size(), QImage::Format_RGBX8888);
        if (rt.image())
            im = rt.image()->copy();
        else {
            glReadPixels(0, 0, im.width(), im.height(), GL_RGBA, GL_UNSIGNED_BYTE, im.bits());
            if (rt.transform().kind() != OutputTransform::FlipY)
                im.flip();
        }
        qWarning() << "test dump" << out->name() << rt.size() << vp.scale() << QRectF(vp.renderRect())
                   << rt.transform().kind();
        im.save(qEnvironmentVariable("HOME") + "/" + dump + ".png");
        dump.clear();
    }
  public Q_SLOTS:
    Q_SCRIPTABLE QString arrow()
    {
        const auto theme = input()->pointer()->cursorTheme();
        const auto shapes = theme.shape("left_ptr");
        if (shapes.isEmpty())
            return {};
        const auto &sprite = shapes.front();
        const auto image = sprite.data();
        image.save(qEnvironmentVariable("HOME") + "/arrow.png");
        return QString("%1 %2 %3 %4")
            .arg(theme.name())
            .arg(sprite.hotspot().x())
            .arg(sprite.hotspot().y())
            .arg(image.devicePixelRatio());
    }
    Q_SCRIPTABLE bool hidden() { return effects->isCursorHidden(); }
    Q_SCRIPTABLE void right(bool down)
    {
        device.pointerButtonChanged(273, down ? PointerButtonState::Pressed : PointerButtonState::Released,
                                    now(), &device);
        device.pointerFrame(&device);
    }
    Q_SCRIPTABLE void move(int x, int y)
    {
        device.pointerMotionAbsolute({double(x), double(y)}, now(), &device);
        device.pointerFrame(&device);
    }
    Q_SCRIPTABLE void button(bool down)
    {
        device.pointerButtonChanged(272, down ? PointerButtonState::Pressed : PointerButtonState::Released,
                                    now(), &device);
        device.pointerFrame(&device);
    }
    Q_SCRIPTABLE void key(int code, bool down)
    {
        device.keyChanged(code, down ? KeyboardKeyState::Pressed : KeyboardKeyState::Released, now(), &device);
    }
    Q_SCRIPTABLE void film(bool on)
    {
        if (on)
            filmTimer.start(50);
        else
            filmTimer.stop();
    }
    Q_SCRIPTABLE void output(QString name) { which = name; }
    Q_SCRIPTABLE void snap(QString name)
    {
        dump = name;
        effects->addRepaintFull();
    }
    Q_SCRIPTABLE QString state()
    {
        auto f = effects->activeFullScreenEffect();
        return QString("%1 %2 %3,%4")
            .arg(f ? f->metaObject()->className() : "desktop")
            .arg(effects->stackingOrder().count())
            .arg(effects->cursorPos().x())
            .arg(effects->cursorPos().y());
    }
};
KWIN_EFFECT_FACTORY_SUPPORTED(Driver, "driver.json",
                              return QCoreApplication::arguments().contains("--virtual") &&
                                     qEnvironmentVariable("FRAMECUT_TEST") == "isolated";)
#include "driver.moc"
