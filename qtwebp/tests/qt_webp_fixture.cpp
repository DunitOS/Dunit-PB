#include <QtCore/QCoreApplication>
#include <QtCore/QBuffer>
#include <QtCore/QDebug>
#include <QtCore/QtPlugin>
#include <QtGui/QImage>
#include <QtGui/QImageReader>
#include <QtGui/QImageWriter>
Q_IMPORT_PLUGIN(QWebpPlugin)
static bool check(bool result,const char *label)
{
    if(!result)qCritical("[QT-WEBP] FAIL %s",label);
    return result;
}
int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    if(!check(QImageReader::supportedImageFormats().contains("webp")&&QImageWriter::supportedImageFormats().contains("webp"),"actual plugin formats"))return 2;
    constexpr int width=53,height=39;
    for(const bool rgba:{false,true}){
        QImage original(width,height,rgba?QImage::Format_RGBA8888:QImage::Format_RGB888);
        for(int y=0;y<height;y++)for(int x=0;x<width;x++)
            original.setPixelColor(x,y,QColor((x*13+y*7)%256,(x*3+y*17)%256,(x*11+y*5)%256,rgba?1+(x*19+y*23)%255:255));
        QByteArray encoded;QBuffer out(&encoded);out.open(QIODevice::WriteOnly);
        QImageWriter writer(&out,"webp");writer.setQuality(100);
        if(!check(writer.write(original),"encode lossless")){qCritical("%s",qPrintable(writer.errorString()));return 3;}
        out.close();
        if(!check(encoded.size()>20&&encoded.startsWith("RIFF")&&encoded.mid(8,4)=="WEBP","WebP RIFF framing"))return 4;
        QBuffer source(&encoded);source.open(QIODevice::ReadOnly);QImageReader reader(&source,"webp");
        if(!check(reader.canRead()&&reader.size()==QSize(width,height),"read header"))return 5;
        auto im=reader.read();
        auto independent=QImage::fromData(encoded,"webp");
        if(!check(im.size()==original.size()&&independent.size()==original.size()&&im.hasAlphaChannel()==rgba,"decode dimensions and alpha"))return 6;
        for(int y=0;y<height;y++)for(int x=0;x<width;x++) {
            const QColor expected((x*13+y*7)%256,(x*3+y*17)%256,(x*11+y*5)%256,rgba?1+(x*19+y*23)%255:255);
            if(!check(im.pixelColor(x,y)==expected&&independent.pixelColor(x,y)==expected,"all channels lossless exact"))return 7;
        }
        qInfo("[QT-WEBP] %s lossless bytes=%lld pixels=%d channels=%d exact",rgba?"RGBA":"RGB",(long long)encoded.size(),width*height,width*height*(rgba?4:3));
    }
    qInfo("[QT-WEBP] PASS genuine QImage WebP plugin lossless RGB and nonzero-alpha RGBA exact channels");
    return 0;
}
