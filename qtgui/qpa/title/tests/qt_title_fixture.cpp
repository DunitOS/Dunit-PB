#include <QtCore/QTimer>
#include <QtCore/QDebug>
#include <QtCore/QtPlugin>
#include <QtGui/QGuiApplication>
#include <QtGui/QWindow>
#include <QtGui/QBackingStore>
#include <QtGui/QPainter>
#include <QtGui/QKeyEvent>
#include <QtGui/QCloseEvent>
#include <QtGui/QMouseEvent>
#include <unistd.h>
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)
struct State { bool changed=false; bool aClosed=false; };
class Window final:public QWindow
{
public:
    Window(char name,QColor color,QSize size,State &state):backing_(this),name_(name),color_(color),state_(state)
    {
        setTitle(name=='A'?QStringLiteral("Alpha Title"):QStringLiteral("Beta Sibling"));
        resize(size);
    }
    void exposeEvent(QExposeEvent *) override { if(isExposed())paint(); }
    void resizeEvent(QResizeEvent *) override { if(isExposed())paint(); geometryLog(); }
    void moveEvent(QMoveEvent *) override { geometryLog(); }
    void focusInEvent(QFocusEvent *) override {qInfo("[QT-TITLE] focus %c",name_);}
    void mousePressEvent(QMouseEvent *e) override {
        if(e->button()==Qt::LeftButton)qInfo("[QT-TITLE] click %c",name_);
    }
    void keyPressEvent(QKeyEvent *e) override
    {
        if(e->key()!=Qt::Key_T||e->isAutoRepeat())return;
        if(name_!='A') {qCritical("[QT-TITLE] FAIL title key delivered to sibling");QCoreApplication::exit(5);return;}
        setTitle(QStringLiteral("Revised Longer Title"));
        state_.changed=true;
        qInfo("[QT-TITLE] requested A revised title");
    }
    void closeEvent(QCloseEvent *e) override
    {
        if (closed_) { e->accept(); return; }
        closed_=true;
        if (!state_.changed||(name_=='B'&&!state_.aClosed)) {
            qCritical("[QT-TITLE] FAIL unexpected close");QCoreApplication::exit(6);
        } else if(name_=='A')state_.aClosed=true;
        else qInfo("[QT-TITLE] OK scoped title update and sibling survival");
        e->accept();
    }
private:
    void geometryLog() {
        if(!closed_&&winId()&&(x()!=0||y()!=0))qInfo("[QT-TITLE] geometry %c id=%llu %d %d %d %d",name_,static_cast<unsigned long long>(winId()),x(),y(),width(),height());
    }
    void paint()
    {
        if (closed_) return;
        const QRect area(QPoint(),size());
        backing_.resize(size());backing_.beginPaint(QRegion(area));
        QPainter p(backing_.paintDevice());p.fillRect(area,color_);p.end();
        backing_.endPaint();backing_.flush(QRegion(area));geometryLog();
    }
    QBackingStore backing_;
    char name_;QColor color_;State &state_;bool closed_=false;
};
int main(int argc,char **argv)
{
    QGuiApplication app(argc,argv);
    if(app.platformName()!=QStringLiteral("dunit"))return 2;
    qInfo("[QT-TITLE] native Qt pid=%ld",long(getpid()));
    State state;Window a('A',QColor(224,80,48),QSize(400,280),state),b('B',QColor(25,143,188),QSize(360,240),state);
    a.show();b.show();
    QTimer::singleShot(120000,&app,[]{qCritical("[QT-TITLE] FAIL timeout");QCoreApplication::exit(7);});
    return app.exec();
}
