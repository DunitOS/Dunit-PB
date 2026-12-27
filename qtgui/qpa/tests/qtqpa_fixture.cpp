#include <QtCore/QTimer>
#include <QtCore/QDebug>
#include <QtCore/QtPlugin>
#include <QtGui/QGuiApplication>
#include <QtGui/QWindow>
#include <QtGui/QScreen>
#include <QtGui/QBackingStore>
#include <QtGui/QPainter>
#include <QtGui/QExposeEvent>
#include <QtGui/QResizeEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QKeyEvent>
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)

class Fixture final : public QWindow
{
public:
    Fixture() : store_(this) {
        setSurfaceType(QSurface::RasterSurface);
        resize(460, 270);
    }
    void exposeEvent(QExposeEvent *) override { if (isExposed()) paint(); }
    void resizeEvent(QResizeEvent *) override { if (isExposed()) paint(); }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton) {
            pressed_ = true;
            qInfo("DUNIT-QPA native mouse press local=(%d,%d)", int(e->position().x()), int(e->position().y()));
            paint();
        }
    }
    void keyPressEvent(QKeyEvent *e) override {
        if (e->key() == Qt::Key_A) {
            qInfo("DUNIT-QPA native A key");
            text_ = QStringLiteral("A key received");
            paint();
        }
    }
private:
    void paint() {
        const QRect area(QPoint(), size());
        store_.resize(size());
        store_.beginPaint(QRegion(area));
        QPainter p(store_.paintDevice());
        p.fillRect(area, QColor(22, 27, 38));
        p.setPen(QColor(160, 185, 225));
        p.setFont(QFont(QStringLiteral("DejaVu Sans"), 17));
        p.drawText(QRect(24,18,width()-48,40), Qt::AlignVCenter, QStringLiteral("Dunit native Qt"));
        p.setFont(QFont(QStringLiteral("DejaVu Sans"), 11));
        p.setPen(Qt::white);
        p.drawText(QRect(24,65,width()-48,40), Qt::AlignVCenter, text_);
        p.setPen(Qt::NoPen);
        p.setBrush(pressed_ ? QColor(42, 170, 105) : QColor(57, 118, 225));
        p.drawRoundedRect(QRect(24,128,width()-48,64),12,12);
        p.setPen(Qt::white);
        p.drawText(QRect(24,128,width()-48,64), Qt::AlignCenter, pressed_ ? QStringLiteral("Native click received") : QStringLiteral("Click to test native input"));
        p.end();
        store_.endPaint();
        store_.flush(QRegion(area));
        qInfo("DUNIT-QPA frame submitted size=%dx%d pressed=%d", width(), height(), int(pressed_));
    }
    QBackingStore store_;
    bool pressed_ = false;
    QString text_ = QStringLiteral("QWindow + QPainter / native backing store");
};
int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const auto *screen = app.primaryScreen();
    if (!screen || app.platformName() != QStringLiteral("dunit")) return 2;
    const QRect geo=screen->geometry(), work=screen->availableGeometry();
    if (!geo.contains(work) || work.isEmpty()) return 3;
    qInfo("DUNIT-QPA platform=dunit screen=%dx%d work=%dx%d",geo.width(),geo.height(),work.width(),work.height());
    Fixture w;
    w.show();
    QTimer::singleShot(60000, &app, &QCoreApplication::quit);
    return app.exec();
}
