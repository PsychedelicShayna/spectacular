/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include <Kollage/AnnotationDocument>

#include <KLocalizedQmlContext>
#include <QJSValue>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QSet>
#include <QTest>

#include <memory>

// Loads the real src/Gui/AnnotationTools.qml against a real Kollage document and presses its
// number and letter shortcuts the way AnnotationEditor.qml does.
class AnnotationToolsTest : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<AnnotationDocument> m_document;
    std::unique_ptr<QObject> m_tools;

    AnnotationTool *tool() const
    {
        return m_document->tool();
    }

    QJSValue call(const char *function, const QJSValue &argument) const
    {
        QJSValue self = m_engine->toScriptValue(m_tools.get());
        return self.property(QString::fromLatin1(function)).callWithInstance(self, {argument});
    }

    bool pressSlot(int number) const
    {
        const QJSValue result = call("activateSlot", QJSValue(number));
        return !result.isError() && result.toBool();
    }

    bool pressLetter(const QString &letter) const
    {
        const QJSValue result = call("activateLetter", QJSValue(letter));
        return !result.isError() && result.toBool();
    }

    void start(AnnotationTool::Tool type, AnnotationTool::TextOrientation orientation = AnnotationTool::HorizontalText) const
    {
        tool()->setTextOrientation(orientation);
        tool()->setType(type);
    }

private Q_SLOTS:
    void init()
    {
        m_engine = std::make_unique<QQmlEngine>();
        m_engine->rootContext()->setContextObject(new KLocalizedQmlContext(m_engine.get()));
        m_document = std::make_unique<AnnotationDocument>();

        QQmlComponent component(m_engine.get(), QUrl::fromLocalFile(QStringLiteral(ANNOTATION_TOOLS_QML)));
        m_tools.reset(component.create());
        QVERIFY2(m_tools, qPrintable(component.errorString()));
        QQmlEngine::setObjectOwnership(m_tools.get(), QQmlEngine::CppOwnership);
        QVERIFY(m_tools->setProperty("document", QVariant::fromValue(m_document.get())));
        QCOMPARE(m_tools->property("document").value<QObject *>(), static_cast<QObject *>(m_document.get()));
    }

    void cleanup()
    {
        m_tools.reset();
        m_document.reset();
        m_engine.reset();
    }

    void editorSlotOneSelectsThenCrops()
    {
        start(AnnotationTool::RectangleTool);

        QVERIFY(pressSlot(1));
        QCOMPARE(tool()->type(), AnnotationTool::SelectTool);
        QVERIFY(pressSlot(1));
        QCOMPARE(tool()->type(), AnnotationTool::CropTool);
        QVERIFY(pressSlot(1));
        QCOMPARE(tool()->type(), AnnotationTool::SelectTool);
    }

    void captureSlotOneCropsThenSelects()
    {
        QVERIFY(m_tools->setProperty("captureMode", true));
        start(AnnotationTool::RectangleTool);

        QVERIFY(pressSlot(1));
        QCOMPARE(tool()->type(), AnnotationTool::NoTool);
        QVERIFY(pressSlot(1));
        QCOMPARE(tool()->type(), AnnotationTool::SelectTool);
        QVERIFY(pressSlot(1));
        QCOMPARE(tool()->type(), AnnotationTool::NoTool);
    }

    void sevenTwiceGivesHighlighter()
    {
        start(AnnotationTool::RectangleTool);

        QVERIFY(pressSlot(7));
        QCOMPARE(tool()->type(), AnnotationTool::FreehandTool);
        QVERIFY(pressSlot(7));
        QCOMPARE(tool()->type(), AnnotationTool::HighlighterTool);
        QVERIFY(pressSlot(7));
        QCOMPARE(tool()->type(), AnnotationTool::FreehandTool);
    }

    void sevenFromAnotherSlotGivesPencil()
    {
        // The slot's last variant was Highlighter; leaving and coming back starts at Pencil.
        start(AnnotationTool::HighlighterTool);
        QVERIFY(pressSlot(2));
        QCOMPARE(tool()->type(), AnnotationTool::RectangleTool);

        QVERIFY(pressSlot(7));
        QCOMPARE(tool()->type(), AnnotationTool::FreehandTool);
    }

    void eightCyclesTextVerticalTextNumber()
    {
        // A vertical orientation left from earlier must not leak into the first variant.
        start(AnnotationTool::RectangleTool, AnnotationTool::VerticalText);

        QVERIFY(pressSlot(8));
        QCOMPARE(tool()->type(), AnnotationTool::TextTool);
        QCOMPARE(tool()->textOrientation(), AnnotationTool::HorizontalText);
        QVERIFY(pressSlot(8));
        QCOMPARE(tool()->type(), AnnotationTool::TextTool);
        QCOMPARE(tool()->textOrientation(), AnnotationTool::VerticalText);
        QVERIFY(pressSlot(8));
        QCOMPARE(tool()->type(), AnnotationTool::NumberTool);
        QVERIFY(pressSlot(8));
        QCOMPARE(tool()->type(), AnnotationTool::TextTool);
        QCOMPARE(tool()->textOrientation(), AnnotationTool::HorizontalText);
    }

    void zeroCyclesEraserBlurPixelateAndWraps()
    {
        start(AnnotationTool::RectangleTool);

        QVERIFY(pressSlot(0));
        QCOMPARE(tool()->type(), AnnotationTool::EraserTool);
        QVERIFY(pressSlot(0));
        QCOMPARE(tool()->type(), AnnotationTool::BlurTool);
        QVERIFY(pressSlot(0));
        QCOMPARE(tool()->type(), AnnotationTool::PixelateTool);
        QVERIFY(pressSlot(0));
        QCOMPARE(tool()->type(), AnnotationTool::EraserTool);
    }

    void unknownSlotDoesNothing()
    {
        start(AnnotationTool::RectangleTool);

        QVERIFY(!pressSlot(11));
        QCOMPARE(tool()->type(), AnnotationTool::RectangleTool);
    }

    void letterSelectsItsTool_data()
    {
        QTest::addColumn<QString>("letter");
        QTest::addColumn<AnnotationTool::Tool>("expected");

        QTest::newRow("C") << QStringLiteral("C") << AnnotationTool::CropTool;
        QTest::newRow("V") << QStringLiteral("V") << AnnotationTool::SelectTool;
        QTest::newRow("S") << QStringLiteral("S") << AnnotationTool::SelectTool;
        QTest::newRow("R") << QStringLiteral("R") << AnnotationTool::RectangleTool;
        QTest::newRow("D") << QStringLiteral("D") << AnnotationTool::DiamondTool;
        QTest::newRow("O") << QStringLiteral("O") << AnnotationTool::EllipseTool;
        QTest::newRow("A") << QStringLiteral("A") << AnnotationTool::ArrowTool;
        QTest::newRow("L") << QStringLiteral("L") << AnnotationTool::LineTool;
        QTest::newRow("P") << QStringLiteral("P") << AnnotationTool::FreehandTool;
        QTest::newRow("H") << QStringLiteral("H") << AnnotationTool::HighlighterTool;
        QTest::newRow("T") << QStringLiteral("T") << AnnotationTool::TextTool;
        QTest::newRow("N") << QStringLiteral("N") << AnnotationTool::NumberTool;
        QTest::newRow("I") << QStringLiteral("I") << AnnotationTool::ImageTool;
        QTest::newRow("E") << QStringLiteral("E") << AnnotationTool::EraserTool;
        QTest::newRow("B") << QStringLiteral("B") << AnnotationTool::BlurTool;
        QTest::newRow("X") << QStringLiteral("X") << AnnotationTool::PixelateTool;
    }

    void letterSelectsItsTool()
    {
        QFETCH(QString, letter);
        QFETCH(AnnotationTool::Tool, expected);
        // Text starts vertical so T is seen to choose horizontal text, not just TextTool.
        start(AnnotationTool::NoTool, AnnotationTool::VerticalText);

        QVERIFY(pressLetter(letter));
        QCOMPARE(tool()->type(), expected);
        if (expected == AnnotationTool::TextTool) {
            QCOMPARE(tool()->textOrientation(), AnnotationTool::HorizontalText);
        }
    }

    void lettersListsExactlyTheSixteen()
    {
        const QStringList letters = m_engine->toScriptValue(m_tools.get()).property(QStringLiteral("letters")).toVariant().toStringList();
        QCOMPARE(letters.size(), 16);
        QCOMPARE(QSet<QString>(letters.cbegin(), letters.cend()).size(), 16);
        QVERIFY(!pressLetter(QStringLiteral("Z")));
    }
};

QTEST_MAIN(AnnotationToolsTest)

#include "AnnotationToolsTest.moc"
