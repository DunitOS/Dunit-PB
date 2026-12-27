#include <QtCore/QByteArray>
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
static int fail(const char *msg) { qCritical("[QT-PRINT] FAIL %s",msg); return 1; }
int main(int argc,char **argv)
{
    QApplication app(argc,argv);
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
    return 0;
}
