#include "macro.h"
#include <QCoreApplication>

namespace Macro {
QStringList keys() {
    QStringList list;
    for (char c = 'A'; c <= 'Z'; ++c)
        list << QString(QChar(c));
    list << QString("1 2 3 4 5 6 7 8 9 0 Enter Esc Backspace Tab Space - = [ ] \\ # ; ' ` , . / CapsLock").split(' ');
    for (int i = 1; i <= 12; ++i)
        list << "F" + QString::number(i);
    list << QString("PrintScreen ScrollLock Pause Insert Home PageUp Delete End PageDown Right Left Down Up NumLock "
                    "Num/ Num* Num- Num+ NumEnter Num1 Num2 Num3 Num4 Num5 Num6 Num7 Num8 Num9 Num0 Num.")
                .split(' ');
    return list;
}
QByteArray chord(int key, int modifiers) {
    if (key < 0 || key >= keys().size() || modifiers < 0 || modifiers > 15)
        return {};
    QByteArray result;
    for (int i = 0; i < 4; ++i)
        if (modifiers & (1 << i))
            result += "\1\2" + QByteArray(1, char(224 + i));
    result += "\1\1" + QByteArray(1, char(4 + key));
    for (int i = 3; i >= 0; --i)
        if (modifiers & (1 << i))
            result += "\1\3" + QByteArray(1, char(224 + i));
    return result;
}
QVariantList steps(const QByteArray &slot) {
    QVariantList list;
    static const auto names = keys();
    for (int start = 0; start < slot.size();) {
        int end = start, kind = -1, mods = 0, key = -1;
        QString label;
        if (slot[start] == 1) {
            while (end + 2 < slot.size() && slot.mid(end, 2) == "\1\2" && uchar(slot[end + 2]) >= 224 &&
                   uchar(slot[end + 2]) <= 227) {
                mods |= 1 << (uchar(slot[end + 2]) - 224);
                end += 3;
            }
            if (end + 2 < slot.size() && slot.mid(end, 2) == "\1\1") {
                key = uchar(slot[end + 2]) - 4;
                auto bytes = chord(key, mods);
                if (!bytes.isEmpty() && slot.mid(start, bytes.size()) == bytes) {
                    kind = 1;
                    end = start + bytes.size();
                    if (mods & 1)
                        label += "Ctrl + ";
                    if (mods & 2)
                        label += "Shift + ";
                    if (mods & 4)
                        label += "Alt + ";
                    if (mods & 8)
                        label += "Super + ";
                    label += names[key];
                }
            }
            if (slot.mid(start, 2) == "\1\4") {
                int sep = slot.indexOf('|', start + 2);
                bool ok = false;
                const auto digits = slot.mid(start + 2, sep - start - 2);
                int ms = digits.toInt(&ok);
                if (sep >= 0 && ok && ms >= 0 && ms <= 9999 && QByteArray::number(ms) == digits) {
                    kind = 2;
                    label = QString::number(ms);
                    end = sep + 1;
                }
            }
        } else {
            while (end < slot.size() && slot[end] >= 32 && slot[end] <= 126)
                ++end;
            if (end > start) {
                kind = 0;
                label = QString::fromLatin1(slot.mid(start, end - start));
            }
        }
        // Unrecognized VIA actions are kept together so a held key cannot be split.
        if (kind < 0)
            return {QVariantMap{{"kind", 3},
                                {"label", QObject::tr("Original VIA sequence · %1 bytes").arg(slot.size())},
                                {"start", 0},
                                {"length", slot.size()},
                                {"mods", 0},
                                {"key", 0}}};
        list << QVariantMap{{"kind", kind},          {"label", label}, {"start", start},
                            {"length", end - start}, {"mods", mods},   {"key", key}};
        start = end;
    }
    return list;
}
QList<QByteArray> split(const Via::Image &image) {
    if (image.data.size() != Via::size || image.data.back() != 0 || image.data.count(char(0)) < Via::count)
        throw QObject::tr("Incomplete macro data. Restore a backup before editing.");
    return image.data.split(char(0)).mid(0, Via::count);
}
int used(const Via::Image &image) {
    int pos = 0;
    for (int i = 0; i < Via::count; ++i)
        pos = image.data.indexOf(char(0), pos) + 1;
    return pos;
}
bool replace(Via::Image &image, int slot, const QByteArray &value) {
    if (slot < 0 || slot >= Via::count || value.contains(char(0)))
        return false;
    auto all = split(image);
    all[slot] = value;
    QByteArray data;
    for (const auto &part : all)
        data += part + char(0);
    if (data.size() > Via::size)
        return false;
    // Keep trailing storage as read, except for bytes released by shortening a macro.
    image.data.replace(0, qMax(used(image), int(data.size())),
                       data.leftJustified(qMax(used(image), int(data.size())), 0));
    return true;
}
} // namespace Macro
