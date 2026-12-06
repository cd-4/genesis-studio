// SPDX-License-Identifier: MIT
#include "prompt/mentionresolver.h"

#include <QJsonArray>
#include <QTest>

using namespace director;

namespace {
QList<QJsonObject> characters()
{
    QJsonObject bill{{QStringLiteral("slug"), QStringLiteral("bill")},
                     {QStringLiteral("name"), QStringLiteral("Bill")},
                     {QStringLiteral("aliases"), QJsonArray{QStringLiteral("Detective")}},
                     {QStringLiteral("outfits"), QJsonArray{
                          QJsonObject{{QStringLiteral("slug"), QStringLiteral("courtroom-attire")}, {QStringLiteral("name"), QStringLiteral("Courtroom Attire")}},
                          QJsonObject{{QStringLiteral("slug"), QStringLiteral("snow-attire")}, {QStringLiteral("name"), QStringLiteral("Snow Attire")}}}}};
    QJsonObject mary{{QStringLiteral("slug"), QStringLiteral("mary-jane")},
                     {QStringLiteral("name"), QStringLiteral("Mary Jane")},
                     {QStringLiteral("aliases"), QJsonArray()},
                     {QStringLiteral("outfits"), QJsonArray()}};
    QJsonObject billy{{QStringLiteral("slug"), QStringLiteral("billy-bob")},
                      {QStringLiteral("name"), QStringLiteral("Billy Bob")},
                      {QStringLiteral("aliases"), QJsonArray()},
                      {QStringLiteral("outfits"), QJsonArray()}};
    return {bill, mary, billy};
}
} // namespace

class TestMentionResolver : public QObject
{
    Q_OBJECT
private slots:
    void explicitTags()
    {
        MentionResolver r(characters());
        const auto m = r.find(QStringLiteral("@Bill walks in. @MaryJane waves."));
        QCOMPARE(m.size(), 2);
        QCOMPARE(m[0].character, QStringLiteral("bill"));
        QVERIFY(m[0].explicitTag);
        QCOMPARE(m[1].character, QStringLiteral("mary-jane"));
    }

    void outfitSyntax()
    {
        MentionResolver r(characters());
        auto m = r.find(QStringLiteral("@bill:courtroom stands"));
        QCOMPARE(m.size(), 1);
        QCOMPARE(m[0].outfit, QStringLiteral("courtroom-attire")); // prefix match on the name
        m = r.find(QStringLiteral("@Bill:snow-attire"));
        QCOMPARE(m[0].outfit, QStringLiteral("snow-attire"));
        m = r.find(QStringLiteral("@Bill:nonexistent"));
        QCOMPARE(m[0].outfit, QString());
    }

    void implicitNamesAndAliases()
    {
        MentionResolver r(characters());
        const auto cast = r.cast(QStringLiteral("The detective looks at mary jane. Bill sighs."));
        QCOMPARE(cast.size(), 2);
        QCOMPARE(cast[0].character, QStringLiteral("bill"));      // via alias, first appearance
        QCOMPARE(cast[1].character, QStringLiteral("mary-jane"));
    }

    void wholeWordsAndLongestFirst()
    {
        MentionResolver r(characters());
        // "Billy Bob" must not also count as "Bill"; "Billing" is not "Bill".
        auto cast = r.cast(QStringLiteral("Billy Bob reads the Billing report."));
        QCOMPARE(cast.size(), 1);
        QCOMPARE(cast[0].character, QStringLiteral("billy-bob"));
    }

    void explicitOutfitWinsInCast()
    {
        MentionResolver r(characters());
        const auto cast = r.cast(QStringLiteral("Bill enters. Later @Bill:snow is cold."));
        QCOMPARE(cast.size(), 1);
        QCOMPARE(cast[0].outfit, QStringLiteral("snow-attire"));
    }

    void cleanReplacesTags()
    {
        MentionResolver r(characters());
        QCOMPARE(r.clean(QStringLiteral("@Bill:courtroom talks to @maryjane. @Nobody stays.")),
                 QStringLiteral("Bill talks to Mary Jane. @Nobody stays."));
    }
};

QTEST_GUILESS_MAIN(TestMentionResolver)
#include "tst_mentionresolver.moc"
