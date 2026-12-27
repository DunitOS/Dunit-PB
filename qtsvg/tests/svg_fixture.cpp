#include <QtCore/QTimer>
#include <QtCore/QDebug>
#include <QtCore/QtPlugin>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QWindow>
#include <QtSvg/QSvgRenderer>
#include <QtSvgWidgets/QSvgWidget>
#include <QtWidgets/QApplication>
#include <QtWidgets/QStyleFactory>
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)
Q_IMPORT_PLUGIN(QSvgPlugin)
static const QByteArray svg=R"SVG(<svg xmlns="http://www.w3.org/2000/svg" width="320" height="240" viewBox="0 0 320 240"><rect width="320" height="240" fill="#204060"/><rect x="30" y="30" width="100" height="100" fill="#ea603c"/><circle cx="230" cy="90" r="52" fill="#14c896"/><rect x="30" y="170" width="260" height="40" fill="#f3bd35"/></svg>)SVG";
static bool pixels(const QImage &im)
{
    return im.size()==QSize(320,240)
        && im.pixelColor(10,10)==QColor("#204060")
        && im.pixelColor(80,80)==QColor("#ea603c")
        && im.pixelColor(230,90)==QColor("#14c896")
        && im.pixelColor(160,190)==QColor("#f3bd35");
}
int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    if(app.platformName()!=QStringLiteral("dunit"))return 2;
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QSvgRenderer r(svg);
    if(!r.isValid()||r.defaultSize()!=QSize(320,240)) return 3;
    QImage raster(320,240,QImage::Format_ARGB32_Premultiplied);
    raster.fill(Qt::transparent);
    {QPainter painter(&raster);r.render(&painter);}
    if(!pixels(raster)){qCritical("[QT-SVG] FAIL renderer");return 4;}
    if(!pixels(QImage::fromData(svg,"SVG"))){qCritical("[QT-SVG] FAIL plugin");return 5;}
    qInfo("[QT-SVG] renderer and imageformat plugin exact pixels");
    QSvgWidget widget;
    widget.load(svg);
    widget.setWindowTitle(QStringLiteral("Qt SVG native widget witness"));
    widget.resize(320,240);
    widget.show();
    QTimer::singleShot(1500,&app,[&]{
        if(!pixels(widget.grab().toImage())) {qCritical("[QT-SVG] FAIL widget grab");app.exit(6);return;}
        const QRect rect=widget.windowHandle()->geometry();
        qInfo("[QT-SVG] mapped %d %d %d %d",rect.x(),rect.y(),rect.width(),rect.height());
        qInfo("[QT-SVG] PASS real QSvgWidget exact pixels");
    });
    QTimer::singleShot(10000,&app,&QCoreApplication::quit);
    return app.exec();
}
