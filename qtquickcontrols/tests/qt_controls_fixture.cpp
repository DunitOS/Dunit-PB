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
#include <QtQuickControls2/QQuickStyle>
#include <pthread.h>
#include <cstdint>
#include <memory>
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
static const QByteArray scene=R"QML(
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Rectangle {
    id: root
    width: 360
    height: 220
    color: "#203040"
    property int clickCount: 0
    Text {
        x: 30; y: 8
        text: "Qt Quick Controls • Basic"
        color: "white"
        font.pixelSize: 18
    }
    RowLayout {
        x: 30; y: 38
        width: 300; height: 48
        spacing: 12
        Button {
            objectName: "runButton"
            text: "Run"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 144
            Layout.preferredHeight: 48
            onClicked: root.clickCount += 1
        }
        Button {
            objectName: "resetButton"
            text: "Reset"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 144
            Layout.preferredHeight: 48
            onClicked: root.clickCount = 0
        }
    }
    Text {
        x: 30; y: 105
        color: "white"
        text: "Click count: " + root.clickCount
        font.pixelSize: 18
    }
    Rectangle {
        x: 30; y: 145; width: 300; height: 45
        color: root.clickCount === 0 ? "#276bd9" : "#31cb78"
    }
}
)QML";
struct Args { int argc; char **argv; };
static void *fail(const char *msg) {
    qCritical("[QT-CONTROLS] FAIL %s",msg);
    return reinterpret_cast<void*>(uintptr_t(1));
}
static bool colors(const QImage &im,bool clicked) {
    return im.size()==QSize(360,220)
        && im.pixelColor(10,10)==QColor("#203040")
        && im.pixelColor(350,200)==QColor("#203040")
        && im.pixelColor(180,168)==QColor(clicked?"#31cb78":"#276bd9");
}
static bool layout(QQuickItem *left,QQuickItem *right) {
    return left && right && left->mapToScene(QPointF(0,0))==QPointF(30,38)
        && right->mapToScene(QPointF(0,0))==QPointF(186,38)
        && QSizeF(left->width(),left->height())==QSizeF(144,48)
        && QSizeF(right->width(),right->height())==QSizeF(144,48)
        && left->property("text").toString()==QStringLiteral("Run")
        && right->property("text").toString()==QStringLiteral("Reset")
        && left->property("background").isValid() && left->property("contentItem").isValid()
        && left->isEnabled() && right->isEnabled();
}
static void *guiMain(void *opaque) {
    auto *args=static_cast<Args*>(opaque);
    pthread_attr_t attr;
    if(pthread_getattr_np(pthread_self(),&attr)) return fail("getattr");
    void *base=nullptr; size_t size=0,guard=0;
    int rc=pthread_attr_getstack(&attr,&base,&size), grc=pthread_attr_getguardsize(&attr,&guard);
    pthread_attr_destroy(&attr);
    if(rc || grc || !base || size<2*1024*1024 || guard<4096) return fail("native stack");
    QGuiApplication app(args->argc,args->argv);
    if(!QThread::isMainThread() || app.platformName()!=QStringLiteral("dunit")) return fail("Qt GUI thread/platform");
    qInfo("[QT-CONTROLS] native Qt GUI thread stack %llu guard %llu",static_cast<unsigned long long>(size),static_cast<unsigned long long>(guard));
    qputenv("QSG_RENDER_LOOP",QByteArray("basic"));
    QQuickWindow::setSceneGraphBackend(QStringLiteral("software"));
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    QQmlEngine engine;
    engine.addImportPath(QStringLiteral("qrc:/qt-project.org/imports"));
    QQmlComponent component(&engine);
    component.setData(scene,QUrl(QStringLiteral("qrc:/DunitControlsWitness.qml")));
    if(!component.isReady()) {
        for(const auto &error:component.errors())qCritical()<<error.toString();
        return fail("actual QtQuick.Controls/Layouts import");
    }
    QQuickWindow window;
    const std::unique_ptr<QObject> object(component.create());
    auto *root=qobject_cast<QQuickItem*>(object.get());
    if(!root) return fail("QML root item");
    auto *left=root->findChild<QQuickItem*>(QStringLiteral("runButton"));
    auto *right=root->findChild<QQuickItem*>(QStringLiteral("resetButton"));
    if(!left || !right) return fail("actual Button objects");
    root->setParentItem(window.contentItem());
    window.setTitle(QStringLiteral("Qt Quick Basic Controls witness"));
    window.resize(360,220);
    unsigned frameCount=0,armedFrameCount=0;
    QObject::connect(&window,&QQuickWindow::frameSwapped,&app,[&]{++frameCount;});
    window.show();
    QImage firstSnapshot;
    bool armed=false,clicked=false;
    QTimer poll;
    QObject::connect(&poll,&QTimer::timeout,&app,[&]{
        if(!armed) {
            if(!window.isExposed() || frameCount==0 || window.x()<=0 || window.y()<=0) return;
            if(window.rendererInterface()->graphicsApi()!=QSGRendererInterface::Software ||
                    QQuickStyle::name()!=QStringLiteral("Basic")) {
                qCritical("[QT-CONTROLS] FAIL backend/style");app.exit(2);return;
            }
            if(!layout(left,right)) {
                static unsigned attempts=0;
                if(++attempts==10) {
                    const auto lp=left->mapToScene(QPointF(0,0)), rp=right->mapToScene(QPointF(0,0));
                    qCritical("[QT-CONTROLS] FAIL layout left=%g,%g %gx%g right=%g,%g %gx%g",lp.x(),lp.y(),left->width(),left->height(),rp.x(),rp.y(),right->width(),right->height());app.exit(2);
                }
                return;
            }
            firstSnapshot=window.grabWindow();
            if(!colors(firstSnapshot,false)) {qCritical("[QT-CONTROLS] FAIL initial readback");app.exit(2);return;}
            const auto g=window.geometry();
            qInfo("[QT-CONTROLS] mapped %d %d %d %d",g.x(),g.y(),g.width(),g.height());
            qInfo("[QT-CONTROLS] real Basic Button objects, exact RowLayout geometry and initial readback");
            armedFrameCount=frameCount;
            armed=true;
        } else if(!clicked && root->property("clickCount").toInt()==1 && frameCount>armedFrameCount) {
            if(!colors(window.grabWindow(),true) || !colors(firstSnapshot,false) || !layout(left,right)) {
                qCritical("[QT-CONTROLS] FAIL updated layout/readback");app.exit(2);return;
            }
            qInfo("[QT-CONTROLS] PASS actual Basic Button click and reactive repaint; exact layout/readback and retained original");
            clicked=true;
            QTimer::singleShot(3000,&app,[&]{window.close();app.quit();});
        }
    });
    poll.start(100);
    QTimer::singleShot(30000,&app,[&]{
        if(!clicked){qCritical("[QT-CONTROLS] FAIL timed out waiting for actual control input");app.exit(3);}
    });
    return app.exec()==0 && clicked ? nullptr : reinterpret_cast<void*>(uintptr_t(1));
}
int main(int argc,char **argv)
{
    Args args{argc,argv};
    pthread_attr_t attr; pthread_t worker;
    if(pthread_attr_init(&attr)) return 1;
    if(pthread_attr_setstacksize(&attr,2*1024*1024)||pthread_attr_setguardsize(&attr,4096)){
        pthread_attr_destroy(&attr); return 2;
    }
    const int rc=pthread_create(&worker,&attr,guiMain,&args);
    pthread_attr_destroy(&attr);
    if(rc) return 3;
    void *result=nullptr;
    if(pthread_join(worker,&result)||result) return 4;
    qInfo("[QT-CONTROLS] native GUI worker joined cleanly");
    return 0;
}
