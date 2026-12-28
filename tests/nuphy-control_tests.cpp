#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command,
          "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8() + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class NuphyControlTests : public QObject {
    Q_OBJECT

    QTemporaryDir appData;
  private slots:
    void initTestCase() {
        QVERIFY(appData.isValid());
        qputenv("XDG_DATA_HOME", appData.path().toUtf8());
        QQuickStyle::setStyle("Material");
    }

    void editDraft() {
        Backend b;
        QCOMPARE(b.layout().size(), 100);
        QCOMPARE(b.effects().size(), 41);
        QCOMPARE(b.layer(), 2);
        QCOMPARE(b.bindings().first().toMap()["label"].toString(), "Esc");
        b.bind(0, 0x770f);
        QVERIFY(b.dirty());
        QCOMPARE(b.bindings().first().toMap()["label"].toString(), "M15");
        b.setLayer(3);
        QVERIFY(b.bindings().first().toMap()["code"].toInt() != 0x770f);
        b.undo();
        QVERIFY(!b.dirty());
        b.redo();
        QVERIFY(b.dirty());
        b.selectSlot(15);
        QVERIFY(!b.edit(-1, 0, "Привет", 0, 0));
        QVERIFY(!b.edit(-1, 2, "10000", 0, 0));
        QVERIFY(!b.edit(-1, 0, QString(2017, 'a'), 0, 0));
        QVERIFY(b.edit(-1, 0, "Hello", 0, 0));
        QVERIFY(b.edit(-1, 2, "9999", 0, 0));
        QVERIFY(b.edit(-1, 1, "", 2, 3));
        QCOMPARE(b.actions().size(), 3);
        b.move(2, -1);
        QCOMPARE(b.actions()[1].toMap()["label"].toString(), "Ctrl + Shift + C");
        b.copySlot();
        b.selectSlot(0);
        b.pasteSlot();
        QCOMPARE(b.actions().size(), 3);
        b.light(1, 0);
        b.color(123, 234);
        QCOMPARE(b.rgb()[1].toInt(), 1);
        b.undo();
        QCOMPARE(b.rgb()[1].toInt(), 0);
    }
    void protocolRoundTrip() {
        Via::Image hw;
        hw.rgb[1] = 0;
        int writes = 0, keyWrites = 0, saved = 0;
        bool corrupt = false;
        Via::Exchange fake = [&](QByteArray req) -> QByteArray {
            QByteArray r = req.leftJustified(32, 0);
            auto u = [&](int i) { return int(uchar(r[i])); };
            int off = u(1) * 256 + u(2), n = u(3);
            switch (u(0)) {
            case 0xfe:
                if (u(5) >= 6) {
                    if (hw.presets.isEmpty())
                        r[0] = char(0xff);
                    else {
                        r[4] = char(0x81);
                        if (u(5) == 6)
                            r.replace(6, 3, QByteArray::fromHex("012019"));
                        else if (u(5) == 7)
                            r.replace(7, 25, hw.record(u(6)));
                        else if (u(5) == 8)
                            hw.presets.replace(u(6) * 25, 25, r.mid(7));
                        else if (u(5) != 9)
                            throw QString("Bad preset command");
                    }
                    break;
                }
                if (u(5) >= 3) {
                    if (hw.side == Via::noSide) {
                        r[0] = char(0xff);
                        break;
                    }
                    r[4] = char(0x81);
                    if (u(5) == 3) {
                        for (int i = 0; i < 5; i++)
                            r[6 + i] = char(hw.side[i]);
                    } else if (u(5) == 4 || u(5) == 5) {
                        for (int i = 0; i < 5; i++)
                            if (hw.side[i] != u(11 + i)) {
                                r[16] = 2;
                                return r;
                            }
                        for (int i = 0; i < 5; i++)
                            hw.side[i] = u(6 + i);
                        if (u(5) == 5)
                            saved++;
                        writes++;
                    } else
                        throw QString("Bad side command");
                    break;
                }
                r[4] = char(0x81);
                r[6] = 1;
                r[7] = 3;
                break;
            case 1:
                r[2] = 12;
                break;
            case 12:
                r[1] = 16;
                break;
            case 13:
                r[1] = 7;
                r[2] = char(0xf0);
                break;
            case 17:
                r[1] = 8;
                break;
            case 18:
                for (int i = 0; i < n; i += 2) {
                    int k = hw.keys.at((off + i) / 2);
                    r[4 + i] = char(k >> 8);
                    r[5 + i] = char(k);
                }
                break;
            case 14:
                r.replace(4, n, hw.data.mid(off, n));
                break;
            case 15:
                writes++;
                hw.data.replace(off, n, r.mid(4, n));
                break;
            case 5:
                writes++;
                keyWrites++;
                if (!corrupt)
                    hw.keys.at(u(1) * 126 + u(2) * 21 + u(3)) = u(4) * 256 + u(5);
                break;
            case 8:
                r[3] = char(hw.rgb.at(u(2) - 1));
                if (u(2) == 4)
                    r[4] = char(hw.rgb[4]);
                break;
            case 7:
                writes++;
                if (u(2) == 2 || u(2) == 3)
                    hw.rgb.at(u(2) - 1) = u(3);
                else if (hw.rgb[1]) {
                    if (u(2) == 1)
                        hw.rgb[0] = u(3) * 255 / 256;
                    else {
                        hw.rgb[3] = u(3);
                        hw.rgb[4] = u(4);
                    }
                }
                break;
            case 9:
                writes++;
                saved++;
                break;
            default:
                throw QString("Bad command");
            }
            return r;
        };
        auto from = Via::read(fake), to = from;
        QCOMPARE(from.battery, -2);
        QCOMPARE(writes, 0);
        to.keys[7 * 126 + 5 * 21 + 19] = 0x770f;
        to.rgb = {254, 40, 255, 90, 25};
        QVERIFY(Macro::replace(to, 15, Macro::chord(2, 1)));
        auto bytes = Via::pack(to);
        QVERIFY(Via::unpack(bytes) == to);
        QVERIFY_EXCEPTION_THROWN(Via::unpack(bytes.left(100)), QString);
        Via::write(fake, from, to);
        QVERIFY(hw == to);
        QCOMPARE(keyWrites, 1);
        QCOMPARE(saved, 1);
        int before = writes;
        QVERIFY_EXCEPTION_THROWN(Via::write(fake, from, to), QString);
        QCOMPARE(writes, before);
        Via::write(fake, to, to);
        QCOMPARE(writes, before);
        Via::write(fake, to, from);
        QVERIFY(hw == from);
        auto off = from;
        off.rgb[3] = 99;
        Via::write(fake, from, off);
        QVERIFY(hw == off);
        // A preview can change HSV, speed and effect without persisting or touching keys.
        Via::preview(fake, off.rgb, to.rgb);
        QCOMPARE(saved, 3);
        QCOMPARE(keyWrites, 2);
        QCOMPARE(hw.rgb, to.rgb);
        QVERIFY_EXCEPTION_THROWN(Via::preview(fake, off.rgb, from.rgb), QString);
        Via::preview(fake, to.rgb, off.rgb);
        QCOMPARE(saved, 3);
        auto shown = off;
        shown.rgb = to.rgb;
        Via::preview(fake, off.rgb, shown.rgb);
        Via::write(fake, shown, shown, true);
        QCOMPARE(saved, 4);
        Via::preview(fake, shown.rgb, off.rgb);
        QCOMPARE(saved, 4);

        // Drive the real asynchronous backend against this transport, including drag coalescing.
        Backend editor(nullptr, [&] { return fake; });
        editor.transfer(false);
        QTRY_VERIFY(!editor.busy());
        QVERIFY(editor.online());
        const int beforePreview = saved;
        editor.light(1, 1);
        for (int i = 1; i <= 180; i++)
            editor.dragLight(0, i);
        editor.endDrag();
        QTRY_VERIFY(editor.previewPending());
        QTest::qWait(100);
        QCOMPARE(hw.rgb[0], 180);
        QCOMPARE(hw.rgb[1], 1);
        QCOMPARE(saved, beforePreview);
        editor.undo();
        QTest::qWait(100);
        QCOMPARE(hw.rgb[0], off.rgb[0]);
        editor.setLive(false);
        QTRY_VERIFY(!editor.previewPending());
        QVERIFY(hw == off);
        editor.setLive(true);
        QTRY_VERIFY(editor.previewPending());
        editor.transfer(false);
        QTRY_VERIFY(!editor.busy());
        QVERIFY(hw == off);
        QVERIFY(!editor.dirty());
        editor.color(150, 80);
        QTRY_VERIFY(editor.previewPending());
        QSignalSpy closing(&editor, &Backend::readyToClose);
        editor.finishPreview();
        QTRY_COMPARE(closing.count(), 1);
        QVERIFY(hw == off);
        QCOMPARE(saved, beforePreview);
        QCOMPARE(Via::readSide(fake), Via::noSide);
        hw.side = {0, 3, 2, 0, 1};
        auto base = Via::read(fake);
        auto bars = base;
        bars.side = {3, 5, 0, 7, 0};
        QVERIFY(Via::unpack(Via::pack(bars)) == bars);
        Via::previewLighting(fake, base.lighting(), bars.lighting());
        QVERIFY(hw == bars);
        QCOMPARE(saved, beforePreview);
        QVERIFY_EXCEPTION_THROWN(Via::previewLighting(fake, base.lighting(), bars.lighting()), QString);
        Via::write(fake, bars, bars, false, true);
        QCOMPARE(saved, beforePreview + 1);
        Via::revertLighting(fake, bars.lighting(), base.lighting());
        QVERIFY(hw == base);
        editor.transfer(false);
        QTRY_VERIFY(!editor.busy());
        QCOMPARE(editor.side()[0].toInt(), 0);
        editor.sideSetting(0, 2);
        editor.sideSetting(3, 6);
        editor.sideSetting(1, 6);
        QTRY_VERIFY(editor.previewPending());
        editor.finishPreview();
        QTRY_COMPARE(closing.count(), 2);
        QVERIFY(hw == base);
        QCOMPARE(saved, beforePreview + 1);
        // A connected Side-capable keyboard reveals the actual controls.
        {
            QTemporaryDir dir;
            QVERIFY(write(dir.path() + "/language", "ru\n"));
            Translator translator(dir.path() + "/language");
            QCoreApplication::installTranslator(&translator);
            Theme theme(dir.path());
            Backend model(nullptr, [&] { return fake; });
            model.transfer(false);
            QTRY_VERIFY(!model.busy());
            model.setLive(false);
            QStringList logs;
            QQmlApplicationEngine engine;
            connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &warnings) {
                for (auto warning : warnings)
                    logs << warning.toString();
            });
            engine.rootContext()->setContextProperty("backend", &model);
            engine.rootContext()->setContextProperty("translator", &translator);
            engine.rootContext()->setContextProperty("theme", &theme);
            engine.load(QUrl("qrc:/Main.qml"));
            QVERIFY(!engine.rootObjects().isEmpty());
            auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            window->resize(850, 650);
            QVERIFY(QTest::qWaitForWindowExposed(window));
            window->setProperty("page", 2);
            window->setProperty("sidePage", true);
            auto *swatch = item(window->contentItem(), "sideColor5");
            QVERIFY(swatch);
            QTRY_VERIFY(swatch->isVisible());
            QTest::qWait(100);
            QTest::mouseClick(window, Qt::LeftButton, {},
                              swatch->mapToScene(swatch->boundingRect().center()).toPoint());
            QCOMPARE(model.side()[3].toInt(), 5);
            QCOMPARE(model.side()[4].toInt(), 0);
            QVERIFY(model.dirty());
            QCOMPARE(hw.side, base.side);
            QTest::qWait(100);
            auto *liveSwitch = item(window->contentItem(), "sideLiveSwitch");
            QVERIFY(liveSwitch);
            QTest::mouseClick(window, Qt::LeftButton, {},
                              liveSwitch->mapToScene(liveSwitch->boundingRect().center()).toPoint());
            QTRY_VERIFY(model.live() && model.previewPending());
            auto *brightness = item(window->contentItem(), "sideSlider0");
            QVERIFY(brightness);
            QTRY_VERIFY(brightness->isVisible() && brightness->width() > 80);
            auto at = [&](double x) {
                return brightness->mapToScene(QPointF(brightness->width() * x, brightness->height() / 2)).toPoint();
            };
            QTest::mousePress(window, Qt::LeftButton, {}, at(.6));
            QTest::mouseMove(window, at(.4), 15);
            QTest::mouseMove(window, at(.1), 15);
            QVERIFY(model.side()[1].toInt() < 3);
            // Serialize the read with the preview. The mouse is still held here.
            QTest::qWait(80);
            model.refreshBattery();
            QTRY_VERIFY(!model.busy());
            QCOMPARE(hw.side[1], model.side()[1].toInt());
            QCOMPARE(hw.side[3], 5);
            QTest::mouseRelease(window, Qt::LeftButton, {}, at(.1));
            model.undo();
            QCOMPARE(model.side()[1].toInt(), 3);
            QTest::qWait(100);
            if (qEnvironmentVariableIsSet("SIDE_TEST_SHOT"))
                QVERIFY(window->grabWindow().save(qEnvironmentVariable("SIDE_TEST_SHOT")));
            QSignalSpy end(&model, &Backend::readyToClose);
            model.finishPreview();
            QTRY_COMPARE(end.count(), 1);
            QVERIFY(hw == base);
            QCOMPARE(saved, beforePreview + 1);
            QVERIFY(!model.onboard());
            hw.presets = QByteArray(800, 0);
            auto plain = hw;
            model.transfer(false);
            QTRY_VERIFY(!model.busy());
            model.setLive(false);
            QVERIFY(model.onboard());
            QTest::qWait(150);
            window->resize(850, 650);
            window->show();
            QVERIFY(QTest::qWaitForWindowExposed(window));
            window->setProperty("page", 0);
            QTest::qWait(100);
            QMetaObject::invokeMethod(item(window->contentItem(), "key0"), "clicked");
            window->setProperty("page", 3);
            QTest::qWait(100);
            auto clickPreset = [&](const char *name) {
                auto *key = item(window->contentItem(), name);
                QVERIFY(key && key->isVisible() && key->isEnabled());
                auto point = key->mapToScene(key->boundingRect().center()).toPoint();
                QVERIFY(QRect(QPoint(), window->size()).contains(point));
                QTest::mouseClick(window, Qt::LeftButton, {}, point);
            };
            model.light(1, 30);
            model.color(220, 154);
            model.sideSetting(0, 3);
            model.capture(0, "Сирень", true);
            model.saveLocal("Тестовая сирень");
            QVERIFY(model.library().contains("Тестовая сирень"));
            model.color(42, 180);
            model.capture(1, "Солнце", false);
            model.capture(2, "Длинноеназвание", false);
            QCOMPARE(model.presets()[2].toMap()["title"].toString(), QString("Длинное"));
            clickPreset("preset31");
            clickPreset("capturePreset");
            clickPreset("favoritePreset");
            QVERIFY(model.presets()[31].toMap()["favorite"].toBool());
            model.loadLocal(model.library().indexOf("Тестовая сирень"));
            QCOMPARE(model.rgb()[3].toInt(), 220);
            clickPreset("loadPreset");
            QCOMPARE(model.rgb()[3].toInt(), 42);
            model.clearPreset(31);
            QVERIFY(!model.presets()[31].toMap()["used"].toBool());
            model.undo();
            model.setLayer(3);
            QTest::qWait(150);
            if (qEnvironmentVariableIsSet("PRESET_TEST_SHOT"))
                QVERIFY(window->grabWindow().save(qEnvironmentVariable("PRESET_TEST_SHOT")));
            clickPreset("bindPreset");
            QCOMPARE(window->property("page").toInt(), 0);
            QCOMPARE(model.bindings().first().toMap()["code"].toInt(), Via::firstPreset + 31);
            model.bind(model.layout()[1].toMap()["pos"].toInt(), Via::cycle);
            model.transfer(true);
            QTRY_VERIFY(!model.busy());
            QVERIFY2(model.online(), qPrintable(model.status()));
            QVERIFY(!model.dirty());
            QCOMPARE(hw.keys[3 * Via::stride + model.layout()[1].toMap()["pos"].toInt()], Via::cycle);
            QCOMPARE(uchar(hw.record(31)[0]), 3);
            QVERIFY(Via::unpack(Via::pack(hw)) == hw);
            auto invalid = hw;
            invalid.presets[6] = 5;
            QVERIFY_EXCEPTION_THROWN(Via::unpack(Via::pack(invalid)), QString);
            QVERIFY_EXCEPTION_THROWN(Via::write(fake, hw, invalid), QString);
            QVERIFY_EXCEPTION_THROWN(Via::write(fake, plain, hw), QString);
            model.restore();
            QVERIFY(model.dirty());
            QVERIFY(!model.presets()[0].toMap()["used"].toBool());
            hw = base;
            QVERIFY2(logs.isEmpty(), qPrintable(logs.join('\n')));
            QCoreApplication::removeTranslator(&translator);
        }
        hw.side = Via::noSide;
        corrupt = true;
        auto stale = off;
        stale.keys[0] = 5;
        QVERIFY_EXCEPTION_THROWN(Via::write(fake, off, stale), QString);
        stale.data.back() = 1;
        QVERIFY_EXCEPTION_THROWN(Via::write(fake, off, stale), QString);
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(
            write(dir.path() + "/ru.json",
                  R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"} ||
                                    value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend;

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto click = [&](QString name) {
            auto *target = item(window->contentItem(), name);
            QVERIFY2(target, qPrintable(name));
            QVERIFY(target->width() > 10);
            QTest::mouseClick(window, Qt::LeftButton, {},
                              target->mapToScene(target->boundingRect().center()).toPoint());
        };
        auto checkFooter = [&] {
            auto *apply = item(window->contentItem(), "applyButton");
            QVERIFY(apply);
            QTRY_VERIFY(apply->mapToScene(QPointF(0, apply->height())).y() <= window->height());
        };
        checkFooter();
        click("key1");
        QCOMPARE(window->property("selected").toInt(), 1);
        click("action4");
        QVERIFY(backend.dirty());
        QTest::keyClick(window, Qt::Key_2, Qt::ControlModifier);
        QTRY_COMPARE(window->property("page").toInt(), 1);
        click("newText");
        QTRY_COMPARE(window->activeFocusItem()->objectName(), QString("valueField"));
        QTest::keyClick(window, Qt::Key_A);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(backend.actions().size(), 1);
        QTRY_VERIFY(window->property("free").toBool());
        QTest::keyClick(window, Qt::Key_3, Qt::ControlModifier);
        QTRY_COMPARE(window->property("page").toInt(), 2);
        auto *slider = item(window->contentItem(), "rgbSlider0");
        QVERIFY(slider);
        QTRY_VERIFY(slider->width() > 80);
        const auto initial = backend.rgb()[0].toInt();
        const auto point = [&](qreal x) {
            return slider->mapToScene(QPointF(x * slider->width(), slider->height() / 2)).toPoint();
        };
        QTest::mousePress(window, Qt::LeftButton, {}, point(.58));
        QTest::mouseMove(window, point(.35), 20);
        QTest::mouseMove(window, point(.22), 20);
        QVERIFY(backend.rgb()[0].toInt() < initial);
        QTest::mouseRelease(window, Qt::LeftButton, {}, point(.22));
        backend.undo();
        QCOMPARE(backend.rgb()[0].toInt(), initial);
        checkFooter();
        click("sideTab");
        QTRY_VERIFY(window->property("sidePage").toBool());
        QCOMPARE(backend.sideKeys().size(), 6);
        QCOMPARE(backend.sideKeys()[0], "Left");
        auto *help = window->findChild<QObject *>("help");
        QVERIFY(help);
        QTest::keyClick(window, Qt::Key_F1);
        QTRY_VERIFY(help->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(NuphyControlTests)
#include "nuphy-control_tests.moc"
