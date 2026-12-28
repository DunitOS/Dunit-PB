// Dunit test launcher. The Qt upstream example QML and ContactModel are unchanged.
#include <QtCore/QDebug>
#include <QtCore/QThread>
#include <QtCore/QTimer>
#include <QtCore/QtPlugin>
#include <QtGui/QGuiApplication>
#include <QtGui/QImage>
#include <QtQml/QQmlApplicationEngine>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>
#include <QtQuick/QSGRendererInterface>
#include <QtQuickControls2/QQuickStyle>
#include <dunit/main-stack.h>
#include <sys/auxv.h>
#include <cstdio>
#include <pthread.h>
#include <cstdint>
#include "contactmodel.h"
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)
Q_IMPORT_PLUGIN(QtQuick2Plugin)
Q_IMPORT_PLUGIN(QtQmlPlugin)
Q_IMPORT_PLUGIN(QtQmlModelsPlugin)
Q_IMPORT_PLUGIN(QtQuickLayoutsPlugin)
Q_IMPORT_PLUGIN(QtQuickTemplates2Plugin)
Q_IMPORT_PLUGIN(QtQuickControls2ImplPlugin)
Q_IMPORT_PLUGIN(QtQuickControls2Plugin)
Q_IMPORT_PLUGIN(QtQuickControls2BasicStylePlugin)
Q_IMPORT_PLUGIN(QtQuickControls2BasicStyleImplPlugin)
Q_IMPORT_PLUGIN(QtQuick_Controls_NativePlugin)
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
        std::printf("[QT-CONTACT-STRICT] main stack size=%lu guard=%lu auxv pthread attributes verified phase=%s\n",(unsigned long)size,(unsigned long)guard,phase);
        std::fflush(stdout);
    }
    return ok;
}
static int fail(const char *msg) { qCritical("[QT-CONTACT] FAIL %s",msg);return 1; }
static QQuickItem *findContact(QQuickItem *item){
    if(item->property("fullName").toString()==QStringLiteral("Angel Hogan") && item->property("checked").isValid())return item;
    for(auto *child:item->childItems())if(auto *result=findContact(child))return result;
    return nullptr;
}
static QQuickItem *findVisibleLabel(QQuickItem *item,const QString &label){
    if(item->isVisible() && item->property("text").toString()==label)return item;
    for(auto *child:item->childItems())if(auto *result=findVisibleLabel(child,label))return result;
    return nullptr;
}
int main(int argc,char **argv) {
    const pthread_t initial=pthread_self();
    if(!check_stack("before"))return fail("strict initial stack");
    QGuiApplication app(argc,argv);
    if(!pthread_equal(initial,pthread_self()) || !QThread::isMainThread() || app.platformName()!=QStringLiteral("dunit"))return fail("ordinary Qt GUI main identity/platform");
    qInfo("[QT-CONTACT-STRICT] initial pthread unchanged; QThread::isMainThread=true");
    qputenv("QSG_RENDER_LOOP",QByteArray("basic")); QQuickWindow::setSceneGraphBackend(QStringLiteral("software")); QQuickStyle::setStyle(QStringLiteral("Basic"));
    qmlRegisterType<ContactModel>("contactlist",1,0,"ContactModel");
    QQmlApplicationEngine engine; engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
    engine.addImportPath(QStringLiteral("qrc:/qt-project.org/imports"));
    engine.loadFromModule("contactlist","ContactList");
    if(engine.rootObjects().size()!=1)return fail("original example component");
    auto *window=qobject_cast<QQuickWindow*>(engine.rootObjects().first()); if(!window)return fail("original ApplicationWindow");
    unsigned frames=0,armedFrame=0;QObject::connect(window,&QQuickWindow::frameSwapped,&app,[&]{++frames;});
    bool armed=false,clicked=false;int oldHeight=0;QImage snapshot;QTimer poll;
    QObject::connect(&poll,&QTimer::timeout,&app,[&]{
        if(!window->isExposed()||frames==0||window->x()<=0||window->y()<=0)return;
        auto *delegate=findContact(window->contentItem()); if(!delegate)return;
        const QString address=QStringLiteral("Chapel St. 368 "),city=QStringLiteral("Clearwater"),number=QStringLiteral("0311 1823993");
        if(!armed){
            if(window->rendererInterface()->graphicsApi()!=QSGRendererInterface::Software||QQuickStyle::name()!=QStringLiteral("Basic")||window->title()!=QStringLiteral("Contact List")) {qCritical("[QT-CONTACT] FAIL backend/style/title");app.exit(2);return;}
            if(delegate->property("checked").toBool()||findVisibleLabel(delegate,address)||findVisibleLabel(delegate,city)||findVisibleLabel(delegate,number)){qCritical("[QT-CONTACT] FAIL initial collapsed model state");app.exit(2);return;}
            if(delegate->property("address").toString()!=address||delegate->property("city").toString()!=city||delegate->property("number").toString()!=number){qCritical("[QT-CONTACT] FAIL actual model data");app.exit(2);return;}
            snapshot=window->grabWindow(); if(snapshot.size()!=QSize(320,480)){qCritical("[QT-CONTACT] FAIL initial readback");app.exit(2);return;}
            oldHeight=qRound(delegate->height()); auto geo=window->geometry(); auto loc=delegate->mapToScene(QPointF(0,0));
            qInfo("[QT-CONTACT] mapped %d %d %d %d delegate %d %d %d %d",geo.x(),geo.y(),geo.width(),geo.height(),qRound(loc.x()),qRound(loc.y()),qRound(delegate->width()),oldHeight);
            qInfo("[QT-CONTACT] original contact model and collapsed delegate ready"); armedFrame=frames;armed=true;
        }else if(!clicked&&delegate->property("checked").toBool()&&frames>armedFrame&&delegate->height()>oldHeight){
            if(!findVisibleLabel(delegate,address)||!findVisibleLabel(delegate,city)||!findVisibleLabel(delegate,number))return;
            const QImage after=window->grabWindow();if(after.size()!=snapshot.size()||after==snapshot){qCritical("[QT-CONTACT] FAIL unchanged expanded readback");app.exit(2);return;}
            qInfo("[QT-CONTACT] PASS actual upstream delegate expanded %d->%d with all 3 original contact fields",oldHeight,qRound(delegate->height()));clicked=true;
            QTimer::singleShot(3000,&app,[&]{window->close();app.quit();});
        }
    });poll.start(100);
    QTimer::singleShot(30000,&app,[&]{if(!clicked){qCritical("[QT-CONTACT] FAIL input timed out");app.exit(3);}});
    const int result=app.exec();
    if(result || !clicked)return fail("normal scene exit or actual click");
    if(!pthread_equal(initial,pthread_self()) || !QThread::isMainThread() || !check_stack("after"))return fail("strict final main stack");
    qInfo("[QT-CONTACT-STRICT] ordinary initial GUI thread exited cleanly");
    return 0;
}
