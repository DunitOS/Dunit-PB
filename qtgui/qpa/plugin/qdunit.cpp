// SPDX-License-Identifier: BSD-3-Clause
// Dunit's native QPA, staged single-XRGB-top-level profile.
// Uses the private Rust SDK bridge, never a desktop/framebuffer lease.
#include "dunit_qpa_private.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QTimer>
#include <QtGui/QWindow>
#include <QtGui/QImage>
#include <QtGui/QRegion>
#include <QtGui/private/qfreetypefontdatabase_p.h>
#include <QtGui/private/qgenericunixeventdispatcher_p.h>
#include <qpa/qplatformintegrationplugin.h>
#include <qpa/qplatformintegration.h>
#include <qpa/qplatformscreen.h>
#include <qpa/qplatformwindow.h>
#include <qpa/qplatformbackingstore.h>
#include <qpa/qwindowsysteminterface.h>

QT_BEGIN_NAMESPACE
namespace {
QRect rect(dunit_qpa_rect_t r)
{
    return QRect(r.x, r.y, int(r.width), int(r.height));
}
QSize size(dunit_qpa_size_t s)
{
    return QSize(int(s.width), int(s.height));
}
Qt::KeyboardModifiers mods(unsigned m)
{
    Qt::KeyboardModifiers out;
    if (m & 1) out |= Qt::ShiftModifier;
    if (m & 2) out |= Qt::ControlModifier;
    if (m & 4) out |= Qt::AltModifier;
    if (m & 8) out |= Qt::MetaModifier;
    return out;
}
int keyFor(int scancode, unsigned cooked)
{
    // Cooked ASCII and the native PS/2 scan codes for common special keys.
    // Key-up carries no cooked byte, so letters/digits are mapped by scan code.
    static constexpr char row1[] = "1234567890";
    static constexpr char row2[] = "QWERTYUIOP";
    static constexpr char row3[] = "ASDFGHJKL";
    static constexpr char row4[] = "ZXCVBNM";
    if (scancode >= 0x02 && scancode <= 0x0b) return row1[scancode - 2];
    if (scancode >= 0x10 && scancode <= 0x19) return row2[scancode - 0x10];
    if (scancode >= 0x1e && scancode <= 0x26) return row3[scancode - 0x1e];
    if (scancode >= 0x2c && scancode <= 0x32) return row4[scancode - 0x2c];
    switch (scancode) {
    case 0x01: return Qt::Key_Escape;
    case 0x0e: return Qt::Key_Backspace;
    case 0x0f: return Qt::Key_Tab;
    case 0x1c: return Qt::Key_Return;
    case 0x1d: return Qt::Key_Control;
    case 0x2a: case 0x36: return Qt::Key_Shift;
    case 0x38: return Qt::Key_Alt;
    case 0x39: return Qt::Key_Space;
    default: break;
    }
    if (cooked >= 0x20 && cooked <= 0x7e) return int(cooked);
    return Qt::Key_unknown;
}

class Screen final : public QPlatformScreen
{
public:
    explicit Screen(dunit_qpa_screen_t info) : info_(info) {}
    QRect geometry() const override { return rect(info_.screen); }
    QRect availableGeometry() const override { return rect(info_.work_area); }
    int depth() const override { return 32; }
    QImage::Format format() const override { return QImage::Format_RGB32; }
    qreal devicePixelRatio() const override { return qreal(info_.scale_milli) / 1000.0; }
    QString name() const override { return QStringLiteral("Dunit primary output"); }
    void update(dunit_qpa_screen_t next)
    {
        const auto oldScale = info_.scale_milli;
        info_ = next;
        QWindowSystemInterface::handleScreenGeometryChange(screen(), geometry(), availableGeometry());
        // The current DWM contract's compositor raster scale is 1:1.
        // If a nonintegral scale arrives later, require explicit high-DPI review.
        if (oldScale != info_.scale_milli)
            qWarning("Dunit QPA: output scale changed; dynamic scaling is not yet qualified");
    }
private:
    dunit_qpa_screen_t info_;
};

class FontDatabase final : public QFreeTypeFontDatabase
{
public:
    QString fontDir() const override { return QStringLiteral("/assets/fonts"); }
};

class Integration;
class Window final : public QPlatformWindow
{
public:
    Window(QWindow *window, Integration *integration);
    ~Window() override;
    void setGeometry(const QRect &requested) override;
    void setVisible(bool visible) override;
    bool isExposed() const override { return exposed_; }
    bool isActive() const override { return focused_; }
    void applySize(QSize actual);
    void event(const dunit_qpa_event_t &ev);
    void fail(int code);
    bool opened() const { return opened_; }
private:
    Integration *integration_;
    bool opened_ = false, consumed_ = false, exposed_ = false, focused_ = false, entered_ = false;
    QPointF lastPointer_;
    Qt::MouseButtons buttons_;
};

class BackingStore final : public QPlatformBackingStore
{
public:
    explicit BackingStore(QWindow *window) : QPlatformBackingStore(window) {}
    QPaintDevice *paintDevice() override { return &image_; }
    void resize(const QSize &s, const QRegion &) override
    {
        if (image_.size() == s) return;
        if (s.width() < 1 || s.height() < 1 || s.width() > 4096 || s.height() > 4096) {
            qFatal("Dunit QPA: invalid backing store dimensions");
        }
        image_ = QImage(s, QImage::Format_RGB32);
        if (image_.isNull()) qFatal("Dunit QPA: allocation failed");
        image_.fill(Qt::black);
    }
    void flush(QWindow *target, const QRegion &, const QPoint &offset) override
    {
        // Only a raster top-level is supported. Never pretend that child or
        // offset backing stores were presented.
        if (target != window() || offset != QPoint() || !target->handle())
            qFatal("Dunit QPA: unsupported child/offset raster flush");
        auto *native = static_cast<Window *>(target->handle());
        if (!native->opened() || image_.isNull()) return;
        const int status = dunit_qpa_present(
            reinterpret_cast<const uint32_t *>(image_.constBits()),
            size_t(image_.sizeInBytes()), uint32_t(image_.width()),
            uint32_t(image_.height()), size_t(image_.bytesPerLine()));
        if (status == 1) {
            dunit_qpa_size_t actual{};
            const int result = dunit_qpa_query_size(&actual);
            if (result != 0) native->fail(result);
            else native->applySize(size(actual)); // repaint, don't send old size
        } else if (status != 0) native->fail(status);
    }
private:
    QImage image_;
};

class Integration final : public QPlatformIntegration
{
public:
    explicit Integration(dunit_qpa_screen_t screen) : screen_(new Screen(screen))
    {
        QWindowSystemInterface::handleScreenAdded(screen_, true);
    }
    ~Integration() override
    {
        timer_.stop();
        if (screen_) QWindowSystemInterface::handleScreenRemoved(screen_);
        // The bridge permanently consumes a successful connection.
        if (!closed_) (void)dunit_qpa_close();
    }
    bool hasCapability(Capability capability) const override
    {
        // Do not inherit generic claims for windows, OpenGL, clipboard,
        // cursor positioning, multiwindow or offscreen surface support.
        return capability == NonFullScreenWindows;
    }
    QPlatformWindow *createPlatformWindow(QWindow *window) const override
    {
        if (active_ || closed_ || window->parent() || window->surfaceType() != QSurface::RasterSurface)
            qFatal("Dunit QPA: only one native raster top-level per process is qualified");
        auto *self = const_cast<Integration *>(this);
        auto *native = new Window(window, self);
        self->active_ = native;
        return native;
    }
    QPlatformBackingStore *createPlatformBackingStore(QWindow *window) const override
    {
        return new BackingStore(window);
    }
    QAbstractEventDispatcher *createEventDispatcher() const override
    {
        return createUnixEventDispatcher();
    }
    QPlatformFontDatabase *fontDatabase() const override { return &fonts_; }
    void initialize() override
    {
        QPlatformIntegration::initialize();
        QObject::connect(&timer_, &QTimer::timeout, &timer_, [this] { pump(); });
        timer_.start(12);
    }
    void forget(Window *w)
    {
        if (active_ == w) active_ = nullptr;
    }
    void closeNative()
    {
        if (!closed_) {
            closed_ = true;
            const int status = dunit_qpa_close();
            if (status != 0) qWarning("Dunit QPA: native close failed (%d)", status);
        }
    }
    void pump()
    {
        if (closed_) return;
        for (int i = 0; i < 32; ++i) {
            dunit_qpa_event_t ev{};
            const int status = dunit_qpa_next_event(&ev);
            if (status == 0) return;
            if (status < 0) {
                if (active_) active_->fail(status);
                else { closeNative(); QCoreApplication::exit(1); }
                return;
            }
            if (ev.kind == DUNIT_QPA_SCREEN) screen_->update(ev.screen);
            else if (active_) active_->event(ev);
            if (closed_) return;
        }
    }
private:
    Screen *screen_;
    mutable FontDatabase fonts_;
    QTimer timer_;
    mutable Window *active_ = nullptr;
    bool closed_ = false;
};

Window::Window(QWindow *window, Integration *integration)
    : QPlatformWindow(window), integration_(integration) {}
Window::~Window()
{
    if (opened_) integration_->closeNative();
    integration_->forget(this);
}
void Window::setGeometry(const QRect &requested)
{
    // DWM owns placement. Native v1 does not report absolute window position.
    // Before creation, retain only the requested content size; after creation
    // use acknowledged content geometry (no false success for requested resize).
    if (!opened_) QPlatformWindow::setGeometry(QRect(QPoint(), requested.size()));
    else QWindowSystemInterface::handleGeometryChange(window(), geometry());
}
void Window::applySize(QSize actual)
{
    const QRect r(QPoint(), actual);
    QPlatformWindow::setGeometry(r);
    QWindowSystemInterface::handleGeometryChange(window(), r);
    if (exposed_) QWindowSystemInterface::handleExposeEvent(window(), QRegion(r));
}
void Window::setVisible(bool visible)
{
    if (!visible) {
        if (opened_) {
            integration_->closeNative();
            opened_ = false; exposed_ = false; consumed_ = true;
            QWindowSystemInterface::handleExposeEvent(window(), QRegion());
        }
        return;
    }
    if (opened_) return;
    if (consumed_) qFatal("Dunit QPA: native window session cannot reopen");
    const QSize requested = geometry().size();
    if (requested.isEmpty() || requested.width() > 4096 || requested.height() > 4096)
        qFatal("Dunit QPA: explicit bounded initial window size required");
    dunit_qpa_size_t actual{};
    const int status = dunit_qpa_open(uint32_t(requested.width()), uint32_t(requested.height()), &actual);
    if (status != 0) { fail(status); return; }
    opened_ = true;
    exposed_ = true;
    applySize(size(actual));
}
void Window::fail(int code)
{
    qCritical("Dunit QPA: native operation failed (%d)", code);
    integration_->closeNative();
    opened_ = false; exposed_ = false; consumed_ = true;
    QCoreApplication::exit(1);
}
void Window::event(const dunit_qpa_event_t &ev)
{
    if (ev.kind == DUNIT_QPA_RESIZE) { applySize(size(ev.size)); return; }
    if (ev.kind == DUNIT_QPA_CLOSE) { QWindowSystemInterface::handleCloseEvent(window()); return; }
    if (ev.kind != DUNIT_QPA_INPUT) return;
    const auto mouseMods = mods(ev.value >> 8);
    switch (ev.input_kind) {
    case DUNIT_QPA_MOVE:
    case DUNIT_QPA_DOWN:
    case DUNIT_QPA_UP: {
        const QPointF local(ev.x, ev.y);
        lastPointer_ = local;
        // The current native protocol supplies local coordinates only.
        // Qt's mandatory global coordinate is expressed in local-origin space;
        // no real global-position support is claimed.
        if (!entered_) { entered_ = true; QWindowSystemInterface::handleEnterEvent(window(), local, local); }
        Qt::MouseButton button = Qt::NoButton;
        auto type = QEvent::MouseMove;
        if (ev.input_kind != DUNIT_QPA_MOVE) {
            if ((ev.value & 0xff) != 0) return; // right-button release not exposed by DWM v1
            button = Qt::LeftButton;
            if (ev.input_kind == DUNIT_QPA_DOWN) { buttons_ |= button; type = QEvent::MouseButtonPress; }
            else { buttons_ &= ~button; type = QEvent::MouseButtonRelease; }
        }
        QWindowSystemInterface::handleMouseEvent(window(), local, local, buttons_, button, type, mouseMods);
        break;
    }
    case DUNIT_QPA_LEAVE:
        entered_ = false;
        QWindowSystemInterface::handleLeaveEvent(window());
        break;
    case DUNIT_QPA_SCROLL:
        QWindowSystemInterface::handleWheelEvent(window(), lastPointer_, lastPointer_, QPoint(), QPoint(0, -120 * qBound(-32, ev.x, 32)), mouseMods);
        break;
    case DUNIT_QPA_KEY:
    case DUNIT_QPA_KEY_UP: {
        const bool down = ev.input_kind == DUNIT_QPA_KEY;
        const QString text = down && ev.value >= 0x20 && ev.value <= 0x7e ? QString(QChar(ushort(ev.value))) : QString();
        QWindowSystemInterface::handleKeyEvent(window(), down ? QEvent::KeyPress : QEvent::KeyRelease, keyFor(ev.x, ev.value), mods(unsigned(ev.y)), text);
        break;
    }
    case DUNIT_QPA_FOCUS_IN:
        focused_ = true; QWindowSystemInterface::handleFocusWindowChanged(window()); break;
    case DUNIT_QPA_FOCUS_OUT:
        focused_ = false; buttons_ = Qt::NoButton; QWindowSystemInterface::handleFocusWindowChanged(nullptr); break;
    default: break;
    }
}
} // namespace

class QDunitIntegrationPlugin final : public QPlatformIntegrationPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QPlatformIntegrationFactoryInterface_iid FILE "dunit.json")
public:
    QPlatformIntegration *create(const QString &key, const QStringList &) override
    {
        if (key.compare(QStringLiteral("dunit"), Qt::CaseInsensitive) != 0) return nullptr;
        dunit_qpa_screen_t screen{};
        const int init = dunit_qpa_init();
        if (init != 0) { qCritical("Dunit QPA: owner initialization failed (%d)", init); return nullptr; }
        const int status = dunit_qpa_connect(&screen);
        if (status != 0) {
            qCritical("Dunit QPA: authenticated screen handshake failed (%d)", status);
            return nullptr;
        }
        return new Integration(screen);
    }
};
QT_END_NAMESPACE
#include "qdunit.moc"
