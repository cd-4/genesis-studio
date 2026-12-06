// SPDX-License-Identifier: MIT
#include "prompt/templateengine.h"

#include <QTest>

using namespace director;

class TestTemplateEngine : public QObject
{
    Q_OBJECT
private slots:
    void variables()
    {
        QCOMPARE(TemplateEngine::render(QStringLiteral("Hello {{name}}!"), {{QStringLiteral("name"), QStringLiteral("Bill")}}),
                 QStringLiteral("Hello Bill!\n"));
        QCOMPARE(TemplateEngine::render(QStringLiteral("{{a.b}}"), {{QStringLiteral("a"), QVariantMap{{QStringLiteral("b"), 3}}}}),
                 QStringLiteral("3\n"));
        QCOMPARE(TemplateEngine::render(QStringLiteral("x{{missing}}y"), {}), QStringLiteral("xy\n"));
    }

    void sectionsOverLists()
    {
        const QVariantList cast{QVariantMap{{QStringLiteral("name"), QStringLiteral("Bill")}},
                                QVariantMap{{QStringLiteral("name"), QStringLiteral("Ann")}}};
        const QString t = QStringLiteral("CAST:\n{{#cast}}\n- {{name}} ({{@index}})\n{{/cast}}\nEND");
        QCOMPARE(TemplateEngine::render(t, {{QStringLiteral("cast"), cast}}),
                 QStringLiteral("CAST:\n- Bill (1)\n- Ann (2)\nEND\n"));
    }

    void invertedAndTruthiness()
    {
        const QString t = QStringLiteral("{{#x}}yes{{/x}}{{^x}}no{{/x}}");
        QCOMPARE(TemplateEngine::render(t, {}), QStringLiteral("no\n"));
        QCOMPARE(TemplateEngine::render(t, {{QStringLiteral("x"), QString()}}), QStringLiteral("no\n"));
        QCOMPARE(TemplateEngine::render(t, {{QStringLiteral("x"), QStringLiteral("  ")}}), QStringLiteral("no\n"));
        QCOMPARE(TemplateEngine::render(t, {{QStringLiteral("x"), QVariantList()}}), QStringLiteral("no\n"));
        QCOMPARE(TemplateEngine::render(t, {{QStringLiteral("x"), true}}), QStringLiteral("yes\n"));
        QCOMPARE(TemplateEngine::render(t, {{QStringLiteral("x"), 2}}), QStringLiteral("yes\n"));
    }

    void stringSectionKeepsParentScope()
    {
        // {{#outfit}} enters a string; {{outfit}} inside must still resolve from the parent.
        const QString t = QStringLiteral("{{name}}{{#outfit}} wearing {{outfit}}{{/outfit}}");
        QCOMPARE(TemplateEngine::render(t, {{QStringLiteral("name"), QStringLiteral("Bill")}, {QStringLiteral("outfit"), QStringLiteral("a suit")}}),
                 QStringLiteral("Bill wearing a suit\n"));
    }

    void commentsAndBlankLines()
    {
        const QString t = QStringLiteral("{{! a comment }}\nA\n\n\n\n{{#none}}\nX\n{{/none}}\n\nB");
        QCOMPARE(TemplateEngine::render(t, {}), QStringLiteral("A\n\nB\n"));
    }

    void blankLinesBetweenSectionsSurvive()
    {
        const QString t = QStringLiteral("A:\n{{#l}}\n- {{.}}\n{{/l}}\n{{^l}}\n(none)\n{{/l}}\n\nB:\n{{#m}}\nx\n{{/m}}\n{{^m}}\n(unspecified)\n{{/m}}\n\nC:\nend");
        const QString out = TemplateEngine::render(t, {{QStringLiteral("l"), QStringList{QStringLiteral("one"), QStringLiteral("two")}}});
        QCOMPARE(out, QStringLiteral("A:\n- one\n- two\n\nB:\n(unspecified)\n\nC:\nend\n"));
    }

    void errors()
    {
        QString err;
        TemplateEngine::render(QStringLiteral("{{#a}}open"), {}, &err);
        QVERIFY(err.contains(QLatin1String("Missing")));
        err.clear();
        TemplateEngine::render(QStringLiteral("{{/a}}"), {}, &err);
        QVERIFY(!err.isEmpty());
        err.clear();
        TemplateEngine::render(QStringLiteral("{{a"), {}, &err);
        QVERIFY(err.contains(QLatin1String("Unclosed")));
    }

    void numbersRenderCleanly()
    {
        QCOMPARE(TemplateEngine::render(QStringLiteral("{{n}}"), {{QStringLiteral("n"), 2.0}}), QStringLiteral("2\n"));
        QCOMPARE(TemplateEngine::render(QStringLiteral("{{l}}"), {{QStringLiteral("l"), QStringList{QStringLiteral("a"), QStringLiteral("b")}}}),
                 QStringLiteral("a, b\n"));
    }
};

QTEST_GUILESS_MAIN(TestTemplateEngine)
#include "tst_templateengine.moc"
