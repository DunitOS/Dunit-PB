// SPDX-License-Identifier: BSD-3-Clause
// Dunit native QPA, optional scoped text clipboard and modal/title contracts.
// Uses the private Rust SDK bridge, never a desktop/framebuffer lease.
#include "dunit_qpa_private.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QByteArray>
#include <QtCore/QMimeData>
#include <array>
#include <memory>
#include <qpa/qplatformclipboard.h>
#include <QtCore/QTimer>
#include <QtCore/QHash>
#include <optional>
#include <cstddef>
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
int keyFor(unsigned usage)
{
    // Negotiated multi-surface DGUI uses USB HID page 0x07, not PS/2 codes.
    if (usage >= 4 && usage <= 29) return Qt::Key_A + int(usage - 4);
    if (usage >= 30 && usage <= 38) return Qt::Key_1 + int(usage - 30);
    if (usage == 39) return Qt::Key_0;
    if (usage >= 58 && usage <= 69) return Qt::Key_F1 + int(usage - 58);
    switch (usage) {
    case 0x28: return Qt::Key_Return;
    case 0x29: return Qt::Key_Escape;
    case 0x2a: return Qt::Key_Backspace;
    case 0x2b: return Qt::Key_Tab;
    case 0x2c: return Qt::Key_Space;
    case 0x2d: return Qt::Key_Minus;
    case 0x2e: return Qt::Key_Equal;
    case 0x2f: return Qt::Key_BracketLeft;
    case 0x30: return Qt::Key_BracketRight;
    case 0x31: return Qt::Key_Backslash;
    case 0x33: return Qt::Key_Semicolon;
    case 0x34: return Qt::Key_Apostrophe;
    case 0x35: return Qt::Key_QuoteLeft;
    case 0x36: return Qt::Key_Comma;
    case 0x37: return Qt::Key_Period;
    case 0x38: return Qt::Key_Slash;
    case 0x39: return Qt::Key_CapsLock;
    case 0x46: return Qt::Key_Print;
    case 0x47: return Qt::Key_ScrollLock;
    case 0x48: return Qt::Key_Pause;
    case 0x49: return Qt::Key_Insert;
    case 0x4a: return Qt::Key_Home;
    case 0x4b: return Qt::Key_PageUp;
    case 0x4c: return Qt::Key_Delete;
    case 0x4d: return Qt::Key_End;
    case 0x4e: return Qt::Key_PageDown;
    case 0x4f: return Qt::Key_Right;
    case 0x50: return Qt::Key_Left;
    case 0x51: return Qt::Key_Down;
    case 0x52: return Qt::Key_Up;
    case 0x53: return Qt::Key_NumLock;
    case 0xe0: case 0xe4: return Qt::Key_Control;
    case 0xe1: case 0xe5: return Qt::Key_Shift;
    case 0xe2: case 0xe6: return Qt::Key_Alt;
    case 0xe3: case 0xe7: return Qt::Key_Meta;
    default: return Qt::Key_unknown;
    }
}

Qt::MouseButton mouseButton(unsigned button)
{
    switch (button) {
    case 1:return Qt::LeftButton;
    case 2:return Qt::RightButton;
    case 3:return Qt::MiddleButton;
    case 4:return Qt::BackButton;
    case 5:return Qt::ForwardButton;
    default:return Qt::NoButton;
    }
}

static_assert(sizeof(dunit_qpa_multi_event_t)==272);
static_assert(alignof(dunit_qpa_multi_event_t)==8);
static_assert(offsetof(dunit_qpa_multi_event_t,kind)==16);
static_assert(offsetof(dunit_qpa_multi_event_t,size)==40);
static_assert(offsetof(dunit_qpa_multi_event_t,geometry)==48);
static_assert(offsetof(dunit_qpa_multi_event_t,screen)==64);
static_assert(offsetof(dunit_qpa_multi_event_t,text)==108);
static_assert(offsetof(dunit_qpa_multi_event_t,reserved)==268);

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
#if QT_CONFIG(clipboard)
class ScopedClipboard final : public QPlatformClipboard
{
public:
    explicit ScopedClipboard(Integration *integration):integration_(integration){}
    QMimeData *mimeData(QClipboard::Mode mode) override;
    void setMimeData(QMimeData *data,QClipboard::Mode mode) override;
    bool supportsMode(QClipboard::Mode mode) const override;
    bool ownsMode(QClipboard::Mode) const override { return false; } // no owner query/broadcast contract
private:
    Integration *integration_;
    // Holds only the last *authenticated fresh read* to satisfy Qt pointer
    // lifetime. Never answers a read from this object without a new request.
    std::unique_ptr<QMimeData> returned_;
};
#endif
class Window final : public QPlatformWindow
{
public:
    Window(QWindow *window, Integration *integration);
    ~Window() override;
    void initialize() override;
    void setGeometry(const QRect &requested) override;
    void setWindowTitle(const QString &title) override;
    void setVisible(bool visible) override;
    bool isExposed() const override { return exposed_; }
    bool isActive() const override { return focused_; }
    // Qt records this before setVisible()/the native CREATE. WId is a
    // stable opaque process-local platform object handle, NOT a DGUI ID.
    // Native operations never accept Qt WId as a surface identity.
    WId winId() const override { return qtId_; }
    void applySize(QSize actual);
    void event(const dunit_qpa_multi_event_t &ev, const QString &text = {});
    void fail(int code);
    void retired();
    uint64_t surface() const { return surface_; }
    bool opened() const { return surface_ != 0; }
    uint64_t parentSurface() const { return parentSurface_; }
    void loseFocus() { focused_ = false; }
    void loseTransport();
private:
    friend class Integration;
    QPointF globalPoint(QPointF local) const;
    void closeSurface();
    Integration *integration_;
    const WId qtId_;
    uint64_t surface_ = 0, parentSurface_=0;
    Qt::WindowModality nativeModality_=Qt::NonModal;
    QMetaObject::Connection modalityChanged_,transientChanged_;
    bool exposed_ = false, focused_ = false, entered_ = false;
    bool positioned_ = false, relatedDeferred_=false;
    uint64_t showGeneration_=0;
    QRect displayed_; // Actual compositor surface rect, not client raster size.
    QRect requested_; // Pre-map global Qt position, converted to parent-local on related create.
    QSize rasterSize_;
    QPointF lastPointer_;
    Qt::MouseButtons buttons_;
};

class BackingStore final : public QPlatformBackingStore
{
public:
    explicit BackingStore(QWindow *window) : QPlatformBackingStore(window) {}
    QPaintDevice *paintDevice() override { return &image_; }
    QImage toImage() const override
    {
        // Own a snapshot of this raster backing store, never a screen readback.
        // Preserve the image format, extent and device-pixel-ratio metadata.
        return image_.copy();
    }
    void resize(const QSize &s, const QRegion &) override
    {
        if (image_.size() == s) return;
        if (s.width() < 1 || s.height() < 1 || s.width() > 4096 || s.height() > 4096)
            qFatal("Dunit multi QPA: invalid backing store dimensions");
        image_ = QImage(s, QImage::Format_RGB32);
        if (image_.isNull()) qFatal("Dunit multi QPA: allocation failed");
        image_.fill(Qt::black);
    }
    void flush(QWindow *target, const QRegion &, const QPoint &offset) override
    {
        if (target != window() || offset != QPoint() || !target->handle())
            qFatal("Dunit multi QPA: child/offset raster flush unsupported");
        auto *native = static_cast<Window *>(target->handle());
        if (!native->opened() || image_.isNull()) return;
        const uint64_t id = native->surface();
        const int status = dunit_qpa_multi_present(id,
            reinterpret_cast<const uint32_t *>(image_.constBits()),
            size_t(image_.sizeInBytes()), uint32_t(image_.width()),
            uint32_t(image_.height()), size_t(image_.bytesPerLine()));
        if (status == 1) {
            dunit_qpa_size_t actual{};
            const int result = dunit_qpa_multi_query_size(id, &actual);
            if (result != 0) native->fail(result);
            else native->applySize(size(actual)); // acknowledge only target
        } else if (status == 2) {
            native->retired(); // stale accepted attach, exact surface retired
        } else if (status != 0) native->fail(status);
    }
private:
    QImage image_;
};

class Integration final : public QPlatformIntegration
{
public:
    explicit Integration(dunit_qpa_screen_t screen,bool related,bool modal,bool clipboard)
        : screen_(new Screen(screen))
#if QT_CONFIG(clipboard)
        ,clipboard_(this)
#endif
        ,related_(related),modal_(modal),clipboardEnabled_(clipboard)
    {
        QWindowSystemInterface::handleScreenAdded(screen_, true);
    }
    ~Integration() override
    {
        timer_.stop();
        if (screen_) QWindowSystemInterface::handleScreenRemoved(screen_);
        if (!closed_) (void)dunit_qpa_multi_disconnect();
    }
    bool hasCapability(Capability capability) const override
    {
        return capability == NonFullScreenWindows || capability == MultipleWindows;
    }
    QPlatformWindow *createPlatformWindow(QWindow *window) const override
    {
        const auto type=window->type();
        if (closed_ || window->parent() || window->surfaceType()!=QSurface::RasterSurface
            || (type!=Qt::Window && type!=Qt::Dialog && type!=Qt::Popup))
            qFatal("Dunit modal QPA: only raster top-levels, popups and dialogs are supported");
        return new Window(window, const_cast<Integration *>(this));
    }
    QPlatformBackingStore *createPlatformBackingStore(QWindow *window) const override
    { return new BackingStore(window); }
    QAbstractEventDispatcher *createEventDispatcher() const override
    { return createUnixEventDispatcher(); }
    QPlatformFontDatabase *fontDatabase() const override { return &fonts_; }
#if QT_CONFIG(clipboard)
    QPlatformClipboard *clipboard() const override { return &clipboard_; }
#endif
    void initialize() override
    {
        QPlatformIntegration::initialize();
        QObject::connect(&timer_, &QTimer::timeout, &timer_, [this] { pump(); });
        timer_.start(12);
    }
    WId allocateQtId()
    {
        if (!nextQtId_) qFatal("Dunit modal QPA: local WId space exhausted");
        return nextQtId_++;
    }
    void registerSurface(uint64_t id, Window *w)
    {
        if (!id || windows_.contains(id)) qFatal("Dunit multi QPA: duplicate surface identity");
        windows_.insert(id, w);
    }
    void forget(uint64_t id, Window *w)
    {
        if (windows_.value(id, nullptr) == w) windows_.remove(id);
        if (pendingKey_ && pendingKey_->surface == id) pendingKey_.reset();
        if (focusedId_ == id) {
            focusedId_ = 0;modifiers_=Qt::NoModifier;pendingBlur_=true;
        }
    }
    void focus(uint64_t id)
    {
        pendingBlur_=false;
        if (focusedId_ != id) {
            if (auto *old = windows_.value(focusedId_, nullptr)) old->loseFocus();
            focusedId_ = id;
        }
    }
    void blur(uint64_t id)
    {
        if (focusedId_ == id) {
            focusedId_ = 0;modifiers_=Qt::NoModifier;pendingBlur_=true;
        }
    }
    Qt::KeyboardModifiers keyboardModifiers() const { return modifiers_; }
    void setKeyboardModifiers(unsigned value) { modifiers_ = mods(value); }
    bool closed() const { return closed_; }
    bool supportsRelated() const { return related_; }
    bool supportsModal() const { return modal_; }
    bool supportsClipboard() const { return clipboardEnabled_ && !closed_; }
    uint64_t clipboardSurface() const
    {
        if (!supportsClipboard()) return 0;
        auto *w=windows_.value(focusedId_,nullptr);
        return w && w->opened() && w->positioned_ && w->isActive() ? w->surface() : 0;
    }
    void clipboardFailure(int code)
    {
        // A legitimate focus transition, absent scope, oversized text or
        // unsupported mode cannot compromise the whole GUI connection.
        if (code==-13 || code==-22 || code==-27 || code==-16 || code==-95)
            qWarning("Dunit QPA: scoped clipboard operation refused (%d)",code);
        else failConnection(code);
    }
    Window *mappedParent(QWindow *parent) const
    {
        if (!parent || !parent->handle()) return nullptr;
        auto *native=static_cast<Window *>(parent->handle());
        if (!native->opened() || !native->positioned_ || windows_.value(native->surface(),nullptr)!=native)
            return nullptr;
        return native;
    }
    void closeChildren(uint64_t parent)
    {
        // Relation is assigned once by the native create. Resolve IDs from
        // the live registry after each callback; Qt visibility changes may
        // remove widgets or windows during the close.
        for (;;) {
            uint64_t childId=0;
            for (auto *w: windows_) if (w->parentSurface()==parent) { childId=w->surface(); break; }
            if (!childId) return;
            if (auto *child=windows_.value(childId,nullptr)) child->window()->setVisible(false);
            if (auto *child=windows_.value(childId,nullptr)) child->closeSurface();
            if (closed_) return;
        }
    }
    void retireChildren(uint64_t parent)
    {
        // The SDK already retired this native subtree through an acknowledged
        // barrier. Never issue stale destroy requests for its descendants.
        for (;;) {
            uint64_t childId=0;
            for (auto *w: windows_) if (w->parentSurface()==parent) { childId=w->surface(); break; }
            if (!childId) return;
            if (auto *child=windows_.value(childId,nullptr)) child->retired();
        }
    }
    void failConnection(int code)
    {
        if (closed_) return;
        qCritical("Dunit multi QPA: native operation failed (%d)", code);
        closed_ = true;
        timer_.stop();
        pendingKey_.reset();
        const auto all=windows_.values();
        windows_.clear();focusedId_=0;modifiers_=Qt::NoModifier;pendingBlur_=false;
        QWindowSystemInterface::handleFocusWindowChanged(nullptr);
        for (auto *w:all) w->loseTransport();
        (void)dunit_qpa_multi_disconnect();
        QCoreApplication::exit(1);
    }
    void dispatch(const dunit_qpa_multi_event_t &ev, const QString &text = {})
    {
        if (ev.kind == DUNIT_MULTI_SCREEN) { screen_->update(ev.screen); return; }
        if (auto *target=windows_.value(ev.surface, nullptr)) target->event(ev,text);
    }
    void flushPendingKey()
    {
        if (!pendingKey_) return;
        const auto event=*pendingKey_;pendingKey_.reset();
        dispatch(event);
    }
    void pump()
    {
        if (closed_) return;
        // Hold one physical key briefly so its causative, same-frame ASCII
        // text can be merged into a SINGLE Qt KeyPress. Never synthesize a
        // second press, and never attach text to a different surface.
        bool startedWithPending=pendingKey_.has_value();
        bool startedWithBlur=pendingBlur_;
        for (int i=0;i<32;++i) {
            dunit_qpa_multi_event_t ev{};
            const int status=dunit_qpa_multi_next_event(&ev);
            if (status==0) {
                if (startedWithPending) flushPendingKey();
                if (startedWithBlur && pendingBlur_) {
                    pendingBlur_=false;
                    QWindowSystemInterface::handleFocusWindowChanged(nullptr);
                }
                return;
            }
            if (status<0) { failConnection(status); return; }
            if (pendingKey_) {
                if (ev.kind==DUNIT_MULTI_TEXT && ev.surface==pendingKey_->surface
                    && ev.time_ns==pendingKey_->time_ns && ev.text_len<=160) {
                    const auto physical=*pendingKey_;pendingKey_.reset();
                    dispatch(physical,QString::fromUtf8(reinterpret_cast<const char *>(ev.text), int(ev.text_len)));
                    startedWithPending=false;
                    continue;
                }
                flushPendingKey();startedWithPending=false;
            }
            if (ev.kind==DUNIT_MULTI_KEY && (ev.flags&1)) pendingKey_=ev;
            else if (ev.kind!=DUNIT_MULTI_TEXT) dispatch(ev);
            if (!pendingBlur_ || ev.kind==DUNIT_MULTI_KEY_LEAVE) startedWithBlur=false;
            if (closed_) return;
        }
    }
private:
    Screen *screen_;
    mutable FontDatabase fonts_;
#if QT_CONFIG(clipboard)
    mutable ScopedClipboard clipboard_;
#endif
    QTimer timer_;
    QHash<uint64_t,Window *> windows_;
    std::optional<dunit_qpa_multi_event_t> pendingKey_;
    Qt::KeyboardModifiers modifiers_;
    uint64_t focusedId_=0;
    WId nextQtId_=1;
    bool closed_=false,pendingBlur_=false;
    const bool related_,modal_,clipboardEnabled_;
};

#if QT_CONFIG(clipboard)
bool ScopedClipboard::supportsMode(QClipboard::Mode mode) const
{
    // Do not call the base QPA implementation: its default is a process-
    // local clipboard, which would falsely appear to work without bit8.
    return mode==QClipboard::Clipboard && integration_->supportsClipboard();
}
QMimeData *ScopedClipboard::mimeData(QClipboard::Mode mode)
{
    const auto id=integration_->clipboardSurface();
    if (!supportsMode(mode) || !id) { returned_.reset(); return nullptr; }
    std::array<uint8_t,192> bytes{};
    size_t written=0;uint32_t present=0;
    const int status=dunit_qpa_multi_clipboard_get(id,bytes.data(),bytes.size(),&written,&present);
    if (status!=0) {returned_.reset();integration_->clipboardFailure(status);return nullptr;}
    if (present>1||written>bytes.size()||(!present&&written)||(present&&!written)) {
        returned_.reset();integration_->clipboardFailure(-5);return nullptr;
    }
    if (!present) { returned_.reset();return nullptr; }
    const QString text=QString::fromUtf8(reinterpret_cast<const char *>(bytes.data()),qsizetype(written));
    if(!returned_||returned_->text()!=text){
        returned_=std::make_unique<QMimeData>();
        returned_->setText(text);
    }
    return returned_.get();
}
void ScopedClipboard::setMimeData(QMimeData *data,QClipboard::Mode mode)
{
    // Qt transfers ownership upon setMimeData. Do not retain local outgoing
    // content or create a synthetic successful change for a denied request.
    if (data==returned_.get()) returned_.release();
    std::unique_ptr<QMimeData> incoming(data);
    const auto id=integration_->clipboardSurface();
    if (!supportsMode(mode)||!id) return;
    if (incoming&&!incoming->hasText()) {
        qWarning("Dunit QPA: non-text clipboard representation unsupported");return;
    }
    const QString text=incoming?incoming->text():QString();
    if (text.size()>192) {qWarning("Dunit QPA: scoped clipboard text exceeds 192 UTF-8 bytes");return;}
    const QByteArray bytes=text.toUtf8();
    if (bytes.size()>192||bytes.contains('\0')) {qWarning("Dunit QPA: scoped clipboard text invalid or too large");return;}
    const int status=dunit_qpa_multi_clipboard_set(id,reinterpret_cast<const uint8_t *>(bytes.constData()),size_t(bytes.size()));
    if (status!=0) {integration_->clipboardFailure(status);return;}
    returned_.reset();
    emitChanged(mode);
}
#endif

Window::Window(QWindow *window, Integration *integration)
    : QPlatformWindow(window),integration_(integration),qtId_(integration->allocateQtId()),requested_(geometry()) {}
Window::~Window()
{
    QObject::disconnect(modalityChanged_);QObject::disconnect(transientChanged_);
    closeSurface();
}
void Window::initialize()
{
    QPlatformWindow::initialize();
    // Native related roles are immutable. If Qt changes its relationship
    // while mapped, close this exact surface instead of keeping a stale
    // modal grant or silently downgrading the user's modality.
    modalityChanged_=QObject::connect(window(),&QWindow::modalityChanged,window(),[this](Qt::WindowModality m) {
        if (opened() && m!=nativeModality_) {
            qWarning("Dunit modal QPA: mapped modality change requires hide/show");
            window()->setVisible(false);
        }
    });
    transientChanged_=QObject::connect(window(),&QWindow::transientParentChanged,window(),[this](QWindow *next) {
        if (!opened()) return;
        auto *parent=integration_->mappedParent(next);
        if ((parent?parent->surface():0)!=parentSurface_) {
            qWarning("Dunit modal QPA: mapped transient parent change requires hide/show");
            window()->setVisible(false);
        }
    });
}

void Window::setGeometry(const QRect &requested)
{
    // DWM owns placement. Before create, keep requested raster dimensions.
    // Once mapped, report only measured origin and acknowledged raster size.
    if (!opened()) {
        requested_=requested;
        const bool related=window()->transientParent() || window()->type()==Qt::Popup || window()->modality()!=Qt::NonModal;
        QPlatformWindow::setGeometry(related?requested:QRect(QPoint(),requested.size()));
    }
    else QWindowSystemInterface::handleGeometryChange(window(),geometry());
}
void Window::setWindowTitle(const QString &title)
{
    if (!opened()) return; // initial show reads current Qt title
    // At most 160 UTF-16 code units can fit a 160-byte UTF-8 wire title.
    // Replace embedded NUL and trim only at a UTF-8 code point boundary.
    QByteArray bytes=title.left(160).toUtf8();
    bytes.replace('\0',' ');
    if (bytes.size()>160) {
        qsizetype cut=160;
        while (cut>0 && (static_cast<unsigned char>(bytes.at(cut))&0xc0)==0x80) --cut;
        bytes.truncate(cut);
    }
    const int status=dunit_qpa_multi_set_title(surface_,
        reinterpret_cast<const uint8_t *>(bytes.constData()),size_t(bytes.size()));
    if (status==0) return;
    if (status==-22 || status==-95) {
        qWarning("Dunit QPA: scoped title update refused (%d)",status);
        return;
    }
    fail(status);
}
void Window::applySize(QSize actual)
{
    rasterSize_=actual;
    const QRect r(positioned_?displayed_.topLeft():parentSurface_?requested_.topLeft():QPoint(),actual);
    QPlatformWindow::setGeometry(r);
    QWindowSystemInterface::handleGeometryChange(window(),r);
    if (exposed_) QWindowSystemInterface::handleExposeEvent(window(),QRegion(QRect(QPoint(),actual)));
}
void Window::closeSurface()
{
    if (!opened()) return;
    const auto id=surface_;
    integration_->closeChildren(id);
    if (!opened()) return;
    surface_=0;parentSurface_=0;nativeModality_=Qt::NonModal;exposed_=false;entered_=false;focused_=false;positioned_=false;buttons_=Qt::NoButton;
    integration_->forget(id,this);
    if (!integration_->closed()) {
        const int status=dunit_qpa_multi_destroy(id);
        if (status!=0) integration_->failConnection(status);
    }
}
void Window::setVisible(bool visible)
{
    if (!visible) {
        relatedDeferred_=false;++showGeneration_;
        closeSurface();
        QWindowSystemInterface::handleExposeEvent(window(),QRegion());
        return;
    }
    if (opened()) return;
    const QSize requested=geometry().size();
    if (requested.isEmpty()||requested.width()>4096||requested.height()>4096)
        qFatal("Dunit multi QPA: explicit bounded initial window size required");
    const auto modality=window()->modality();
    if (modality!=Qt::NonModal && (!integration_->supportsModal() || window()->type()==Qt::Popup)) {
        qWarning("Dunit modal QPA: requested modality unsupported or incompatible with popup role");
        window()->setVisible(false);QWindowSystemInterface::handleCloseEvent(window());return;
    }
    uint64_t id=0,parentId=0;uint32_t nativeRole=0;
    dunit_qpa_size_t actual{};
    int status=0;
    const auto type=window()->type();
    const bool isRelated=window()->transientParent() || type==Qt::Popup || modality!=Qt::NonModal;
    if (isRelated && !integration_->mappedParent(window()->transientParent()) && !relatedDeferred_
        && integration_->supportsRelated()) {
        // QWidget/QMenu can assign QWindow's transientParent during its show
        // event, after the platform setVisible callback. Offer exactly one
        // bounded deferred turn, never guess from process focus/global state.
        relatedDeferred_=true;
        auto *owner=window();
        const auto generation=showGeneration_;
        QTimer::singleShot(0,owner,[this,owner,generation] {
            if (owner->handle()==this && owner->isVisible() && generation==showGeneration_)
                setVisible(true);
        });
        return;
    }
    if (isRelated) {
        auto *parent=integration_->mappedParent(window()->transientParent());
        if (!integration_->supportsRelated() || !parent) {
            qWarning("Dunit related QPA: related window refused; feature=%d parent=%d mapped=%d",int(integration_->supportsRelated()),int(window()->transientParent()!=nullptr),int(parent!=nullptr));
            window()->setVisible(false);QWindowSystemInterface::handleCloseEvent(window());return;
        }
        parentId=parent->surface();
        const qint64 x=qint64(requested_.x())-parent->displayed_.x(),y=qint64(requested_.y())-parent->displayed_.y();
        if (x < -16384 || x > 16384 || y < -16384 || y > 16384) {
            qWarning("Dunit related QPA: parent-local placement outside native bounds");
            window()->setVisible(false);QWindowSystemInterface::handleCloseEvent(window());return;
        }
        nativeRole=modality==Qt::WindowModal?DUNIT_RELATED_WINDOW_MODAL:
            modality==Qt::ApplicationModal?DUNIT_RELATED_APPLICATION_MODAL:
            type==Qt::Popup?DUNIT_RELATED_POPUP:DUNIT_RELATED_TRANSIENT;
        status=dunit_qpa_multi_open_related(parentId,nativeRole,int32_t(x),int32_t(y),uint32_t(requested.width()),uint32_t(requested.height()),&id,&actual);
    } else {
        status=dunit_qpa_multi_open(uint32_t(requested.width()),uint32_t(requested.height()),&id,&actual);
    }
    if (status!=0){
        if (status==-28 || status==-22 || status==-16 || status==-95) {
            qWarning("Dunit multi QPA: top-level creation refused (%d)",status);
            window()->setVisible(false);QWindowSystemInterface::handleCloseEvent(window());return;
        }
        fail(status);return;
    }
    surface_=id;parentSurface_=parentId;nativeModality_=modality;integration_->registerSurface(id,this);
    qInfo("[DUNIT-QPA] created qt=%llu native=%llu parent=%llu role=%u",
          static_cast<unsigned long long>(qtId_),static_cast<unsigned long long>(surface_),
          static_cast<unsigned long long>(parentSurface_),unsigned(nativeRole));
    setWindowTitle(window()->title());
    if (!opened()) return;
    exposed_=true;
    applySize(size(actual));
}
void Window::retired()
{
    const auto id=surface_;
    integration_->retireChildren(id);
    surface_=0;parentSurface_=0;nativeModality_=Qt::NonModal;exposed_=false;entered_=false;focused_=false;positioned_=false;buttons_=Qt::NoButton;
    integration_->forget(id,this);
    QWindowSystemInterface::handleExposeEvent(window(),QRegion());
    // Native cleanup already happened. No additional destroy/disconnect and
    // no fabricated mapped state; the Qt window may create a new surface
    // only through a later explicit show.
    window()->setVisible(false);
    QWindowSystemInterface::handleCloseEvent(window());
}
void Window::loseTransport()
{
    surface_=0;parentSurface_=0;nativeModality_=Qt::NonModal;exposed_=false;entered_=false;focused_=false;positioned_=false;buttons_=Qt::NoButton;
    QWindowSystemInterface::handleExposeEvent(window(),QRegion());
}
void Window::fail(int code) { integration_->failConnection(code); }
QPointF Window::globalPoint(QPointF local) const
{
    // DGUI local positions are raster coordinates; the measured displayed
    // content rect may be temporarily scaled during an ordinary resize.
    if (!positioned_||rasterSize_.isEmpty()) return local;
    return QPointF(displayed_.x()+local.x()*displayed_.width()/rasterSize_.width(),
                   displayed_.y()+local.y()*displayed_.height()/rasterSize_.height());
}
void Window::event(const dunit_qpa_multi_event_t &ev,const QString &text)
{
    switch (ev.kind) {
    case DUNIT_MULTI_RESIZE: applySize(size(ev.size));return;
    case DUNIT_MULTI_GEOMETRY:
        positioned_=(ev.flags&1)!=0;
        displayed_=rect(ev.geometry);
        if (positioned_) {
            const QRect r(displayed_.topLeft(),rasterSize_);
            if (geometry()!=r) {
                QPlatformWindow::setGeometry(r);
                QWindowSystemInterface::handleGeometryChange(window(),r);
            }
        }
        return;
    case DUNIT_MULTI_CLOSE: QWindowSystemInterface::handleCloseEvent(window());return;
    case DUNIT_MULTI_KEY_ENTER:
        focused_=true;integration_->focus(surface_);integration_->setKeyboardModifiers(ev.modifiers);
        QWindowSystemInterface::handleFocusWindowChanged(window());return;
    case DUNIT_MULTI_KEY_LEAVE:
        focused_=false;integration_->blur(surface_);return;
    case DUNIT_MULTI_KEY:{
        const bool down=(ev.flags&1)!=0;
        integration_->setKeyboardModifiers(ev.modifiers);
        QWindowSystemInterface::handleKeyEvent(window(),down?QEvent::KeyPress:QEvent::KeyRelease,
            keyFor(ev.value),mods(ev.modifiers),down?text:QString(),(ev.flags&2)!=0);
        return;
    }
    case DUNIT_MULTI_POINTER_ENTER:
        lastPointer_=QPointF(qreal(ev.x)/256.0,qreal(ev.y)/256.0);entered_=true;
        QWindowSystemInterface::handleEnterEvent(window(),lastPointer_,globalPoint(lastPointer_));return;
    case DUNIT_MULTI_POINTER_LEAVE:
        entered_=false;buttons_=Qt::NoButton;QWindowSystemInterface::handleLeaveEvent(window());return;
    case DUNIT_MULTI_POINTER_MOTION:
        lastPointer_=QPointF(qreal(ev.x)/256.0,qreal(ev.y)/256.0);
        QWindowSystemInterface::handleMouseEvent(window(),lastPointer_,globalPoint(lastPointer_),
            buttons_,Qt::NoButton,QEvent::MouseMove,integration_->keyboardModifiers());return;
    case DUNIT_MULTI_POINTER_BUTTON:{
        const auto button=mouseButton(ev.value);
        if (button==Qt::NoButton)return;
        const bool down=(ev.flags&1)!=0;
        if (down)buttons_|=button;else buttons_&=~button;
        QWindowSystemInterface::handleMouseEvent(window(),lastPointer_,globalPoint(lastPointer_),
            buttons_,button,down?QEvent::MouseButtonPress:QEvent::MouseButtonRelease,integration_->keyboardModifiers());
        return;
    }
    case DUNIT_MULTI_POINTER_AXIS:
        QWindowSystemInterface::handleWheelEvent(window(),lastPointer_,globalPoint(lastPointer_),QPoint(),
            QPoint(-120*qBound(-32,ev.x/256,32),-120*qBound(-32,ev.y/256,32)),integration_->keyboardModifiers());return;
    default:return;
    }
}
} // namespace

class QDunitIntegrationPlugin final : public QPlatformIntegrationPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QPlatformIntegrationFactoryInterface_iid FILE "dunit.json")
public:
    QPlatformIntegration *create(const QString &key,const QStringList &) override
    {
        if (key.compare(QStringLiteral("dunit"),Qt::CaseInsensitive)!=0)return nullptr;
        dunit_qpa_screen_t screen{};
        const int init=dunit_qpa_multi_init();
        if(init!=0){qCritical("Dunit multi QPA: owner initialization failed (%d)",init);return nullptr;}
        uint32_t related=0,modal=0,clipboard=0;
        const int status=dunit_qpa_multi_connect_clipboard(&screen,&related,&modal,&clipboard);
        if(status!=0 || related>1 || modal>1 || clipboard>1 || (modal && !related)){qCritical("Dunit QPA: authenticated multi/screen handshake failed (%d)",status);return nullptr;}
        return new Integration(screen,related!=0,modal!=0,clipboard!=0);
    }
};
QT_END_NAMESPACE
#include "qdunit.moc"
