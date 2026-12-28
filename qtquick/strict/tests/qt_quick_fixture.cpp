#include <QtCore/QDebug>
#include <QtCore/QThread>
#include <QtCore/QTimer>
#include <QtCore/QtPlugin>
#include <QtGui/QGuiApplication>
#include <QtGui/QImage>
#include <QtQml/QQmlEngine>
#include <QtQml/QQmlComponent>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>
#include <QtQuick/QSGRendererInterface>
#include <dunit/main-stack.h>
#include <sys/auxv.h>
#include <cstdio>
#include <pthread.h>
#include <cstdint>
#include <memory>
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)
Q_IMPORT_PLUGIN(QtQuick2Plugin)
Q_IMPORT_PLUGIN(QtQmlPlugin)
Q_IMPORT_PLUGIN(QtQmlModelsPlugin)
static const QByteArray scene=R"QML(
import QtQuick
Rectangle {
    width: 320
    height: 240
    color: "#203040"
    property int clickCount: 0
    Rectangle { x: 30; y: 30; width: 100; height: 80; color: "#e64466" }
    Rectangle {
        x: 170; y: 30; width: 100; height: 80
        color: parent.clickCount === 0 ? "#276bd9" : "#31cb78"
        MouseArea { anchors.fill: parent; onClicked: parent.parent.clickCount += 1 }
    }
    Rectangle { x: 30; y: 150; width: 240; height: 50; color: "#f0bf38" }
}
)QML";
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
        std::printf("[QT-QUICK-STRICT] main stack size=%lu guard=%lu auxv pthread attributes verified phase=%s\n",(unsigned long)size,(unsigned long)guard,phase);
        std::fflush(stdout);
    }
    return ok;
}
static int fail(const char *msg) { qCritical("[QT-QUICK] FAIL %s",msg);return 1; }
static bool exact(const QImage &im,bool clicked) {
    return im.size()==QSize(320,240)
        && im.pixelColor(10,10)==QColor("#203040")
        && im.pixelColor(80,60)==QColor("#e64466")
        && im.pixelColor(220,70)==QColor(clicked?"#31cb78":"#276bd9")
        && im.pixelColor(160,170)==QColor("#f0bf38");
}
int main(int argc,char **argv) {
    const pthread_t initial=pthread_self();
    if(!check_stack("before"))return fail("strict initial stack");
    QGuiApplication app(argc,argv);
    if(!pthread_equal(initial,pthread_self()) || !QThread::isMainThread() || app.platformName()!=QStringLiteral("dunit"))return fail("ordinary Qt GUI main identity/platform");
    qInfo("[QT-QUICK-STRICT] initial pthread unchanged; QThread::isMainThread=true");
    qputenv("QSG_RENDER_LOOP",QByteArray("basic"));
    QQuickWindow::setSceneGraphBackend(QStringLiteral("software"));
    QQmlEngine engine;
    engine.addImportPath(QStringLiteral("qrc:/qt-project.org/imports"));
    QQmlComponent component(&engine);
    component.setData(scene,QUrl(QStringLiteral("qrc:/DunitQuickWitness.qml")));
    if(!component.isReady()) {
        for(const auto &error:component.errors())qCritical()<<error.toString();
        return fail("QQmlComponent readiness");
    }
    QQuickWindow window;
    const std::unique_ptr<QObject> object(component.create());
    auto *item=qobject_cast<QQuickItem*>(object.get());
    if(!item) return fail("QML root item");
    item->setParentItem(window.contentItem());
    window.setTitle(QStringLiteral("Native Qt Quick software witness"));
    window.resize(320,240);
    unsigned frameCount=0,armedFrameCount=0;
    QObject::connect(&window,&QQuickWindow::frameSwapped,&app,[&]{++frameCount;});
    window.show();
    QImage firstSnapshot;
    bool armed=false,clicked=false;
    QTimer poll;
    QObject::connect(&poll,&QTimer::timeout,&app,[&]{
        if(!armed) {
            if(!window.isExposed() || frameCount==0 || window.x()<=0 || window.y()<=0) return;
            if(window.rendererInterface()->graphicsApi()!=QSGRendererInterface::Software) {
                qCritical("[QT-QUICK] FAIL backend is not Software");app.exit(2);return;
            }
            const auto grabbed=window.grabWindow();
            if(!exact(grabbed,false)) {qCritical("[QT-QUICK] FAIL initial window readback");app.exit(2);return;}
            firstSnapshot=grabbed;
            qInfo("[QT-QUICK] initial window readback exact");
            const auto g=window.geometry();
            qInfo("[QT-QUICK] mapped %d %d %d %d",g.x(),g.y(),g.width(),g.height());
            qInfo("[QT-QUICK] initial real software renderer frame");
            armedFrameCount=frameCount;
            armed=true;
        } else if(!clicked && item->property("clickCount").toInt()==1 && frameCount>armedFrameCount) {
            const auto grabbed=window.grabWindow();
            if(!exact(grabbed,true)) {qCritical("[QT-QUICK] FAIL updated window readback");app.exit(2);return;}
            if(!exact(firstSnapshot,false)){qCritical("[QT-QUICK] FAIL retained original readback mutated");app.exit(2);return;}
            qInfo("[QT-QUICK] updated window readback exact; retained original exact");
            qInfo("[QT-QUICK] PASS real MouseArea input reactive color and software frame");
            clicked=true;
            QTimer::singleShot(3000,&app,[&]{window.close();app.quit();});
        }
    });
    poll.start(100);
    QTimer::singleShot(30000,&app,[&]{
        if(!clicked){qCritical("[QT-QUICK] FAIL timed out waiting for scene/input");app.exit(3);}
    });
    const int result=app.exec();
    if(result || !clicked)return fail("normal scene exit or actual click");
    if(!pthread_equal(initial,pthread_self()) || !QThread::isMainThread() || !check_stack("after"))return fail("strict final main stack");
    qInfo("[QT-QUICK-STRICT] ordinary initial GUI thread exited cleanly");
    return 0;
}
