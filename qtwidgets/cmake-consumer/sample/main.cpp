#include "panel.h"
#include <QtCore/QFile>
#include <QtCore/QTimer>
#include <QtCore/QDebug>
#include <QtGui/QWindow>
#include <QtGui/QCloseEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStyleFactory>
Panel::Panel(QWidget *parent):QWidget(parent)
{
    resize(420,220);setWindowTitle(QStringLiteral("CMake Qt SDK consumer"));
    QFile input(QStringLiteral(":/fixture/message.txt"));
    if(!input.open(QIODevice::ReadOnly))qFatal("[QT-CMAKE] FAIL bundled application resource");
    resource_=QString::fromUtf8(input.readAll()).trimmed();
    if(resource_!=QStringLiteral("Native CMake resource ready"))qFatal("[QT-CMAKE] FAIL bundled application bytes");
    qInfo("[QT-CMAKE] actual rcc resource exact");
    label_=new QLabel(QStringLiteral("Resource loaded"),this);label_->setGeometry(24,22,360,40);
    button_=new QPushButton(QStringLiteral("Check generated slot"),this);button_->setGeometry(24,85,230,48);
    // String syntax deliberately exercises the genuine moc metaobject slot.
    if(!connect(button_,SIGNAL(clicked()),this,SLOT(activate())))qFatal("[QT-CMAKE] FAIL moc slot");
    auto *timer=new QTimer(this);connect(timer,&QTimer::timeout,this,[this,timer]{
        if(windowHandle()&&windowHandle()->geometry().topLeft()!=QPoint()){
            auto r=windowHandle()->geometry();qInfo("[QT-CMAKE] root %d %d %d %d",r.x(),r.y(),r.width(),r.height());timer->stop();
        }
    });timer->start(100);
}
void Panel::activate(){clicked_=true;label_->setText(resource_);qInfo("[QT-CMAKE] actual clicked moc slot resource exact");}
void Panel::closeEvent(QCloseEvent *e){if(!clicked_){qCritical("[QT-CMAKE] FAIL not clicked");QCoreApplication::exit(5);}else qInfo("[QT-CMAKE] PASS native CMake consumer");QWidget::closeEvent(e);}
int main(int argc,char **argv){QApplication app(argc,argv);app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));if(app.platformName()!=QStringLiteral("dunit"))return 2;Panel panel;panel.show();QTimer::singleShot(120000,&app,[]{qCritical("[QT-CMAKE] FAIL timeout");QCoreApplication::exit(7);});return app.exec();}
