#include "via.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QtEndian>
#include <fcntl.h>
#include <linux/hidraw.h>
#include <linux/input.h>
#include <memory>
#include <poll.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace Via {
static QByteArray word(int n) { return QByteArray(1, char(n >> 8)) + char(n); }
static int number(const QByteArray &v) { return qFromBigEndian<quint16>(v.data()); }

QString node() {
    QString path;
    QDir root("/sys/class/hidraw");
    for (const auto &name : root.entryList({"hidraw*"}, QDir::Dirs)) {
        const auto dir = root.filePath(name + "/device/");
        QFile version(dir + "../../bcdDevice");
        QFile info(dir + "uevent"), desc(dir + "report_descriptor");
        if (info.open(QFile::ReadOnly) && info.readAll().split('\n').contains("HID_ID=0003:000019F5:00003266") &&
            desc.open(QFile::ReadOnly) &&
            desc.readAll() == QByteArray::fromHex("0660ff0961a1010962150026ff00952075088102096315"
                                                  "0026ff00952075089102c0")) {
            if (!path.isEmpty() || !version.open(QFile::ReadOnly) || version.readAll().trimmed() != "0492")
                throw QObject::tr("Connect one Air96 V2 with Custom 4.9.2.");
            path = "/dev/" + name;
        }
    }
    return path;
}

Exchange openDevice() {
    const auto path = node();
    if (path.isEmpty())
        throw QObject::tr("Connect the Air96 V2 by USB in wired mode.");
    int fd = ::open(path.toLocal8Bit(), O_RDWR | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0)
        throw QObject::tr("USB access denied. Check the air96 udev rule.");
    auto file = std::make_shared<QFile>();
    if (!file->open(fd, QIODevice::ReadWrite, QFileDevice::AutoCloseHandle)) {
        ::close(fd);
        throw QObject::tr("Cannot open USB interface.");
    }
    hidraw_devinfo info{};
    hidraw_report_descriptor desc{};
    int length = 0;
    if (ioctl(fd, HIDIOCGRDESCSIZE, &length) || length < 7 || length >= HID_MAX_DESCRIPTOR_SIZE)
        throw QObject::tr("Cannot open USB interface.");
    desc.size = length;
    if (ioctl(fd, HIDIOCGRAWINFO, &info) || info.vendor != 0x19f5 || info.product != 0x3266 ||
        ioctl(fd, HIDIOCGRDESC, &desc) || info.bustype != BUS_USB ||
        QByteArray((char *)desc.value, desc.size) !=
            (QByteArray::fromHex("0660ff0961a1010962150026ff009520750881020963150"
                                 "026ff00952075089102c0")) ||
        flock(fd, LOCK_EX | LOCK_NB))
        throw QObject::tr("Unexpected or busy USB interface. Close other editors.");
    return [fd, file](QByteArray packet) {
        packet = packet.leftJustified(32, 0);
        packet.prepend(char(0));
        pollfd p{fd, POLLIN, 0};
        QByteArray reply(32, 0);
        if (::write(fd, packet.constData(), 33) != 33 || poll(&p, 1, 1500) != 1 || ::read(fd, reply.data(), 32) != 32)
            throw QObject::tr("USB communication failed. Reconnect and read again.");
        return reply;
    };
}

static QByteArray query(const Exchange &send, QByteArray header, int len = 0) {
    auto reply = send(header);
    if (reply.size() != 32 || !reply.startsWith(header))
        throw QObject::tr("Unexpected VIA reply. Close other editors and reconnect.");
    return reply.mid(header.size(), len);
}
static void readField(const Exchange &send, RGB &result, int id) {
    auto v = query(send, QByteArray::fromHex("0803") + char(id), id == 4 ? 2 : 1);
    result[id - 1] = uchar(v[0]);
    if (id == 4)
        result[4] = uchar(v[1]);
}
RGB readRGB(const Exchange &send) {
    RGB result{};
    for (int id = 1; id <= 4; id++)
        readField(send, result, id);
    if (result[1] > 40)
        throw QObject::tr("Invalid RGB values.");
    return result;
}
// VIA 0x07 only changes the running effect. Keep 0x09 exclusive to an explicit save.
static void setRGB(const Exchange &send, const RGB &from, const RGB &to) {
    if (to[1] > 40 || (to[0] == 255 && from[0] != 255))
        throw QObject::tr("Invalid RGB values.");
    auto set = [&](int id, int value) { query(send, QByteArray::fromHex("0703") + char(id) + char(value)); };
    // HSV writes require the matrix to be enabled, including when restoring an
    // off preset.
    bool hsv = from[0] != to[0] || from[3] != to[3] || from[4] != to[4];
    if (to[1] && from[1] != to[1])
        set(2, to[1]);
    if (!from[1] && !to[1] && hsv)
        set(2, 1);
    if (from[0] != to[0])
        set(1, to[0] ? to[0] + 1 : 0);
    if (from[2] != to[2])
        set(3, to[2]);
    if (from[3] != to[3] || from[4] != to[4])
        query(send, QByteArray::fromHex("070304") + char(to[3]) + char(to[4]));
    if (!to[1] && (from[1] || hsv))
        set(2, 0);
}
void preview(const Exchange &send, const RGB &expected, const RGB &target) {
    if (expected == target)
        return;
    // A slider usually touches just one VIA field. Check that field before and
    // after each change. Save still compares the complete device snapshot.
    const bool color = expected[3] != target[3] || expected[4] != target[4];
    const bool brightness = expected[0] != target[0];
    const bool mode = expected[1] != target[1] || (!expected[1] && (brightness || color));
    auto matches = [&](const RGB &values) {
        auto actual = values;
        if (brightness)
            readField(send, actual, 1);
        if (mode)
            readField(send, actual, 2);
        if (expected[2] != target[2])
            readField(send, actual, 3);
        if (color)
            readField(send, actual, 4);
        return actual == values;
    };
    if (!matches(expected))
        throw QObject::tr("Lighting changed outside the app. Read USB again.");
    setRGB(send, expected, target);
    if (!matches(target))
        throw QObject::tr("Could not verify the lighting preview. Read USB again.");
}
static bool validSide(const Side &s) {
    constexpr Side max{4, 5, 4, 7, 1};
    for (int i = 0; i < 5; i++)
        if (s[i] < 0 || s[i] > max[i])
            return false;
    return true;
}
static QByteArray sideCmd(int op) { return QByteArray::fromHex("fe41393601") + char(op); }
static QByteArray sideReply(int op) { return QByteArray::fromHex("fe41393681") + char(op); }
bool validRecord(const QByteArray &r) {
    if (r.size() != recordSize)
        return false;
    if (r[0] == 0)
        return r == QByteArray(recordSize, 0);
    Side s{};
    for (int j = 0; j < 5; ++j)
        s[j] = uchar(r[j + 6]);
    return (r[0] == 1 || r[0] == 3) && uchar(r[2]) <= 40 && validSide(s) && r.mid(11).isValidUtf8();
}
static void validateBank(const QByteArray &bank) {
    if (bank.size() != presetCount * recordSize)
        throw QObject::tr("Invalid preset bank.");
    for (int i = 0; i < presetCount; ++i)
        if (!validRecord(bank.mid(i * recordSize, recordSize)))
            throw QObject::tr("Invalid preset bank.");
}
static QByteArray presetCmd(const Exchange &send, int op, QByteArray body = {}) {
    auto reply = send(sideCmd(op) + body);
    if (op == 6 && reply.size() == 32 && uchar(reply[0]) == 0xff)
        return {};
    if (reply.size() != 32 || !reply.startsWith(sideReply(op) + body))
        throw QObject::tr("Unexpected firmware or VIA profile.");
    return reply.mid(6 + body.size());
}
static QByteArray readPresets(const Exchange &send) {
    auto info = presetCmd(send, 6);
    if (info.isEmpty())
        return {};
    if (uchar(info[0]) != 1 || uchar(info[1]) != presetCount || uchar(info[2]) != recordSize)
        throw QObject::tr("Unexpected firmware or VIA profile.");
    QByteArray bank;
    for (int i = 0; i < presetCount; ++i)
        bank += presetCmd(send, 7, QByteArray(1, char(i)));
    validateBank(bank);
    return bank;
}
Side readSide(const Exchange &send) {
    auto r = send(sideCmd(3));
    if (r.size() == 32 && uchar(r[0]) == 0xff)
        return noSide; // Original 4.9.2 returns VIA ID_UNHANDLED.
    if (r.size() != 32 || !r.startsWith(sideReply(3)) || r[16] != 0)
        throw QObject::tr("Unexpected firmware or VIA profile.");
    Side result{};
    for (int i = 0; i < 5; i++)
        result[i] = uchar(r[i + 6]);
    if (!validSide(result))
        throw QObject::tr("Invalid side light settings.");
    return result;
}
static void setSide(const Exchange &send, const Side &from, const Side &to, bool save) {
    if (!validSide(from) || !validSide(to))
        throw QObject::tr("Invalid side light settings.");
    int op = save ? 5 : 4;
    auto cmd = sideCmd(op);
    for (int v : to)
        cmd += char(v);
    for (int v : from)
        cmd += char(v);
    auto r = send(cmd);
    if (r.size() != 32 || !r.startsWith(sideReply(op) + cmd.mid(6)) || r[16] != 0)
        throw QObject::tr("Lighting changed outside the app. Read USB again.");
    if (readSide(send) != to)
        throw QObject::tr("Could not verify the lighting preview. Read USB again.");
}
void previewLighting(const Exchange &send, const Lighting &from, const Lighting &to) {
    preview(send, from.rgb, to.rgb);
    if (from.side != to.side) {
        try {
            setSide(send, from.side, to.side, false);
        } catch (const QString &) {
            if (from.rgb != to.rgb && readRGB(send) == to.rgb)
                preview(send, to.rgb, from.rgb);
            throw;
        }
    }
}
void revertLighting(const Exchange &send, const Lighting &from, const Lighting &to) {
    if (from.side != to.side && readSide(send) == from.side)
        setSide(send, from.side, to.side, false);
    if (from.rgb != to.rgb && readRGB(send) == from.rgb)
        preview(send, from.rgb, to.rgb);
}
void write(const Exchange &send, const Image &from, const Image &to, bool saveRGB, bool saveSide) {
    if ((saveSide || from.side != to.side) && (!validSide(from.side) || !validSide(to.side)))
        throw QObject::tr("Invalid side light settings.");
    if (to.rgb[1] > 40 || (to.rgb[0] == 255 && from.rgb[0] != 255))
        throw QObject::tr("Invalid RGB values.");
    if (to.data.size() != size || to.data.back() != 0 || to.data.count(char(0)) < count)
        throw QObject::tr("Invalid macro buffer.");
    if (from.presets.isEmpty() != to.presets.isEmpty())
        throw QObject::tr("Unexpected firmware or VIA profile.");
    if (!to.presets.isEmpty())
        validateBank(to.presets);
    if (!(read(send) == from))
        throw QObject::tr("Keyboard changed. Read it again before writing.");
    if (from.presets != to.presets) {
        for (int i = 0; i < presetCount; ++i)
            if (from.record(i) != to.record(i))
                presetCmd(send, 8, QByteArray(1, char(i)) + to.record(i));
        presetCmd(send, 9);
        if (readPresets(send) != to.presets)
            throw QObject::tr("Verification failed. Restore the backup.");
    }
    if (from.data != to.data) {
        // Mark the buffer incomplete until all modified chunks verify.
        auto put = [&](int offset, QByteArray bytes) {
            auto address = word(offset) + char(bytes.size());
            query(send, "\x0f" + address + bytes);
            if (query(send, "\x0e" + address, bytes.size()) != bytes)
                throw QObject::tr("Verification failed. Restore the backup.");
        };
        put(size - 1, QByteArray(1, 1));
        for (int i = 0; i < size - 1; i += 28) {
            auto chunk = to.data.mid(i, qMin(28, size - 1 - i));
            if (chunk != from.data.mid(i, chunk.size()))
                put(i, chunk);
        }
        put(size - 1, QByteArray(1, 0));
    }
    for (int i = 0; i < int(to.keys.size()); i++)
        if (from.keys[i] != to.keys[i])
            query(send,
                  "\x05" + QByteArray(1, char(i / stride)) + char(i % stride / 21) + char(i % 21) + word(to.keys[i]));
    if (from.rgb != to.rgb)
        setRGB(send, from.rgb, to.rgb);
    // Op 5 saves both lighting groups in one firmware configuration update.
    if (saveSide || from.side != to.side)
        setSide(send, from.side, to.side, saveSide);
    if (saveRGB && !saveSide) {
        query(send, QByteArray::fromHex("0903"));
    }
    if (!(read(send) == to))
        throw QObject::tr("Verification failed. Restore the backup.");
}
int battery(const Exchange &send) {
    auto status = send(QByteArray::fromHex("fe4139360101"));
    if (status.size() != 32 || !status.startsWith(QByteArray::fromHex("fe4139368101")))
        throw QObject::tr("Unexpected firmware or VIA profile.");
    int pct = uchar(status[6]);
    if (pct > 100)
        return -1;
    return status[7] == 3 && pct < 95 ? -2 : pct;
}
Image read(const Exchange &send) {
    Image result;
    result.battery = battery(send);
    if (number(query(send, "\x01", 2)) != 12 || query(send, "\x0c", 1)[0] != count ||
        number(query(send, "\x0d", 2)) != size || query(send, "\x11", 1)[0] != 8)
        throw QObject::tr("Unexpected firmware or VIA profile.");
    auto block = [&](char op, int length) {
        QByteArray bytes;
        for (int i = 0; i < length; i += 28) {
            int n = qMin(28, length - i);
            bytes += query(send, QByteArray(1, op) + word(i) + char(n), n);
        }
        return bytes;
    };
    auto keys = block(0x12, 2016);
    for (int i = 0; i < 1008; i++)
        result.keys[i] = number(keys.mid(i * 2, 2));
    result.data = block(0x0e, size);
    result.rgb = readRGB(send);
    result.side = readSide(send);
    if (result.side != noSide)
        result.presets = readPresets(send);
    return result;
}
static const QByteArray id = "Air96-0492-VIA12-v1:";
static const QByteArray idSide = "Air96-0492-VIA12-v2:";
static const QByteArray idBank = "Air96-0492-VIA12-v3:";
QByteArray pack(const Image &image) {
    QByteArray bytes = !image.presets.isEmpty() ? idBank : image.side == noSide ? id : idSide;
    for (int k : image.keys)
        bytes += word(k);
    for (int v : image.rgb)
        bytes += char(v);
    if (image.side != noSide)
        for (int v : image.side)
            bytes += char(v);
    return bytes + image.presets + image.data;
}
Image unpack(QByteArray bytes) {
    const bool bank = bytes.startsWith(idBank);
    const bool extended = bank || bytes.startsWith(idSide);
    if ((!extended && !bytes.startsWith(id)) ||
        bytes.size() != id.size() + 2016 + 5 + (extended ? 5 : 0) + (bank ? recordSize * presetCount : 0) + size)
        throw QObject::tr("Invalid backup.");
    Image image;
    for (int i = 0; i < 1008; i++)
        image.keys[i] = number(bytes.mid(id.size() + 2 * i, 2));
    for (int i = 0; i < 5; i++)
        image.rgb[i] = uchar(bytes[id.size() + 2016 + i]);
    if (image.rgb[1] > 40)
        throw QObject::tr("Invalid backup.");
    if (extended) {
        for (int i = 0; i < 5; i++)
            image.side[i] = uchar(bytes[id.size() + 2021 + i]);
        if (!validSide(image.side))
            throw QObject::tr("Invalid backup.");
    }
    if (bank) {
        image.presets = bytes.mid(id.size() + 2026, recordSize * presetCount);
        validateBank(image.presets);
    }
    image.data = bytes.right(size);
    return image;
}
} // namespace Via
