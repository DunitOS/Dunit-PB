#include <QByteArray>
#include <QString>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QRegularExpression>
#include <QDate>
#include <QVersionNumber>
#include <QtGlobal>
#include <cstdio>

#if !defined(Q_OS_DUNIT) || defined(Q_OS_LINUX) || !defined(__dunit__)
#error Native Dunit QtCore required
#endif

int main()
{
    if (QByteArray(qVersion()) != "6.12.1") return 2;
    const QByteArray utf8 = QByteArray::fromHex("44756e69743a20d09fd180d0b8d0b2d0b5d18220f09fa68b");
    const QString unicode = QString::fromUtf8(utf8);
    if (unicode.toUtf8() != utf8 || unicode.size() != 16 ||
        unicode.toUcs4().size() != 15 ||
        unicode.toUpper().toUtf8().toHex() != "44554e49543a20d09fd0a0d098d092d095d0a220f09fa68b")
        return 3;
    const QByteArray binary = QByteArray::fromHex("000102007fff");
    if (binary.size() != 6 || binary.mid(1,3).toHex() != "010200") return 4;
    QJsonParseError err;
    const auto doc = QJsonDocument::fromJson(R"({"items":[1,2,3],"label":"Dunit","ok":true})", &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return 5;
    const auto obj = doc.object();
    const auto values = obj.value("items").toArray();
    if (values.size() != 3 || values.at(0).toInt()+values.at(1).toInt()+values.at(2).toInt() != 6 ||
        obj.value("label").toString() != QStringLiteral("Dunit") || !obj.value("ok").toBool())
        return 6;
    if (QJsonDocument::fromJson(doc.toJson(QJsonDocument::Compact)) != doc) return 7;
    const QRegularExpression expr(QStringLiteral(R"(^(\w+):(\d+)$)"));
    const auto match = expr.match(QStringLiteral("Dunit:42"));
    if (!expr.isValid() || !match.hasMatch() || match.captured(1) != QStringLiteral("Dunit") ||
        match.captured(2).toInt() != 42) return 8;
    if (QDate(2024,2,28).addDays(1) != QDate(2024,2,29) ||
        QVersionNumber::fromString(QStringLiteral("6.12.1")) != QVersionNumber(6,12,1)) return 9;
    std::puts("[QTCORE-LIBRARY] Qt=6.12.1 UTF16=16 UCS4=15 binary=6");
    std::puts("[QTCORE-LIBRARY] JSON array sum=6 regex Dunit:42 leap-date exact");
    std::puts("[QTCORE-LIBRARY] QCoreApplication not constructed");
    return 0;
}
