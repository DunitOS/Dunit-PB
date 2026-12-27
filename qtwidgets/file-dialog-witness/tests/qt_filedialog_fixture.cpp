#include <QtCore/QTimer>
#include <QtCore/QDebug>
#include <QtCore/QFile>
#include <QtCore/QtPlugin>
#include <QtGui/QWindow>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QStyleFactory>
#include <unistd.h>
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)
namespace {
const QString path=QStringLiteral("/tmp/qtpick");
const QByteArray payload("Dunit native Qt file dialog witness\n");
class Host final:public QWidget
{
public:
    Host()
    {
        resize(480,320);setWindowTitle(QStringLiteral("Native file dialog witness"));
        setAutoFillBackground(true);QPalette p;p.setColor(QPalette::Window,QColor(225,82,44));setPalette(p);
        auto *button=new QPushButton(QStringLiteral("Open actual QFileDialog"),this);
        button->setGeometry(24,32,220,48);
        connect(button,&QPushButton::clicked,this,[this]{openLocal();});
        auto *timer=new QTimer(this);
        connect(timer,&QTimer::timeout,this,[this]{
            if (!windowHandle()||!windowHandle()->winId())return;
            const auto r=windowHandle()->geometry();
            if(r.topLeft()!=QPoint()&&r!=last_) {
                last_=r;qInfo("[QT-FILE] root %d %d %d %d",r.x(),r.y(),r.width(),r.height());
            }
        });
        timer->start(100);
    }
protected:
    void closeEvent(QCloseEvent *e) override
    {
        if(!verified_) {
            qCritical("[QT-FILE] FAIL closing before verified selection");
            QCoreApplication::exit(5);
        } else qInfo("[QT-FILE] OK local generated file selected/read/removed");
        QWidget::closeEvent(e);
    }
private:
    void openLocal()
    {
        QFile file(path);
        if(!file.open(QIODevice::WriteOnly|QIODevice::NewOnly)) {
            qCritical("[QT-FILE] FAIL native fixture create: %s",qPrintable(file.errorString()));
            QCoreApplication::exit(6);return;
        }
        if(file.write(payload)!=payload.size()||!file.flush()) {
            qCritical("[QT-FILE] FAIL native fixture write");file.close();file.remove();QCoreApplication::exit(6);return;
        }
        file.close();
        qInfo("[QT-FILE] generated local file %s bytes=%lld",qPrintable(path),static_cast<long long>(payload.size()));
        QFileDialog dialog(this,QStringLiteral("Open Local Witness"),QStringLiteral("/tmp"),QStringLiteral("All Files (*)"));
        dialog.setOption(QFileDialog::DontUseNativeDialog,true);
        dialog.setFileMode(QFileDialog::ExistingFile);
        dialog.setAcceptMode(QFileDialog::AcceptOpen);
        dialog.resize(640,420);
        QTimer timer;
        connect(&timer,&QTimer::timeout,&dialog,[&]{
            if(!dialog.isVisible()||!dialog.windowHandle()||!dialog.windowHandle()->winId())return;
            auto *edit=dialog.findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
            auto *box=dialog.findChild<QDialogButtonBox *>(QStringLiteral("buttonBox"));
            auto *open=box?box->button(QDialogButtonBox::Open):nullptr;
            if(!edit||!open||!edit->isVisible()||!open->isVisible())return;
            const auto r=dialog.windowHandle()->geometry();
            if(r.topLeft()==QPoint())return;
            const auto e=edit->mapTo(&dialog,edit->rect().center());
            const auto o=open->mapTo(&dialog,open->rect().center());
            qInfo("[QT-FILE] dialog %d %d %d %d name=%d,%d open=%d,%d",r.x(),r.y(),r.width(),r.height(),e.x(),e.y(),o.x(),o.y());
            timer.stop();
        });
        timer.start(100);
        if(dialog.exec()!=QDialog::Accepted) {
            qCritical("[QT-FILE] FAIL genuine file dialog did not accept selection");file.remove();QCoreApplication::exit(7);return;
        }
        const QStringList selected=dialog.selectedFiles();
        if(selected.size()!=1||selected.first()!=path) {
            qCritical("[QT-FILE] FAIL wrong selected path");file.remove();QCoreApplication::exit(8);return;
        }
        QFile picked(selected.first());
        if(!picked.open(QIODevice::ReadOnly)||picked.readAll()!=payload) {
            qCritical("[QT-FILE] FAIL actual selected native file data differs");picked.close();file.remove();QCoreApplication::exit(9);return;
        }
        picked.close();
        if(!file.remove()) {qCritical("[QT-FILE] FAIL fixture remove");QCoreApplication::exit(10);return;}
        verified_=true;
        qInfo("[QT-FILE] selected actual path=%s exact bytes=%lld",qPrintable(selected.first()),static_cast<long long>(payload.size()));
    }
    bool verified_=false;
    QRect last_;
};
}
int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    if(app.platformName()!=QStringLiteral("dunit"))return 2;
    qInfo("[QT-FILE] native QtWidgets pid=%ld",long(getpid()));
    Host host;host.show();
    QTimer::singleShot(120000,&app,[]{qCritical("[QT-FILE] FAIL timeout");QCoreApplication::exit(11);});
    return app.exec();
}
