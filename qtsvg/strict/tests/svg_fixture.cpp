#include <QtCore/QTimer>
#include <QtCore/QThread>
#include <dunit/main-stack.h>
#include <sys/auxv.h>
#include <cstdio>
#include <pthread.h>
#include <cstdint>
#include <QtCore/QDebug>
#include <QtCore/QtPlugin>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QWindow>
#include <QtSvg/QSvgRenderer>
#include <QtSvgWidgets/QSvgWidget>
#include <QtWidgets/QApplication>
#include <QtWidgets/QStyleFactory>
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)
Q_IMPORT_PLUGIN(QSvgPlugin)
static const QByteArray svg=R"SVG(<svg xmlns="http://www.w3.org/2000/svg" width="320" height="240" viewBox="0 0 320 240"><rect width="320" height="240" fill="#204060"/><rect x="30" y="30" width="100" height="100" fill="#ea603c"/><circle cx="230" cy="90" r="52" fill="#14c896"/><rect x="30" y="170" width="260" height="40" fill="#f3bd35"/></svg>)SVG";
static bool pixels(const QImage &im)
{
    return im.size()==QSize(320,240)
        && im.pixelColor(10,10)==QColor("#204060")
        && im.pixelColor(80,80)==QColor("#ea603c")
        && im.pixelColor(230,90)==QColor("#14c896")
        && im.pixelColor(160,190)==QColor("#f3bd35");
}
DUNIT_REQUEST_MAIN_STACK_BYTES(DUNIT_MAIN_STACK_MAX);
static bool check_stack(const char *phase)
{
    const auto version=getauxval(DUNIT_AT_STACK_VERSION);
    const auto base=getauxval(DUNIT_AT_STACK_BASE);
    const auto size=getauxval(DUNIT_AT_STACK_SIZE);
    const auto guard=getauxval(DUNIT_AT_STACK_GUARD);
    volatile unsigned char local = 0;
    const uintptr_t at = reinterpret_cast<uintptr_t>(&local);
    if (version!=DUNIT_MAIN_STACK_VERSION || !base || size!=DUNIT_MAIN_STACK_MAX || guard!=DUNIT_MAIN_STACK_PAGE || base%4096 || size%4096 || base+size<base || at<base || at>=base+size)
        return false;
    pthread_attr_t attr; void *address=nullptr; size_t length=0, guard_size=0;
    if (pthread_getattr_np(pthread_self(), &attr)!=0)
        return false;
    bool ok=(!pthread_attr_getstack(&attr,&address,&length) && !pthread_attr_getguardsize(&attr,&guard_size) && reinterpret_cast<uintptr_t>(address)==base && length==size && guard_size==guard);
    if (pthread_attr_destroy(&attr)!=0) return false;
    if (ok) {
        std::printf("[QT-SVG-STRICT] main stack size=%lu guard=%lu auxv pthread attributes verified phase=%s\n",(unsigned long)size,(unsigned long)guard,phase);
        std::fflush(stdout);
    }
    return ok;
}
int main(int argc,char **argv)
{
    const pthread_t initial=pthread_self();
    if(!check_stack("before"))return 1;
    QApplication app(argc,argv);
    if(!pthread_equal(initial,pthread_self()) || !QThread::isMainThread())return 2;
    qInfo("[QT-SVG-STRICT] initial pthread unchanged; QThread::isMainThread=true");
    if(app.platformName()!=QStringLiteral("dunit"))return 2;
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QSvgRenderer r(svg);
    if(!r.isValid()||r.defaultSize()!=QSize(320,240)) return 3;
    QImage raster(320,240,QImage::Format_ARGB32_Premultiplied);
    raster.fill(Qt::transparent);
    {QPainter painter(&raster);r.render(&painter);}
    if(!pixels(raster)){qCritical("[QT-SVG] FAIL renderer");return 4;}
    if(!pixels(QImage::fromData(svg,"SVG"))){qCritical("[QT-SVG] FAIL plugin");return 5;}
    qInfo("[QT-SVG] renderer and imageformat plugin exact pixels");
    QSvgWidget widget;
    widget.load(svg);
    widget.setWindowTitle(QStringLiteral("Qt SVG native widget witness"));
    widget.resize(320,240);
    widget.show();
    QTimer::singleShot(1500,&app,[&]{
        if(!pixels(widget.grab().toImage())) {qCritical("[QT-SVG] FAIL widget grab");app.exit(6);return;}
        const QRect rect=widget.windowHandle()->geometry();
        qInfo("[QT-SVG] mapped %d %d %d %d",rect.x(),rect.y(),rect.width(),rect.height());
        qInfo("[QT-SVG] PASS real QSvgWidget exact pixels");
    });
    QTimer::singleShot(10000,&app,&QCoreApplication::quit);
    const int result=app.exec();
    if(result || !pthread_equal(initial,pthread_self()) || !QThread::isMainThread() || !check_stack("after"))return 7;
    return 0;
}
