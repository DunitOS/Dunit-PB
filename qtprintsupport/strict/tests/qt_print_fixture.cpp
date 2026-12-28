#include <QtCore/QByteArray>
#include <QtCore/QThread>
#include <dunit/main-stack.h>
#include <sys/auxv.h>
#include <cstdio>
#include <pthread.h>
#include <cstdint>
#include <QtCore/QCryptographicHash>
#include <QtCore/QFile>
#include <QtCore/QDebug>
#include <QtCore/QtPlugin>
#include <QtGui/QFontDatabase>
#include <QtGui/QPainter>
#include <QtGui/QPageSize>
#include <QtPrintSupport/QPrinter>
#include <QtWidgets/QApplication>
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
        std::printf("[QT-PRINT-STRICT] main stack size=%lu guard=%lu auxv pthread attributes verified phase=%s\n",(unsigned long)size,(unsigned long)guard,phase);
        std::fflush(stdout);
    }
    return ok;
}
static int fail(const char *msg) { qCritical("[QT-PRINT] FAIL %s",msg); return 1; }
int main(int argc,char **argv)
{
    const pthread_t initial=pthread_self();
    if(!check_stack("before"))return fail("strict initial stack");
    QApplication app(argc,argv);
    if(!pthread_equal(initial,pthread_self()) || !QThread::isMainThread())return fail("ordinary Qt main");
    qInfo("[QT-PRINT-STRICT] initial pthread unchanged; QThread::isMainThread=true");
    if(app.platformName()!=QStringLiteral("dunit")) return fail("platform");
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
    if(!pthread_equal(initial,pthread_self()) || !QThread::isMainThread() || !check_stack("after"))return fail("strict final main stack");
    return 0;
}
