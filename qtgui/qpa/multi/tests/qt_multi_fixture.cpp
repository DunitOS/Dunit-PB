#include <QtCore/QTimer>
#include <QtCore/QDebug>
#include <QtCore/QtPlugin>
#include <QtGui/QGuiApplication>
#include <QtGui/QWindow>
#include <QtGui/QScreen>
#include <QtGui/QBackingStore>
#include <QtGui/QPainter>
#include <QtGui/QExposeEvent>
#include <QtGui/QResizeEvent>
#include <QtGui/QMoveEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QKeyEvent>
#include <QtGui/QCloseEvent>
#include <unistd.h>
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)

struct Shared { bool aClosed=false; };
class Fixture final : public QWindow
{
public:
    Fixture(char name, QColor color, QSize initial, Shared &state)
        : store_(this), name_(name), color_(color), initial_(initial), state_(state)
    {
        setSurfaceType(QSurface::RasterSurface);
        setTitle(QString(QLatin1Char(name)));
        resize(initial);
    }
    void exposeEvent(QExposeEvent *) override { if (isExposed()) paint(); }
    void resizeEvent(QResizeEvent *) override
    {
        if (closed_) return;
        if (isExposed()) paint();
        if (size() != initial_) {
            resized_=true;
            qInfo("[QT-MULTI] resize %c id=%llu %dx%d",name_,id(),width(),height());
        }
        logGeometry();
    }
    void moveEvent(QMoveEvent *) override { logGeometry(); }
    void focusInEvent(QFocusEvent *) override { qInfo("[QT-MULTI] focus %c id=%llu",name_,id()); }
    void focusOutEvent(QFocusEvent *) override { qInfo("[QT-MULTI] blur %c id=%llu",name_,id()); }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button()!=Qt::LeftButton) return;
        qInfo("[QT-MULTI] pointer-down %c id=%llu local=%d,%d global=%d,%d",name_,id(),
            int(e->position().x()),int(e->position().y()),int(e->globalPosition().x()),int(e->globalPosition().y()));
        if (!click_) {
            click_=true;
            paint();
            qInfo("[QT-MULTI] click %c id=%llu",name_,id());
        }
    }
    void keyPressEvent(QKeyEvent *e) override
    {
        if (e->isAutoRepeat())return;
        if (e->key()==Qt::Key_A || e->key()==Qt::Key_B || e->key()==Qt::Key_C) {
            const char expected=name_=='A'?'a':state_.aClosed?'c':'b';
            const auto key=Qt::Key_A+(expected-'a');
            if (e->key()!=key || e->text()!=QString(QLatin1Char(expected))) {
                qCritical("[QT-MULTI] FAIL wrong scoped key/text target=%c key=%d text=%s",name_,e->key(),qPrintable(e->text()));
                QCoreApplication::exit(5); return;
            }
            if (expected=='c') {
                survivor_=true;paint();
                qInfo("[QT-MULTI] survivor B usage=6 text=c");
            } else {
                typed_=true;paint();
                qInfo("[QT-MULTI] key %c usage=%d text=%c",name_,expected-'a'+4,expected);
            }
        }
    }
    void closeEvent(QCloseEvent *e) override
    {
        if (closed_) { e->accept(); return; }
        const bool ok=click_ && typed_ && (name_=='A'?resized_:(state_.aClosed && survivor_));
        if (!ok) {
            qCritical("[QT-MULTI] FAIL close before verified input %c",name_);
            e->ignore();QCoreApplication::exit(6);return;
        }
        closed_=true;
        qInfo("[QT-MULTI] closed %c id=%llu",name_,id());
        if (name_=='A') state_.aClosed=true;
        else qInfo("[QT-MULTI] OK distinct top-level focus input resize scoped close");
        e->accept();
    }
private:
    unsigned long long id() const { return static_cast<unsigned long long>(winId()); }
    void logGeometry()
    {
        // QPA reports measured content origin only after a real mapped
        // SurfaceGeometry event. Before that, position is (0,0).
        if (winId() && (x()!=0 || y()!=0))
            qInfo("[QT-MULTI] geometry %c id=%llu %d %d %d %d mapped=1",name_,id(),x(),y(),width(),height());
    }
    void paint()
    {
        if (!isExposed() || size().isEmpty()) return;
        const QRect area(QPoint(),size());
        store_.resize(size());
        store_.beginPaint(QRegion(area));
        QPainter p(store_.paintDevice());
        p.fillRect(area,color_);
        p.fillRect(QRect(18,18,28,28),click_?QColor(230,244,160):QColor(37,38,48));
        p.fillRect(QRect(54,18,28,28),typed_?QColor(253,253,253):QColor(37,38,48));
        p.fillRect(QRect(90,18,28,28),survivor_?QColor(140,255,129):QColor(37,38,48));
        p.end();
        store_.endPaint();
        store_.flush(QRegion(area));
        qInfo("[QT-MULTI] frame %c id=%llu %dx%d click=%d typed=%d survivor=%d",name_,id(),width(),height(),int(click_),int(typed_),int(survivor_));
        logGeometry();
    }
    QBackingStore store_;
    char name_;
    QColor color_;
    QSize initial_;
    Shared &state_;
    bool click_=false,typed_=false,survivor_=false,resized_=false,closed_=false;
};
int main(int argc,char **argv)
{
    QGuiApplication app(argc,argv);
    const auto *screen=app.primaryScreen();
    if (!screen || app.platformName()!=QStringLiteral("dunit") || !screen->geometry().contains(screen->availableGeometry())) return 2;
    qInfo("[QT-MULTI] platform=dunit pid=%ld screen=%dx%d",long(getpid()),screen->geometry().width(),screen->geometry().height());
    Shared state;
    Fixture a('A',QColor(224,80,48),QSize(400,280),state),b('B',QColor(25,143,188),QSize(360,240),state);
    a.show();
    b.show();
    if (!a.winId() || !b.winId() || a.winId()==b.winId()) return 3;
    qInfo("[QT-MULTI] both id_a=%llu id_b=%llu pid=%ld",static_cast<unsigned long long>(a.winId()),static_cast<unsigned long long>(b.winId()),long(getpid()));
    QTimer::singleShot(120000,&app,[]{qCritical("[QT-MULTI] FAIL timeout");QCoreApplication::exit(7);});
    return app.exec();
}
