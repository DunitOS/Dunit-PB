#include <QtCore/QCoreApplication>
#include <QtCore/QBuffer>
#include <QtCore/QDebug>
#include <QtCore/QtPlugin>
#include <QtGui/QImage>
#include <QtGui/QImageReader>
#include <QtGui/QImageWriter>
#include <algorithm>
#include <cstdlib>
Q_IMPORT_PLUGIN(QJpegPlugin)
static bool check(bool result,const char *label)
{
    if(!result)qCritical("[QT-JPEG] FAIL %s",label);
    return result;
}
int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    if(!check(QImageReader::supportedImageFormats().contains("jpeg")&&QImageWriter::supportedImageFormats().contains("jpeg"),"actual plugin formats"))return 2;
    constexpr int width=47,height=35,channels=3;
    QImage original(width,height,QImage::Format_RGB32);
    for(int y=0;y<height;y++)for(int x=0;x<width;x++)
        original.setPixel(x,y,qRgb(30+x*3,40+y*4,50+x+y));
    for(auto quality:{95,75}){
        QByteArray encoded;QBuffer out(&encoded);out.open(QIODevice::WriteOnly);
        QImageWriter writer(&out,"jpeg");writer.setQuality(quality);
        if(!check(writer.write(original),"encode")){qCritical("%s",qPrintable(writer.errorString()));return 3;}
        out.close();
        if(!check(encoded.size()>100&&encoded.startsWith(QByteArray::fromHex("ffd8"))&&encoded.endsWith(QByteArray::fromHex("ffd9")),"JPEG framing"))return 4;
        QBuffer source(&encoded);source.open(QIODevice::ReadOnly);QImageReader reader(&source,"jpeg");
        if(!check(reader.canRead()&&reader.size()==QSize(width,height),"read header"))return 5;
        auto im=reader.read().convertToFormat(QImage::Format_RGB32);
        auto independent=QImage::fromData(encoded,"JPEG").convertToFormat(QImage::Format_RGB32);
        if(!check(im.size()==original.size()&&independent.size()==original.size()&&im==independent,"read dimensions and API equivalence"))return 6;
        int maximum=0,total=0;
        for(int y=0;y<height;y++)for(int x=0;x<width;x++){
            QRgb actual=im.pixel(x,y),expected=original.pixel(x,y);
            for(auto delta:{std::abs(qRed(actual)-qRed(expected)),std::abs(qGreen(actual)-qGreen(expected)),std::abs(qBlue(actual)-qBlue(expected))}){
                maximum=std::max(maximum,delta);total+=delta;
            }
        }
        const int maxLimit=(quality==95?12:24),meanLimit=(quality==95?3:6);
        qInfo("[QT-JPEG] quality=%d bytes=%lld samples=%d max-error=%d sum-error=%d",quality,(long long)encoded.size(),width*height*channels,maximum,total);
        if(!check(maximum<=maxLimit&&total<=meanLimit*width*height*channels,"bounded lossy pixel error"))return 7;
    }
    qInfo("[QT-JPEG] PASS genuine QImage JPEG plugin encode/decode 47x35 quality95/75 and exact decode agreement");
    return 0;
}
