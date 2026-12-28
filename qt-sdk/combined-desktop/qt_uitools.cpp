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
#include <QtSvg/QSvgRenderer>
#include <QtSvgWidgets/QSvgWidget>
#include <QtPrintSupport/QPrinter>
#include <QtCore/QFile>
#include <QtCore/QCryptographicHash>
#include <QtGui/QPainter>
#include <QtGui/QImage>
#include <QtGui/QFontDatabase>
#include <QtGui/QPageSize>
#include <dunit/main-stack.h>
#include <sys/auxv.h>
#include <cstdio>
#include <pthread.h>
#include <cstdint>
#include <memory>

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
    QSvgRenderer renderer(svg);
    if(!renderer.isValid()||renderer.defaultSize()!=QSize(320,240))return fail("combined SVG renderer");
    QImage raster(320,240,QImage::Format_ARGB32_Premultiplied);raster.fill(Qt::transparent);
    {QPainter painter(&raster);renderer.render(&painter);}
    if(!pixels(raster)||!pixels(QImage::fromData(svg,"SVG")))return fail("combined SVG raster or image plugin");
    QSvgWidget svg_widget;svg_widget.load(svg);svg_widget.resize(320,240);
    if(!pixels(svg_widget.grab().toImage()))return fail("combined SVG widget grab");
    qInfo("[QT-COMBINED-DESKTOP] SVG renderer, image plugin and widget exact pixels");
    const auto path=QStringLiteral("/tmp/dunit-qt-print-fixture.pdf");
    const int fontId=QFontDatabase::addApplicationFont(QStringLiteral("/assets/fonts/DejaVuSans.ttf"));
    if(fontId<0 || QFontDatabase::applicationFontFamilies(fontId).isEmpty()) return fail("font");
    const QFont font(QFontDatabase::applicationFontFamilies(fontId).first(),20);
    {
        QPrinter printer(QPrinter::HighResolution);
        printer.setOutputFormat(QPrinter::PdfFormat);
        printer.setOutputFileName(path);
        printer.setResolution(72);
        printer.setFullPage(true);
        printer.setPageSize(QPageSize(QPageSize::A4));
        printer.setDocName(QStringLiteral("Dunit native two page witness"));
        QPainter p;
        if(!p.begin(&printer)) return fail("painter begin");
        p.setFont(font);
        p.fillRect(QRect(100,100,160,80),QColor(215,39,48));
        p.drawText(100,250,QStringLiteral("DUNIT PRINT PAGE ONE"));
        if(!printer.newPage()) return fail("new page");
        p.setFont(font);
        p.fillRect(QRect(100,100,160,80),QColor(32,87,211));
        p.drawText(100,250,QStringLiteral("DUNIT PRINT PAGE TWO"));
        if(!p.end()) return fail("painter end");
    }
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)) return fail("open output");
    auto data=file.readAll();
    file.close();
    if(data.size()<300 || data.size()>512*1024 || !data.startsWith("%PDF-") || !data.trimmed().endsWith("%%EOF")) return fail("PDF framing");
    const auto hash=QCryptographicHash::hash(data,QCryptographicHash::Sha256).toHex();
    if(!QFile::remove(path)) return fail("file remove");
    if(QFile::exists(path)) return fail("file still exists");
    constexpr qsizetype chunkSize=192;
    const auto chunks=(data.size()+chunkSize-1)/chunkSize;
    for(qsizetype i=0;i<chunks;++i) {
        const auto part=data.mid(i*chunkSize,chunkSize).toBase64();
        qInfo("[QT-PRINT] CHUNK %lld %s",static_cast<long long>(i),part.constData());
    }
    qInfo("[QT-PRINT] PASS %lld %lld %s clean file",static_cast<long long>(data.size()),static_cast<long long>(chunks),hash.constData());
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
