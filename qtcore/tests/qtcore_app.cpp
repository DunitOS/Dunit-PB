#include <QByteArray>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QMetaObject>
#include <QString>
#include <QTimer>
#include <QtGlobal>
#include <cstdio>
#include <cmath>
#include "double-conversion/string-to-double.h"

#if !defined(Q_OS_DUNIT) || defined(Q_OS_LINUX) || !defined(__dunit__)
#error Expected actual native Dunit QtCore headers
#endif
#if QT_CONFIG(std_wstring)
#error This exact qualified Dunit libc++ candidate has no std::wstring interoperability
#endif

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (QCoreApplication::arguments().size() != argc ||
            QByteArray(qVersion()) != "6.12.1")
        return 2;
    QCoreApplication::setApplicationName(QStringLiteral("DunitCoreProof"));
    if (QCoreApplication::applicationName() != QStringLiteral("DunitCoreProof"))
        return 3;

    const QByteArray utf8 = QByteArray::fromHex("44756e69743a20d09fd180d0b8d0b2d0b5d18220f09fa68b");
    const QByteArray uppercase = QByteArray::fromHex("44554e49543a20d09fd0a0d098d092d095d0a220f09fa68b");
    const QString text = QString::fromUtf8(utf8);
    if (utf8.size() != 24 || text.size() != 16 || text.toUtf8() != utf8 ||
            text.toUpper().toUtf8() != uppercase || text.toStdU32String().size() != 15 ||
            QString::fromStdU16String(text.toStdU16String()) != text ||
            QString::fromStdU32String(text.toStdU32String()) != text)
        return 4;
    QByteArray binary = QByteArray::fromHex("000102007fff");
    if (binary.size() != 6 || binary.toHex() != "000102007fff" ||
            binary.mid(1, 3).toHex() != "010200")
        return 5;
    binary.append("OK", 2);
    if (binary.toHex() != "000102007fff4f4b")
        return 6;
    bool numericOk = false;
    if (QStringLiteral("1.25").toDouble(&numericOk) != 1.25 || !numericOk)
        return 9;
    using double_conversion::StringToDoubleConverter;
    StringToDoubleConverter converter(StringToDoubleConverter::ALLOW_CASE_INSENSITIVITY,
                                      0.0, -999.0, "infinity", "nan");
    int processed = 0;
    const double inf = converter.StringToDouble("InFiNiTy", 8, &processed);
    if (!std::isinf(inf) || inf < 0 || processed != 8)
        return 10;
    const double nan = converter.StringToDouble("NaN", 3, &processed);
    if (!std::isnan(nan) || processed != 3)
        return 11;
    std::printf("[QTCORE-NATIVE] Qt=%s UTF8=24 UTF16=16 UCS4=15; QString uppercase/UTF roundtrip and binary QByteArray exact\n", qVersion());
    std::printf("[QTCORE-NATIVE] QString decimal=1.25 and bundled classic ASCII number tokens exact\n");
    std::fflush(stdout);

    int queued = 0;
    int timer = 0;
    QElapsedTimer elapsed;
    elapsed.start();
    if (!QMetaObject::invokeMethod(&app, [&] { ++queued; }, Qt::QueuedConnection))
        return 7;
    QTimer::singleShot(20, &app, [&] {
        ++timer;
        QCoreApplication::quit();
    });
    const int result = app.exec();
    if (result != 0 || queued != 1 || timer != 1 || elapsed.elapsed() < 0)
        return 8;
    std::printf("[QTCORE-NATIVE] QCoreApplication actual queued callback=%d timer=%d event loop exit=%d elapsed=%lldms\n", queued, timer, result, static_cast<long long>(elapsed.elapsed()));
    return 0;
}
