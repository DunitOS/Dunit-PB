#include <QtCore/QCoreApplication>
#include <QtCore/QBuffer>
#include <QtCore/QByteArray>
#include <QtCore/QTimer>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QColor>
#include <cstdio>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTimer::singleShot(0, &app, [&] {
        constexpr int w = 67, h = 43;
        QImage canvas(w, h, QImage::Format_ARGB32);
        if (canvas.isNull()) { app.exit(1); return; }
        canvas.fill(qRgb(17, 29, 43));
        QPainter p;
        if (!p.begin(&canvas)) { app.exit(2); return; }
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.fillRect(QRect(3, 5, 23, 16), QColor(221, 80, 35));
        p.setClipRect(QRect(19, 12, 31, 25));
        p.translate(7, 4);
        p.fillRect(QRect(12, 8, 41, 28), QColor(22, 151, 191));
        if (!p.end()) { app.exit(3); return; }
        for (int y=0;y<h;++y) for (int x=0;x<w;++x) {
            QRgb want=qRgb(17,29,43);
            if(x>=3 && x<26 && y>=5 && y<21) want=qRgb(221,80,35);
            if(x>=19 && x<50 && y>=12 && y<37) want=qRgb(22,151,191);
            if (canvas.pixel(x,y)!=want) {
                std::fprintf(stderr,"raster mismatch %d %d: %08x != %08x\n",x,y,canvas.pixel(x,y),want);
                app.exit(4); return;
            }
        }
        QByteArray encoded; QBuffer stream(&encoded);
        if (!stream.open(QIODevice::WriteOnly) || !canvas.save(&stream,"PNG")) { app.exit(5); return; }
        QImage decoded=QImage::fromData(encoded,"PNG");
        if (decoded.size()!=canvas.size()) { app.exit(6); return; }
        for(int y=0;y<h;++y) for(int x=0;x<w;++x)
            if(decoded.pixel(x,y)!=canvas.pixel(x,y)){app.exit(7);return;}
        std::printf("QImage QPainter native raster pixels=%d PNG bytes=%lld exact roundtrip; no QPA\n",w*h,static_cast<long long>(encoded.size()));
        app.exit(0);
    });
    return app.exec();
}
