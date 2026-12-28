#include "backend.h"
#include <QDateTime>
#include <QDir>
#include <QEventLoopLocker>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>
#include <memory>
#include <utility>

static QString folder() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/backups"; }
static QString latest() {
    QDir dir(folder());
    const auto files = dir.entryList({"*.via"}, QDir::Files | QDir::NoSymLinks, QDir::Name | QDir::Reversed);
    return files.isEmpty() ? QString() : dir.filePath(files.first());
}
static bool backup(const Via::Image &image) {
    if (!QDir().mkpath(folder(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner))
        return false;
    QSaveFile f(folder() + "/" + QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmss-zzz") + ".via");
    const auto bytes = Via::pack(image);
    return f.open(QIODevice::WriteOnly) && f.setPermissions(QFile::ReadOwner | QFile::WriteOwner) &&
           f.write(bytes) == bytes.size() && f.commit();
}
bool Backend::canRestore() const { return connected && !latest().isEmpty(); }
QVariantList Backend::actions() const { return broken ? QVariantList{} : Macro::steps(Macro::split(current)[index]); }
QVariantList Backend::bank() const {
    QVariantList list;
    if (broken)
        return list;
    auto all = Macro::split(current);
    auto before = original.data.split(char(0));
    for (int i = 0; i < 16; ++i) {
        int total = std::count(current.keys.begin(), current.keys.end(), Via::macro + i);
        list << QVariantMap{{"bytes", all[i].size()}, {"changed", all[i] != before.value(i)}, {"bind", total}};
    }
    return list;
}
QString Backend::changes() const {
    QStringList result;
    if (broken)
        return {};
    auto now = Macro::split(current), before = original.data.split(char(0));
    for (int i = 0; i < 16; ++i)
        if (now[i] != before.value(i))
            result << "M" + QString::number(i);
    int n = 0;
    for (int i = 0; i < 1008; i++)
        if (original.keys[i] != current.keys[i])
            n++;
    if (n)
        result << tr("Keys changed · %1").arg(n);
    if (original.presets != current.presets) {
        int count = 0;
        for (int i = 0; i < Via::presetCount; ++i)
            count += original.record(i) != current.record(i);
        result << tr("Presets changed · %1").arg(count);
    }
    if (original.side != current.side)
        result << tr("Side lights");
    if (original.rgb != current.rgb)
        result << "RGB";
    if (original.data != current.data && before.mid(0, 16) == now)
        result << "VIA";
    return result.join(", ");
}
void Backend::selectSlot(int id) {
    if (!working && id >= 0 && id < 16) {
        index = id;
        emit changed();
    }
}
void Backend::push(const Via::Image &next) {
    if (working || current == next)
        return;
    if (!broken && !dragging)
        undoStack.append(current);
    if (undoStack.size() > 100)
        undoStack.removeFirst();
    redoStack.clear();
    current = next;
    broken = false;
    message.clear();
    emit changed();
}
bool Backend::setSlot(const QByteArray &v) {
    auto next = current;
    if (!Macro::replace(next, index, v)) {
        message = tr("Not enough memory. Shorten this macro.");
        emit changed();
        return false;
    }
    push(next);
    return true;
}
bool Backend::edit(int row, int kind, QString value, int key, int mods) {
    if (broken || working)
        return false;
    auto data = Macro::split(current)[index];
    int pos = data.size(), len = 0;
    if (row >= 0) {
        auto step = actions().value(row).toMap();
        if (step.isEmpty() || (step["kind"].toInt() == 3 && kind != -1))
            return false;
        pos = step["start"].toInt();
        len = step["length"].toInt();
    }
    QByteArray bytes;
    if (kind == 0) {
        for (auto c : value)
            if (c.unicode() < 32 || c.unicode() > 126)
                return false;
        bytes = value.toLatin1();
    } else if (kind == 1)
        bytes = Macro::chord(key, mods);
    else if (kind == 2) {
        bool ok = false;
        int ms = value.toInt(&ok);
        if (!ok || ms < 1 || ms > 9999)
            return false;
        bytes = "\1\4" + QByteArray::number(ms) + "|";
    }
    if (bytes.isEmpty() && (kind != -1 || row < 0))
        return false;
    return setSlot(data.replace(pos, len, bytes));
}
void Backend::move(int row, int delta) {
    if (broken || working)
        return;
    auto steps = actions();
    if (row < 0 || row >= steps.size() || row + delta < 0 || row + delta >= steps.size())
        return;
    steps.move(row, row + delta);
    const auto bytes = Macro::split(current)[index];
    QByteArray result;
    for (const auto &step : steps) {
        auto map = step.toMap();
        result += bytes.mid(map["start"].toInt(), map["length"].toInt());
    }
    setSlot(result);
}
void Backend::example() {
    if (!working && !broken && actions().isEmpty())
        setSlot(Macro::chord(2, 1) +
                "\1\4"
                "250|" +
                Macro::chord(21, 1));
}
void Backend::copySlot() {
    if (broken)
        return;
    copied = Macro::split(current)[index];
    message = tr("Copied M%1. Select the destination and paste.").arg(index);
    emit changed();
}
void Backend::pasteSlot() {
    if (!working && !broken && canPaste())
        setSlot(copied);
}
void Backend::undo() {
    if (working || !canUndo())
        return;
    redoStack << current;
    current = undoStack.takeLast();
    message.clear();
    emit changed();
}
void Backend::redo() {
    if (working || !canRedo())
        return;
    undoStack << current;
    current = redoStack.takeLast();
    message.clear();
    emit changed();
}
void Backend::restore() {
    if (working || !canRestore())
        return;
    try {
        QFile file(latest());
        if (!file.open(QIODevice::ReadOnly))
            throw tr("Cannot open backup.");
        auto next = Via::unpack(file.read(8192));
        Macro::split(next);
        next.battery = original.battery;
        if (!next.presets.isEmpty() && !onboard())
            throw tr("Onboard presets require the Presets firmware.");
        if (next.presets.isEmpty())
            next.presets = original.presets;
        if (next.side == Via::noSide || original.side == Via::noSide)
            next.side = original.side;
        push(next);
        message = tr("Backup loaded for review. Write to apply.");
    } catch (const QString &e) {
        message = e;
    }
    emit changed();
}
void Backend::transfer(bool save) {
    if (working || (save && (!connected || !dirty() || broken)))
        return;
    if (defer([this, save] { transfer(save); }))
        return;
    working = true;
    message = save ? tr("Writing and verifying…") : tr("Reading the keyboard…");
    emit changed();
    auto lock = std::make_shared<QEventLoopLocker>();
    auto worker = QThread::create([this, lock, save, old = original, next = current, actual = shown]() mutable {
        QString error;
        bool invalid = false;
        try {
            auto send = openDevice();
            if (save) {
                bool healthy = true;
                try {
                    Macro::split(old);
                } catch (const QString &) {
                    healthy = false;
                }
                auto expected = old;
                expected.rgb = actual.rgb;
                expected.side = actual.side;
                if (!(Via::read(send) == expected))
                    throw tr("Keyboard changed. Read it again before writing.");
                if (healthy && !backup(old))
                    throw tr("Backup failed. Nothing was written.");
                Via::write(send, expected, next, old.rgb != next.rgb, old.side != next.side);
            } else {
                // Discard our own transient state on reload, but leave external changes intact.
                Via::revertLighting(send, actual, old.lighting());
                next = Via::read(send);
                try {
                    Macro::split(next);
                } catch (const QString &e) {
                    invalid = true;
                    error = e;
                }
            }
        } catch (const QString &e) {
            error = e;
        }
        QMetaObject::invokeMethod(this, [this, lock, save, next, error, invalid]() {
            working = false;
            if (error.isEmpty() || invalid) {
                connected = true;
                broken = invalid;
                current = original = next;
                shown = next.lighting();
                paused = false;
                dragging = false;
                undoStack.clear();
                redoStack.clear();
                message = save ? tr("Saved and verified.") : tr("Keyboard read. Apply saves your settings.");
            }
            if (!error.isEmpty()) {
                if (!invalid)
                    connected = false;
                message = error;
            }
            emit changed();
        });
    });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}
Backend::Backend(QObject *parent, Open open) : QObject(parent), openDevice(std::move(open)) {
    shown = original.lighting();
    previewTimer.setSingleShot(true);
    connect(&previewTimer, &QTimer::timeout, this, &Backend::sendPreview);
    connect(this, &Backend::changed, this, &Backend::queuePreview);
    connect(this, &Backend::changed, this, &Backend::previewStateChanged);
    QFile f(":/air96.json");
    if (!f.open(QFile::ReadOnly))
        qFatal("Missing air96.json");
    auto profile = QJsonDocument::fromJson(f.readAll()).object().toVariantMap();
    auto defaults = profile["defaults"].toList();
    positions = profile["layout"].toList();
    modes = profile["effects"].toStringList();
    if (defaults.size() != 1008 || positions.size() != 100 || modes.size() != 41)
        qFatal("Bad Air96 profile");
    for (int i = 0; i < 1008; i++)
        original.keys[i] = defaults[i].toInt();
    current = original;
    auto add = [&](int code, QString name, int group) {
        names.insert(code, name);
        entries << QVariantMap{{"code", code}, {"label", name}, {"group", group}};
    };
    auto sequence = [&](int code, QString values, int group) {
        for (auto name : values.split(' '))
            add(code++, name, group);
    };
    int code = 4;
    for (auto name : Macro::keys())
        add(code++, name, 0);
    sequence(0xe0, "Ctrl Shift Alt Super RCtrl RShift AltGr RSuper", 0);
    sequence(0xa8, "Mute Vol+ Vol- Next Prev Stop Play/Pause", 1);
    sequence(0xbd, "Display+ Display-", 1);
    sequence(0x7820, "RGB Mode+ Mode- Hue+ Hue- Sat+ Sat- Light+ Light- Speed+ Speed-", 1);
    auto custom = profile["custom"].toStringList();
    names[0x7e13] = "Reset";
    names[0x7e00] = "RF DFU";
    for (int i = 1; i < custom.size(); i++)
        if (i != 19)
            add(0x7e00 + i, custom[i], 2);
    for (int i = 0; i < 8; i++)
        add(0x5220 + i, QString("Fn %1").arg(i), 3);
    for (int i = 0; i < 16; i++)
        add(Via::macro + i, QString("M%1").arg(i), 4);
    for (int i = 0; i < Via::presetCount; ++i)
        add(Via::firstPreset + i, QString("P%1").arg(i + 1, 2, 10, QChar('0')), 5);
    add(Via::cycle, tr("Cycle favorites"), 5);
    refreshLibrary();
    add(1, "▽", 3);
    add(0, "—", 3);
    for (auto &value : positions) {
        auto map = value.toMap();
        map["base"] = label(original.keys[2 * Via::stride + map["pos"].toInt()]);
        value = map;
    }
}
QString Backend::label(int code) const { return names.value(code, QString("0x%1").arg(code, 4, 16, QChar('0'))); }
QVariantList Backend::bindings() const {
    QVariantList result;
    for (auto item : positions) {
        int i = Via::stride * level + item.toMap()["pos"].toInt();
        result << QVariantMap{{"label", label(current.keys[i])},
                              {"code", current.keys[i]},
                              {"changed", current.keys[i] != original.keys[i]},
                              {"old", label(original.keys[i])}};
    }
    return result;
}
void Backend::setLayer(int n) {
    if (n < 0 || n > 7 || n == level)
        return;
    level = n;
    emit changed();
}
void Backend::bind(int pos, int code) {
    if (code >= Via::firstPreset && code <= Via::cycle &&
        (!onboard() || (code != Via::cycle && !current.record(code - Via::firstPreset)[0])))
        return;
    if (working || broken || !names.contains(code) || code == 0x7e13 || code == 0x7e00)
        return;
    for (auto item : positions)
        if (item.toMap()["pos"].toInt() == pos) {
            auto next = current;
            next.keys[level * Via::stride + pos] = code;
            push(next);
            return;
        }
}
QVariantList Backend::rgb() const {
    QVariantList v;
    for (auto n : current.rgb)
        v << n;
    return v;
}
void Backend::light(int field, int value) {
    if (broken || field < 0 || field >= 5 || value < 0 || value > (field == 0 ? 254 : field == 1 ? 40 : 255))
        return;
    auto next = current;
    next.rgb[field] = value;
    push(next);
}
void Backend::color(int hue, int sat) {
    if (broken || hue < 0 || hue > 255 || sat < 0 || sat > 255)
        return;
    auto next = current;
    next.rgb[3] = hue;
    next.rgb[4] = sat;
    if (!next.rgb[1])
        next.rgb[1] = 1;
    push(next);
}
static QString flag() { return QDir::homePath() + "/.config/omarchy/air96-sync-off"; }
bool Backend::hasService() const {
    return QFile::exists(QDir::homePath() + "/.config/systemd/user/air96-theme.service");
}
bool Backend::syncEnabled() const { return hasService() && !QFile::exists(flag()); }
void Backend::setSync(bool on) {
    if (!hasService() || on == syncEnabled())
        return;
    QFile marker(flag());
    bool ok =
        on ? (QFileInfo(marker).isFile() && !QFileInfo(marker).isSymLink() && marker.size() == 0 && marker.remove())
           : marker.open(QIODevice::NewOnly | QIODevice::WriteOnly);
    message = ok ? tr("Omarchy preference saved locally.") : tr("Cannot change the sync preference.");
    emit changed();
}

void Backend::refreshBattery() {
    if (!connected || working)
        return;
    if (defer([this] { refreshBattery(); }))
        return;
    working = true;
    emit changed();
    auto lock = std::make_shared<QEventLoopLocker>();
    auto worker = QThread::create([this, lock] {
        int value = -1;
        QString error;
        try {
            value = Via::battery(openDevice());
        } catch (const QString &e) {
            error = e;
        }
        QMetaObject::invokeMethod(this, [this, lock, value, error] {
            working = false;
            original.battery = value;
            if (!error.isEmpty())
                message = error;
            emit changed();
        });
    });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

void Backend::dragLight(int field, int value) {
    const auto previous = current.rgb;
    light(field, value);
    // Keep the first snapshot of a drag so a single Undo restores the whole gesture.
    if (previous != current.rgb)
        dragging = true;
}
void Backend::endDrag() { dragging = false; }

void Backend::setLive(bool on) {
    if (working || !connected || broken || paused)
        return;
    liveEnabled = on;
    emit changed();
}
Via::Lighting Backend::desiredLight() const {
    auto target = liveEnabled ? current.lighting() : original.lighting();
    // The firmware's scale8 setter can reach 254, but cannot restore a factory value of 255.
    if (original.rgb[0] == 255)
        target.rgb[0] = 255;
    return target;
}

// At most one preview request on the wire and one latest desired color. Never queue
// individual motion events. Let reads, saves and shutdown wait for the in-flight reply.
bool Backend::defer(std::function<void()> action) {
    previewTimer.stop();
    if (!sending)
        return false;
    pending = std::move(action);
    working = true;
    emit changed();
    return true;
}
void Backend::queuePreview() {
    if (!connected || broken || paused || working || sending || desiredLight() == shown) {
        previewTimer.stop();
        return;
    }
    if (!previewTimer.isActive())
        previewTimer.start(lastPreview.isValid() ? int(qMax<qint64>(0, 30 - lastPreview.elapsed())) : 0);
}
void Backend::sendPreview() {
    if (sending || working || paused || !connected || broken || desiredLight() == shown)
        return;
    lastPreview.start();
    sending = true;
    emit previewStateChanged();
    auto lock = std::make_shared<QEventLoopLocker>();
    auto worker = QThread::create([this, lock, from = shown, to = desiredLight()] {
        QString error;
        try {
            Via::previewLighting(openDevice(), from, to);
        } catch (const QString &e) {
            error = e;
        }
        QMetaObject::invokeMethod(this, [this, lock, to, error] {
            sending = false;
            auto next = std::exchange(pending, {});
            working = false;
            if (error.isEmpty()) {
                shown = to;
                emit previewStateChanged();
                if (next) {
                    next();
                    return;
                }
                queuePreview();
                return;
            } else {
                // A failed exchange can be partial. Don't overwrite a competing editor.
                paused = true;
                liveEnabled = false;
                connected = false;
                message = error;
            }
            emit changed();
        });
    });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}
void Backend::finishPreview() {
    if (working || defer([this] { finishPreview(); }))
        return;
    if (shown == original.lighting()) {
        emit readyToClose();
        return;
    }
    working = true;
    emit changed();
    auto lock = std::make_shared<QEventLoopLocker>();
    auto worker = QThread::create([this, lock, from = shown, to = original.lighting()] {
        QString error;
        try {
            auto send = openDevice();
            Via::revertLighting(send, from, to);
        } catch (const QString &e) {
            error = e;
        }
        QMetaObject::invokeMethod(this, [this, lock, error] {
            working = false;
            shown = original.lighting();
            if (error.isEmpty()) {
                emit readyToClose();
                return;
            }
            paused = true;
            connected = false;
            liveEnabled = false;
            message = tr("Preview could not be restored. Reconnect and check the lighting.");
            emit changed();
        });
    });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

QVariantList Backend::side() const {
    QVariantList list;
    for (int v : current.side)
        list << v;
    return list;
}
void Backend::dragSide(int field, int value) {
    auto before = current.side;
    sideSetting(field, value);
    if (before != current.side)
        dragging = true;
}
void Backend::sideSetting(int field, int value) {
    constexpr Via::Side limits{4, 5, 4, 7, 1};
    if (working || broken || !connected || current.side == Via::noSide || field < 0 || field >= 5 || value < 0 ||
        value > limits[field])
        return;
    auto next = current;
    next.side[field] = value;
    if (field == 3)
        next.side[4] = 0;
    push(next);
}
QStringList Backend::sideKeys() const {
    // Layer 4 assignments may have been remapped through VIA.
    QStringList result;
    for (int code : {0x7e0f, 0x7e10, 0x7e0d, 0x7e0e, 0x7e12, 0x7e11}) {
        QStringList names;
        for (auto item : positions) {
            auto info = item.toMap();
            if (current.keys[4 * Via::stride + info["pos"].toInt()] == code)
                names << info["base"].toString();
        }
        result << (names.isEmpty() ? QString("—") : names.join(" / "));
    }
    return result;
}
