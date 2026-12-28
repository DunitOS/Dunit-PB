#include <QtCore/QBuffer>
#include <QtCore/QDebug>
#include <QtCore/QThread>
#include <QtCore/QTimer>
#include <QtCore/QtPlugin>
#include <QtGui/QWindow>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLabel>
#include <QtUiTools/QUiLoader>
#include <dunit/main-stack.h>
#include <sys/auxv.h>
#include <cstdio>
#include <pthread.h>
#include <cstdint>
#include <memory>
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)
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
        std::printf("[QT-UITOOLS-STRICT] main stack size=%lu guard=%lu auxv pthread attributes verified phase=%s\n",(unsigned long)size,(unsigned long)guard,phase);
        std::fflush(stdout);
    }
    return ok;
}
static int fail(const char *msg) { qCritical("[QT-UITOOLS] FAIL %s",msg);return 1; }

static const QByteArray form=R"UI(
<ui version="4.0">
 <class>Root</class>
 <widget class="QWidget" name="Root">
  <property name="geometry"><rect><x>0</x><y>0</y><width>400</width><height>180</height></rect></property>
  <property name="windowTitle"><string>Native Qt UiTools</string></property>
  <widget class="QPushButton" name="toggleButton">
   <property name="geometry"><rect><x>24</x><y>24</y><width>160</width><height>42</height></rect></property>
   <property name="text"><string>Activate</string></property>
   <property name="checkable"><bool>true</bool></property>
  </widget>
  <widget class="QLabel" name="statusLabel">
   <property name="geometry"><rect><x>24</x><y>88</y><width>350</width><height>42</height></rect></property>
   <property name="text"><string>Loaded UI active</string></property>
   <property name="visible"><bool>false</bool></property>
   <property name="styleSheet"><string>background-color: #31cb78; color: #102030;</string></property>
  </widget>
 </widget>
 <resources/>
 <connections><connection><sender>toggleButton</sender><signal>toggled(bool)</signal><receiver>statusLabel</receiver><slot>setVisible(bool)</slot></connection></connections>
</ui>
)UI";
int main(int argc,char **argv)
{
    const pthread_t initial=pthread_self();
    if(!check_stack("before"))return fail("strict initial stack");
    QApplication app(argc,argv);
    if(app.platformName()!=QStringLiteral("dunit")||!QThread::isMainThread()||!pthread_equal(initial,pthread_self()))return fail("ordinary Qt main");
    qInfo("[QT-UITOOLS-STRICT] initial pthread unchanged; QThread::isMainThread=true");
    QUiLoader loader;loader.clearPluginPaths(); QByteArray text=form;
    QBuffer buffer(&text);if(!buffer.open(QIODevice::ReadOnly))return fail("buffer");
    std::unique_ptr<QWidget> root(loader.load(&buffer));
    if(!root){qCritical()<<loader.errorString();return fail("real QUiLoader");}
    auto *button=root->findChild<QPushButton*>(QStringLiteral("toggleButton"));
    auto *label=root->findChild<QLabel*>(QStringLiteral("statusLabel"));
    if(!button||!label||!button->isCheckable()||button->text()!=QStringLiteral("Activate")||label->text()!=QStringLiteral("Loaded UI active")||label->isVisible())return fail("actual loader widget properties");
    const auto id=root->winId();
    if(!id)return fail("native WId");
    root->show();
    bool armed=false,clicked=false;
    QTimer poll;QObject::connect(&poll,&QTimer::timeout,&app,[&]{
        if(!root->windowHandle()||!root->windowHandle()->isExposed())return;
        if(!armed){
            auto g=root->windowHandle()->geometry();
            if(g.x()<=0||g.y()<=0)return;
            if(label->isVisible()||button->isChecked()||root->winId()!=id||g.size()!=QSize(400,180)){app.exit(2);return;}
            qInfo("[QT-UITOOLS] mapped %d %d %d %d",g.x(),g.y(),g.width(),g.height());
            qInfo("[QT-UITOOLS] loaded real .ui widget tree, button checkable, label hidden");
            armed=true;
        }else if(!clicked && button->isChecked()){
            if(!label->isVisible() || root->winId()!=id){app.exit(3);return;}
            qInfo("[QT-UITOOLS] PASS actual XML signal-slot connection revealed label after click");clicked=true;
        }
    });
    poll.start(100);
    QTimer::singleShot(30000,&app,[&]{if(!clicked){qCritical("[QT-UITOOLS] FAIL no native click");app.exit(4);}});
    const int result=app.exec();
    if(result||!clicked||!QThread::isMainThread()||!pthread_equal(initial,pthread_self())||!check_stack("after"))return fail("native exit");
    return 0;
}
