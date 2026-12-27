#include <QtCore/QTimer>
#include <QtCore/QDebug>
#include <QtCore/QtPlugin>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)
int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    if (app.platformName() != QStringLiteral("dunit")) return 2;
    QWidget window;
    window.setWindowTitle(QStringLiteral("QtWidgets native fixture"));
    window.resize(440, 220);
    auto *layout = new QVBoxLayout(&window);
    auto *status = new QLabel(QStringLiteral("Native QtWidgets"), &window);
    auto *edit = new QLineEdit(&window);
    edit->setPlaceholderText(QStringLiteral("Type A here"));
    auto *button = new QPushButton(QStringLiteral("Native button"), &window);
    layout->addWidget(status);
    layout->addWidget(edit);
    layout->addWidget(button);
    QObject::connect(edit,&QLineEdit::textChanged,&window,[status](const QString &text){
        status->setText(text);
        if (text == QStringLiteral("a") || text == QStringLiteral("A")) qInfo("DUNIT-QTWIDGETS native input A");
    });
    QObject::connect(button,&QPushButton::clicked,&window,[status] {
        status->setText(QStringLiteral("Native clicked"));
        qInfo("DUNIT-QTWIDGETS native button clicked");
    });
    window.show();
    edit->setFocus();
    qInfo("DUNIT-QTWIDGETS shown");
    QTimer::singleShot(60000,&app,&QCoreApplication::quit);
    return app.exec();
}
