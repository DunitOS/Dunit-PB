#include <QtCore/QDebug>
#include <QtCore/QFutureWatcher>
#include <QtCore/QThreadPool>
#include <QtConcurrent/QtConcurrentRun>
#include <QtCore/QFuture>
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
    property int concurrentResult: 0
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
        text: "Clicks: " + root.clickCount + " Result: " + root.concurrentResult
        font.pixelSize: 18
    }
    Rectangle {
        x: 30; y: 145; width: 300; height: 45
        color: root.concurrentResult === 151 ? "#31cb78" : "#276bd9"
    }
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
        std::printf("[QT-CONTROLS-STRICT] main stack size=%lu guard=%lu auxv pthread attributes verified phase=%s\n",(unsigned long)size,(unsigned long)guard,phase);
        std::fflush(stdout);
    }
    return ok;
}
static int fail(const char *msg) { qCritical("[QT-CONTROLS] FAIL %s",msg);return 1; }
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
int main(int argc,char **argv) {
    const pthread_t initial=pthread_self();
    if(!check_stack("before"))return fail("strict initial stack");
    QGuiApplication app(argc,argv);
    if(!pthread_equal(initial,pthread_self()) || !QThread::isMainThread() || app.platformName()!=QStringLiteral("dunit"))return fail("ordinary Qt GUI main identity/platform");
    qInfo("[QT-CONTROLS-STRICT] initial pthread unchanged; QThread::isMainThread=true");
    QThreadPool pool;pool.setMaxThreadCount(1);
    const auto mainId=QThread::currentThreadId();
    struct WorkResult { int value; Qt::HANDLE worker; };
    QFutureWatcher<WorkResult> watcher;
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
    bool armed=false,clicked=false,launched=false,completed=false;
    unsigned completedFrame=0;
    QObject::connect(&watcher,&QFutureWatcher<WorkResult>::finished,&app,[&]{
        if(!launched||watcher.isCanceled()||!pthread_equal(initial,pthread_self())||!QThread::isMainThread()){app.exit(2);return;}
        const auto result=watcher.result();
        if(result.value!=151||result.worker==mainId){app.exit(2);return;}
        completedFrame=frameCount;
        if(!root->setProperty("concurrentResult",result.value)){app.exit(2);return;}
        completed=true;
        qInfo("[QT-CONTROLS-CONCURRENT] click launched native worker; result=151 delivered on main");
    });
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
        } else if(!launched && root->property("clickCount").toInt()==1) {
            launched=true;
            const int count=root->property("clickCount").toInt();
            watcher.setFuture(QtConcurrent::run(&pool,[count]{return WorkResult{120+31*count,QThread::currentThreadId()};}));
        } else if(!clicked && completed && root->property("concurrentResult").toInt()==151 && frameCount>completedFrame && frameCount>armedFrameCount) {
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
    const int result=app.exec();
    if(result || !clicked || !completed || !pool.waitForDone(10000) || pool.activeThreadCount()!=0)return fail("normal scene exit or actual worker/click");
    qInfo("[QT-CONTROLS-CONCURRENT] worker pool joined");
    if(!pthread_equal(initial,pthread_self()) || !QThread::isMainThread() || !check_stack("after"))return fail("strict final main stack");
    qInfo("[QT-CONTROLS-STRICT] ordinary initial GUI thread exited cleanly");
    return 0;
}
