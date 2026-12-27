#include <QtCore/QTimer>
#include <QtCore/QDebug>
#include <QtCore/QtPlugin>
#include <QtGui/QWindow>
#include <QtGui/QClipboard>
#include <QtGui/QKeyEvent>
#include <QtGui/QKeySequence>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QStyleFactory>
#include <unistd.h>
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)
namespace {
const QString expected=QString::fromUtf8("Dunit Qt clipboard: привет");
struct State { bool copied=false,received=false,emptyAfterOwnerExit=false; };
class Line final:public QLineEdit
{
public:
    Line(char side,State &state,QWidget *parent):QLineEdit(parent),side_(side),state_(state){}
protected:
    void keyPressEvent(QKeyEvent *e) override
    {
        const bool copy=e->matches(QKeySequence::Copy),paste=e->matches(QKeySequence::Paste);
        QLineEdit::keyPressEvent(e);
        if(side_=='S'&&copy)qInfo("[QT-CLIP] copy shortcut sender");
        if(side_=='R'&&paste){
            const bool exact=text()==expected,empty=text().isEmpty();
            qInfo("[QT-CLIP] receiver paste exact=%d empty=%d bytes=%lld",int(exact),int(empty),static_cast<long long>(text().toUtf8().size()));
            if(exact&&!state_.received)state_.received=true;
            else if(empty&&state_.received)state_.emptyAfterOwnerExit=true;
            else {qCritical("[QT-CLIP] FAIL unexpected paste data");QCoreApplication::exit(5);}
        }
    }
private:
    char side_;State &state_;
};
class Host final:public QWidget
{
public:
    Host(char side):side_(side)
    {
        resize(480,240);setWindowTitle(side=='S'?QStringLiteral("Scoped Qt clipboard sender"):QStringLiteral("Scoped Qt clipboard receiver"));
        setAutoFillBackground(true);QPalette p;p.setColor(QPalette::Window,side=='S'?QColor(225,82,44):QColor(25,143,188));setPalette(p);
        auto *line=new Line(side,state_,this);line->setGeometry(24,32,360,48);
        if(side=='S') {
            line->setText(expected);
            connect(QApplication::clipboard(),&QClipboard::dataChanged,this,[this]{
                state_.copied=true;qInfo("[QT-CLIP] sender acknowledged clipboard change");
            });
        }
        auto *timer=new QTimer(this);
        connect(timer,&QTimer::timeout,this,[this]{
            if(!windowHandle()||!windowHandle()->winId())return;
            const auto r=windowHandle()->geometry();
            if(r.topLeft()!=QPoint()&&r!=last_) {
                last_=r;qInfo("[QT-CLIP] root %c %d %d %d %d",side_,r.x(),r.y(),r.width(),r.height());
            }
        });
        timer->start(100);
    }
protected:
    void closeEvent(QCloseEvent *e) override
    {
        if(closed_){e->accept();return;}closed_=true;
        if(side_=='S'?!state_.copied:!(state_.received&&state_.emptyAfterOwnerExit)){
            qCritical("[QT-CLIP] FAIL close before verified clipboard data side=%c",side_);QCoreApplication::exit(6);
        } else qInfo("[QT-CLIP] OK side=%c",side_);
        QWidget::closeEvent(e);
    }
private:
    char side_;State state_;bool closed_=false;QRect last_;
};
}
int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    if(app.platformName()!=QStringLiteral("dunit"))return 2;
    const QString name=QString::fromLocal8Bit(argv[0]);
    const bool sender=name.endsWith(QStringLiteral("qt_clipboard_sender"));
    const bool receiver=name.endsWith(QStringLiteral("qt_clipboard_receiver"));
    if(sender==receiver)return 3;
    const char side=sender?'S':'R';
    if(QApplication::clipboard()->supportsSelection()||QApplication::clipboard()->supportsFindBuffer())return 4;
    qInfo("[QT-CLIP] native QtWidgets side=%c pid=%ld",side,long(getpid()));
    Host host(side);host.show();
    QTimer::singleShot(120000,&app,[]{qCritical("[QT-CLIP] FAIL timeout");QCoreApplication::exit(7);});
    return app.exec();
}
