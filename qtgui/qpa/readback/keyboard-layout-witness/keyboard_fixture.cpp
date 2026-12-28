#include <QtCore/QTimer>
#include <QtCore/QDebug>
#include <QtCore/QtPlugin>
#include <QtGui/QWindow>
#include <QtGui/QKeyEvent>
#include <QtGui/QCloseEvent>
#include <QtGui/QKeySequence>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QStyleFactory>
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)
namespace {
struct State { QString expectedA,expectedB; QLineEdit *a=nullptr,*b=nullptr; int changesA=0,changesB=0; bool selectedA=false,exactA=false,exactB=false; };
class Line final : public QLineEdit {
public:
    Line(char side,State &state,QWidget *parent):QLineEdit(parent),side_(side),state_(state) {
        connect(this,&QLineEdit::textChanged,this,[this](const QString &value){
            int &changes=side_=='A'?state_.changesA:state_.changesB;
            const QString &expected=side_=='A'?state_.expectedA:state_.expectedB;
            ++changes;
            auto bytes=value.toUtf8();auto hex=bytes.toHex();qInfo("[KEYBOARD-QT] text %c changes=%d bytes=%lld hex=%s",side_,changes,static_cast<long long>(bytes.size()),hex.constData());
            if(!expected.startsWith(value)){qCritical("[KEYBOARD-QT] FAIL unexpected text");QCoreApplication::exit(5);}
            if(value==expected) {
                if(changes!=expected.size()){qCritical("[KEYBOARD-QT] FAIL duplicate/missing changes");QCoreApplication::exit(6);}
                if(side_=='A') {
                    state_.exactA=true;
                    if(!state_.b->text().isEmpty()){qCritical("[KEYBOARD-QT] FAIL unfocused B modified");QCoreApplication::exit(7);}
                } else {
                    state_.exactB=true;
                    if(state_.a->text()!=state_.expectedA){qCritical("[KEYBOARD-QT] FAIL unfocused A modified");QCoreApplication::exit(8);}
                }
                qInfo("[KEYBOARD-QT] exact %c",side_);
            }
        });
    }
protected:
    void keyPressEvent(QKeyEvent *e) override {
        const bool select=e->matches(QKeySequence::SelectAll);
        QLineEdit::keyPressEvent(e);
        if(side_=='A'&&select){
            state_.selectedA=selectedText()==state_.expectedA&&text()==state_.expectedA&&state_.changesA==state_.expectedA.size();
            if(!state_.selectedA){qCritical("[KEYBOARD-QT] FAIL Ctrl+A text/selection");QCoreApplication::exit(9);}
            qInfo("[KEYBOARD-QT] Ctrl+A selected exact A without text");
        }
    }
private:char side_;State &state_;
};
class Host final : public QWidget {
public:
    Host(char side,State &state):side_(side),state_(state) {
        resize(480,240);setWindowTitle(QStringLiteral("Physical keyboard witness ")+QChar(side));
        setAutoFillBackground(true);QPalette p;p.setColor(QPalette::Window,side=='A'?QColor(225,82,44):QColor(25,143,188));setPalette(p);
        auto *line=new Line(side,state,this);line->setGeometry(24,32,390,48);
        if(side=='A') state.a=line;else state.b=line;
        auto *timer=new QTimer(this);connect(timer,&QTimer::timeout,this,[this]{
            if(!windowHandle()||!windowHandle()->winId())return;
            const QRect r=windowHandle()->geometry();
            if(r.topLeft()!=QPoint()&&last_!=r){last_=r;qInfo("[KEYBOARD-QT] root %c %d %d %d %d",side_,r.x(),r.y(),r.width(),r.height());}
        });timer->start(100);
    }
protected:
    void closeEvent(QCloseEvent *e) override {
        if(!(state_.exactA&&state_.exactB&&state_.selectedA&&state_.a->text()==state_.expectedA&&state_.b->text()==state_.expectedB&&state_.changesA==state_.expectedA.size()&&state_.changesB==state_.expectedB.size())){
            qCritical("[KEYBOARD-QT] FAIL incomplete ordinary input");QCoreApplication::exit(10);
        }else qInfo("[KEYBOARD-QT] PASS side=%c",side_);
        QWidget::closeEvent(e);
    }
private:char side_;State &state_;QRect last_;
};
}
int main(int argc,char **argv){
    QApplication app(argc,argv);app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));if(app.platformName()!=QStringLiteral("dunit"))return 2;
    bool ru=QString::fromLocal8Bit(argv[0]).endsWith(QStringLiteral("qt_keyboard_ru"));
    bool us=QString::fromLocal8Bit(argv[0]).endsWith(QStringLiteral("qt_keyboard_us"));if(ru==us)return 3;
    State state;state.expectedA=ru?QString::fromUtf8("приветПёЁ№"):QStringLiteral("ghbdtnG#");state.expectedB=ru?QString::fromUtf8("мирМ"):QStringLiteral("vbhV");
    Host a('A',state),b('B',state);a.show();b.show();qInfo("[KEYBOARD-QT] layout witness %s",ru?"ru":"us");
    QTimer::singleShot(120000,&app,[]{qCritical("[KEYBOARD-QT] FAIL timeout");QCoreApplication::exit(11);});return app.exec();
}
