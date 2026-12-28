#include "backend.h"
#include <QDesktopServices>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

namespace {
QString directory() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/presets"; }
QByteArray encode(const Via::Lighting &light, const QString &name, bool favorite) {
    QByteArray data(1, favorite ? 3 : 1);
    for (auto v : light.rgb)
        data += char(v);
    for (auto v : light.side)
        data += char(v);
    auto label = name.trimmed().toUtf8().left(Via::recordSize - data.size());
    while (!label.isValidUtf8())
        label.chop(1);
    return (data + label).leftJustified(Via::recordSize, 0);
}
Via::Lighting decode(const QByteArray &r) {
    Via::Lighting result;
    for (int i = 0; i < 5; ++i) {
        result.rgb[i] = uchar(r[i + 1]);
        result.side[i] = uchar(r[i + 6]);
    }
    return result;
}
QJsonArray array(const Via::RGB &values) {
    QJsonArray a;
    for (auto v : values)
        a.append(v);
    return a;
}
bool parse(const QJsonValue &value, Via::RGB &values) {
    auto a = value.toArray();
    if (a.size() != 5)
        return false;
    for (int i = 0; i < 5; ++i) {
        values[i] = a[i].toInt(-1);
        if (values[i] < 0 || values[i] > 255)
            return false;
    }
    return true;
}
} // namespace
QVariantList Backend::presets() const {
    QVariantList list;
    std::array<QStringList, Via::presetCount> bindings;
    for (int layer = 0; layer < 8; ++layer)
        for (const auto &key : positions) {
            const auto k = key.toMap();
            const auto i = current.keys[layer * Via::stride + k["pos"].toInt()] - Via::firstPreset;
            if (i >= 0 && i < Via::presetCount)
                bindings[i] << QString("L%1 · %2").arg(layer).arg(k["base"].toString());
        }
    for (int i = 0; i < Via::presetCount; ++i) {
        auto r = current.record(i);
        if (r.isEmpty())
            r = QByteArray(Via::recordSize, 0);
        const auto light = decode(r);
        const int code = Via::firstPreset + i;
        list << QVariantMap{{"tag", label(code)},
                            {"title", QString::fromUtf8(r.mid(11).split(0).first())},
                            {"used", r[0] != 0},
                            {"favorite", r[0] == 3},
                            {"effect", light.rgb[1]},
                            {"hue", light.rgb[3]},
                            {"sat", light.rgb[4]},
                            {"brightness", light.rgb[0]},
                            {"side", light.side[0]},
                            {"bindings", bindings[i].join(", ")},
                            {"changed", current.record(i) != original.record(i)}};
    }
    return list;
}
void Backend::putRecord(int slot, const QByteArray &r) {
    if (!onboard() || broken || working || slot < 0 || slot >= Via::presetCount || !Via::validRecord(r))
        return;
    auto next = current;
    next.presets.replace(slot * Via::recordSize, Via::recordSize, r);
    push(next);
}
void Backend::capture(int slot, QString title, bool favorite) {
    putRecord(slot, encode(current.lighting(), title, favorite));
}
void Backend::favorite(int slot) {
    if (!onboard() || slot < 0 || slot >= Via::presetCount)
        return;
    auto r = current.record(slot);
    if (!r[0])
        return;
    r[0] = r[0] == 1 ? 3 : 1;
    putRecord(slot, r);
}
void Backend::clearPreset(int slot) { putRecord(slot, QByteArray(Via::recordSize, 0)); }
void Backend::useLighting(Via::Lighting light) {
    if (working || broken)
        return;
    auto next = current;
    if (light.rgb[0] == 255 && original.rgb[0] != 255)
        light.rgb[0] = 254;
    next.rgb = light.rgb;
    if (next.side != Via::noSide)
        next.side = light.side;
    push(next);
}
void Backend::loadPreset(int slot) {
    if (!onboard() || slot < 0 || slot >= Via::presetCount)
        return;
    auto r = current.record(slot);
    if (r[0])
        useLighting(decode(r));
}
void Backend::openLibrary() {
    if (QDir().mkpath(directory()))
        QDesktopServices::openUrl(QUrl::fromLocalFile(directory()));
}
void Backend::refreshLibrary() {
    paths.clear();
    titles.clear();
    localLights.clear();
    QDir dir(directory());
    for (const auto &file : dir.entryInfoList({"*.json"}, QDir::Files | QDir::NoSymLinks, QDir::Time)) {
        QFile f(file.absoluteFilePath());
        if (file.size() > 8192 || !f.open(QFile::ReadOnly))
            continue;
        auto obj = QJsonDocument::fromJson(f.read(8193)).object();
        auto title = obj["name"].toString().trimmed();
        Via::Lighting light;
        if (obj["format"].toString() != "Air96-Lighting-1" || title.isEmpty() || title.size() > 80 ||
            !parse(obj["rgb"], light.rgb) || !parse(obj["side"], light.side) ||
            !Via::validRecord(encode(light, title, false)))
            continue;
        paths << file.absoluteFilePath();
        titles << title;
        localLights << light;
    }
    emit libraryChanged();
}
void Backend::saveLocal(QString title, int replace) {
    title = title.trimmed();
    if (working || broken || title.isEmpty() || title.size() > 80 || current.side == Via::noSide || replace < -1 ||
        replace >= paths.size())
        return;
    auto path =
        replace < 0 ? directory() + "/" + QUuid::createUuid().toString(QUuid::WithoutBraces) + ".json" : paths[replace];
    if (QFileInfo(path).isSymLink())
        return;
    QSaveFile f(path);
    auto data = QJsonDocument(QJsonObject{{"format", "Air96-Lighting-1"},
                                          {"name", title},
                                          {"rgb", array(current.rgb)},
                                          {"side", array(current.side)}})
                    .toJson();
    if (!QDir().mkpath(directory()) || !f.open(QFile::WriteOnly) || f.write(data) != data.size() || !f.commit()) {
        message = tr("Cannot save the preset.");
    } else {
        refreshLibrary();
        message = tr("Preset saved on this computer.");
    }
    emit changed();
}
void Backend::loadLocal(int row) {
    if (row >= 0 && row < localLights.size())
        useLighting(localLights[row]);
}
