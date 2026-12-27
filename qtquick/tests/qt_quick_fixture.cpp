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
struct Args { int argc; char **argv; };
static void *fail(const char *msg) {
    qCritical("[QT-QUICK] FAIL %s",msg);
    return reinterpret_cast<void*>(uintptr_t(1));
}
static bool exact(const QImage &im,bool clicked) {
    return im.size()==QSize(320,240)
        && im.pixelColor(10,10)==QColor("#203040")
        && im.pixelColor(80,60)==QColor("#e64466")
        && im.pixelColor(220,70)==QColor(clicked?"#31cb78":"#276bd9")
        && im.pixelColor(160,170)==QColor("#f0bf38");
}
static void *guiMain(void *opaque) {
    auto *args=static_cast<Args*>(opaque);
    pthread_attr_t attr;
    if(pthread_getattr_np(pthread_self(),&attr)) return fail("getattr");
    void *base=nullptr; size_t size=0,guard=0;
    int rc=pthread_attr_getstack(&attr,&base,&size);
    int grc=pthread_attr_getguardsize(&attr,&guard);
    pthread_attr_destroy(&attr);
    if(rc || grc || !base || size<2*1024*1024 || guard<4096) return fail("native stack");
    // All Qt GUI and QML operations belong to this single adopted Qt main thread.
    // The ordinary process-entry thread creates the guarded worker and only joins.
    QGuiApplication app(args->argc,args->argv);
    if(!QThread::isMainThread() || app.platformName()!=QStringLiteral("dunit")) return fail("Qt GUI thread/platform");
    qInfo("[QT-QUICK] native Qt GUI thread stack %llu guard %llu",static_cast<unsigned long long>(size),static_cast<unsigned long long>(guard));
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
    bool armed=false,clicked=false;
    QTimer poll;
    QObject::connect(&poll,&QTimer::timeout,&app,[&]{
        if(!armed) {
            if(!window.isExposed() || frameCount==0 || window.x()<=0 || window.y()<=0) return;
            if(window.rendererInterface()->graphicsApi()!=QSGRendererInterface::Software) {
                qCritical("[QT-QUICK] FAIL backend is not Software");app.exit(2);return;
            }
            // QPA backing-store readback is not yet exposed in this exact
            // plugin. Do not fake it: actual host framebuffer is the independent
            // pixel oracle of this candidate. If the readback becomes available,
            // it must agree with the same exact rectangle colors.
            const auto grabbed=window.grabWindow();
            if(grabbed.isNull())
                qInfo("[QT-QUICK] platform backing-store readback unavailable (framebuffer oracle only)");
            else if(!exact(grabbed,false)) {qCritical("[QT-QUICK] FAIL inconsistent window readback");app.exit(2);return;}
            else qInfo("[QT-QUICK] window readback exact");
            const auto g=window.geometry();
            qInfo("[QT-QUICK] mapped %d %d %d %d",g.x(),g.y(),g.width(),g.height());
            qInfo("[QT-QUICK] initial real software renderer frame");
            armedFrameCount=frameCount;
            armed=true;
        } else if(!clicked && item->property("clickCount").toInt()==1 && frameCount>armedFrameCount) {
            const auto grabbed=window.grabWindow();
            if(!grabbed.isNull() && !exact(grabbed,true)) {qCritical("[QT-QUICK] FAIL inconsistent updated readback");app.exit(2);return;}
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
    return result==0 && clicked ? nullptr : reinterpret_cast<void*>(uintptr_t(1));
}
int main(int argc,char **argv)
{
    Args args{argc,argv};
    pthread_attr_t attr; pthread_t worker;
    if(pthread_attr_init(&attr)) return 1;
    if(pthread_attr_setstacksize(&attr,2*1024*1024)||pthread_attr_setguardsize(&attr,4096)) {
        pthread_attr_destroy(&attr); return 2;
    }
    const int rc=pthread_create(&worker,&attr,guiMain,&args);
    pthread_attr_destroy(&attr);
    if(rc) return 3;
    void *result=nullptr;
    if(pthread_join(worker,&result)||result) return 4;
    qInfo("[QT-QUICK] native GUI worker joined cleanly");
    return 0;
}
