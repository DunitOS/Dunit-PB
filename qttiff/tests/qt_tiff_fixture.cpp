#include <QtCore/QCoreApplication>
#include <QtCore/QBuffer>
#include <QtCore/QDebug>
#include <QtCore/QtPlugin>
#include <QtGui/QImage>
#include <QtGui/QImageReader>
#include <QtGui/QImageWriter>
Q_IMPORT_PLUGIN(QTiffPlugin)
static bool check(bool result,const char *label)
{
    if(!result)qCritical("[QT-TIFF] FAIL %s",label);
    return result;
}
// Independent narrow classic TIFF IFD check for the bytes produced by our
// own writer. Only ordinary inline SHORT/LONG fields of this fixture.
static bool header(const QByteArray &b,bool alpha,int width,int height)
{
    if(b.size()<8||(!b.startsWith("II")&&!b.startsWith("MM")))return false;
    bool le=b.startsWith("II");
    auto byte=[&](qsizetype i){return quint32(static_cast<uchar>(b.at(i)));};
    auto u16=[&](qsizetype i){return le?byte(i)|(byte(i+1)<<8):(byte(i)<<8)|byte(i+1);};
    auto u32=[&](qsizetype i){return le?u16(i)|(u16(i+2)<<16):(u16(i)<<16)|u16(i+2);};
    if(u16(2)!=42)return false;
    const auto offset=u32(4);
    if(offset>quint32(b.size()-2))return false;
    const auto count=u16(offset);if(qsizetype(offset)+2+qsizetype(count)*12+4>b.size())return false;
    auto tag=[&](quint32 wanted)->int{
        for(quint32 j=0;j<count;j++){
            const qsizetype i=qsizetype(offset)+2+qsizetype(j)*12;
            if(u16(i)!=wanted)continue;
            if(u32(i+4)!=1)return -1;
            return u16(i+2)==3?int(u16(i+8)):u16(i+2)==4?int(u32(i+8)):-1;
        }
        return -1;
    };
    if(!(tag(256)==width&&tag(257)==height&&tag(259)==1&&tag(262)==2&&tag(277)==(alpha?4:3)&&(!alpha||tag(338)==2)))return false;
    const int strip=tag(273),size=tag(279),channels=alpha?4:3;
    if(strip<0||size!=width*height*channels||strip+size>b.size())return false;
    // Uncompressed single strip stores exact original source samples.
    for(int y=0;y<height;y++)for(int x=0;x<width;x++){
        const int i=strip+(y*width+x)*channels;
        if(byte(i)!=quint32((x*13+y*7)%256)||byte(i+1)!=quint32((x*3+y*17)%256)||byte(i+2)!=quint32((x*11+y*5)%256))return false;
        if(alpha&&byte(i+3)!=quint32(1+(x*19+y*23)%255))return false;
    }
    return true;
}
int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    if(!check(QImageReader::supportedImageFormats().contains("tiff")&&QImageWriter::supportedImageFormats().contains("tiff"),"actual plugin formats"))return 2;
    constexpr int width=37,height=23;
    for(const bool rgba:{false,true}){
        QImage original(width,height,rgba?QImage::Format_RGBA8888:QImage::Format_RGB888);
        for(int y=0;y<height;y++)for(int x=0;x<width;x++)
            original.setPixelColor(x,y,QColor((x*13+y*7)%256,(x*3+y*17)%256,(x*11+y*5)%256,rgba?1+(x*19+y*23)%255:255));
        QByteArray encoded;QBuffer out(&encoded);out.open(QIODevice::WriteOnly);
        QImageWriter writer(&out,"tiff");writer.setCompression(0);
        if(!check(writer.write(original),"encode uncompressed")){qCritical("%s",qPrintable(writer.errorString()));return 3;}
        out.close();
        if(!check(header(encoded,rgba,width,height),"independent TIFF IFD dimensions/compression/photometric/samples/alpha"))return 4;
        QBuffer source(&encoded);source.open(QIODevice::ReadOnly);QImageReader reader(&source,"tiff");
        if(!check(reader.canRead()&&reader.size()==QSize(width,height),"read header"))return 5;
        auto im=reader.read();
        auto independent=QImage::fromData(encoded,"tiff");
        if(!check(im.size()==original.size()&&independent.size()==original.size()&&im.hasAlphaChannel()==rgba,"decode dimensions and alpha"))return 6;
        for(int y=0;y<height;y++)for(int x=0;x<width;x++) {
            const QColor expected((x*13+y*7)%256,(x*3+y*17)%256,(x*11+y*5)%256,rgba?1+(x*19+y*23)%255:255);
            if(!rgba){
                if(!check(im.pixelColor(x,y)==expected&&independent.pixelColor(x,y)==expected,"RGB channels exact"))return 7;
            }else{
                // Qt's documented 8-bit TIFF reader deliberately uses libtiff
                // associated-alpha RGBA output for unassociated-alpha source.
                // Exact alpha + exact independently computed premultiplied
                // color is the native decoding contract (not unpremultiplied
                // source recovery after 8-bit quantization).
                if(!check(im.format()==QImage::Format_ARGB32_Premultiplied&&independent.format()==QImage::Format_ARGB32_Premultiplied,"associated decode format"))return 7;
                const auto a=expected.alpha();
                const QRgb premul=qRgba((expected.red()*a+127)/255,(expected.green()*a+127)/255,(expected.blue()*a+127)/255,a);
                if(!check(reinterpret_cast<const QRgb*>(im.constScanLine(y))[x]==premul&&reinterpret_cast<const QRgb*>(independent.constScanLine(y))[x]==premul,"premultiplied channels exact"))return 7;
            }
        }
        qInfo("[QT-TIFF] %s uncompressed bytes=%lld pixels=%d channels=%d exact strip+decode",rgba?"RGBA":"RGB",(long long)encoded.size(),width*height,width*height*(rgba?4:3));
    }
    qInfo("[QT-TIFF] PASS genuine QImage TIFF uncompressed RGB and RGBA exact raw channels, premultiplied decode and tags");
    return 0;
}
