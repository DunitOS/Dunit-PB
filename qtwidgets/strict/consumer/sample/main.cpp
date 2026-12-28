#include "panel.h"
#include <QtCore/QFile>
#include <QtCore/QThread>
#include <dunit/main-stack.h>
#include <sys/auxv.h>
#include <pthread.h>
#include <cstdio>
#include <cstdint>
#include <QtCore/QTimer>
#include <QtCore/QDebug>
#include <QtGui/QWindow>
#include <QtGui/QCloseEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStyleFactory>
Panel::Panel(QWidget *parent):QWidget(parent)
{
    resize(420,220);setWindowTitle(QStringLiteral("CMake Qt SDK consumer"));
    QFile input(QStringLiteral(":/fixture/message.txt"));
    if(!input.open(QIODevice::ReadOnly))qFatal("[QT-CMAKE] FAIL bundled application resource");
    resource_=QString::fromUtf8(input.readAll()).trimmed();
    if(resource_!=QStringLiteral("Native CMake resource ready"))qFatal("[QT-CMAKE] FAIL bundled application bytes");
    qInfo("[QT-CMAKE] actual rcc resource exact");
    label_=new QLabel(QStringLiteral("Resource loaded"),this);label_->setGeometry(24,22,360,40);
    button_=new QPushButton(QStringLiteral("Check generated slot"),this);button_->setGeometry(24,85,230,48);
    // String syntax deliberately exercises the genuine moc metaobject slot.
    if(!connect(button_,SIGNAL(clicked()),this,SLOT(activate())))qFatal("[QT-CMAKE] FAIL moc slot");
    auto *timer=new QTimer(this);connect(timer,&QTimer::timeout,this,[this,timer]{
        if(windowHandle()&&windowHandle()->geometry().topLeft()!=QPoint()){
            auto r=windowHandle()->geometry();qInfo("[QT-CMAKE] root %d %d %d %d",r.x(),r.y(),r.width(),r.height());timer->stop();
        }
    });timer->start(100);
}
void Panel::activate(){clicked_=true;label_->setText(resource_);qInfo("[QT-CMAKE] actual clicked moc slot resource exact");}
void Panel::closeEvent(QCloseEvent *e){if(!clicked_){qCritical("[QT-CMAKE] FAIL not clicked");QCoreApplication::exit(5);}else qInfo("[QT-CMAKE] PASS native CMake consumer");QWidget::closeEvent(e);}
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
        std::printf("[QT-CMAKE-STRICT] main stack size=%lu guard=%lu auxv pthread attributes verified phase=%s\n",(unsigned long)size,(unsigned long)guard,phase);
        std::fflush(stdout);
    }
    return ok;
}
int main(int argc,char **argv)
{
    const pthread_t initial=pthread_self();
    if (!check_stack("before")) { std::puts("[QT-CMAKE-STRICT] FAIL before");return 40; }
    QApplication app(argc,argv);
    if (!pthread_equal(initial,pthread_self()) || !QThread::isMainThread() || app.platformName()!=QStringLiteral("dunit")) {
        std::puts("[QT-CMAKE-STRICT] FAIL main identity/platform");return 41;
    }
    qInfo("[QT-CMAKE-STRICT] initial pthread unchanged; QThread::isMainThread=true");
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    Panel panel;
    const WId before=panel.winId();
    if (!before) { std::puts("[QT-CMAKE-STRICT] FAIL zero pre-show WId");return 42; }
    panel.show();
    if (panel.winId()!=before || !panel.windowHandle() || panel.windowHandle()->winId()!=before) {
        std::puts("[QT-CMAKE-STRICT] FAIL unstable WId");return 43;
    }
    qInfo("[QT-CMAKE-STRICT] WId nonzero stable before/after show");
    QTimer::singleShot(120000,&app,[]{qCritical("[QT-CMAKE] FAIL timeout");QCoreApplication::exit(7);});
    const int result=app.exec();
    if (result) return result;
    if (!panel.qualified() || !pthread_equal(initial,pthread_self()) || !QThread::isMainThread() || !check_stack("after")) {
        std::puts("[QT-CMAKE-STRICT] FAIL after"); return 44;
    }
    return 0;
}
