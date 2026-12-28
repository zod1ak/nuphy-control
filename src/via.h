#pragma once
#include <QByteArray>
#include <QString>
#include <array>
#include <functional>
namespace Via {
constexpr int size = 2032, count = 16, macro = 0x7700, stride = 6 * 21;
using RGB = std::array<int, 5>;
// Both side bars share one mode, brightness, speed (0 is fastest), palette index and rainbow flag.
using Side = std::array<int, 5>;
constexpr Side noSide{-1, 0, 0, 0, 0};
struct Lighting {
    RGB rgb;
    Side side = noSide;
    bool operator==(const Lighting &o) const { return rgb == o.rgb && side == o.side; }
    bool operator!=(const Lighting &o) const { return !(*this == o); }
};
constexpr int presetCount = 32, recordSize = 25, firstPreset = 0x7e18, cycle = firstPreset + presetCount;
bool validRecord(const QByteArray &r);
struct Image {
    QByteArray presets; // Empty if the firmware does not advertise support.
    QByteArray record(int index) const { return presets.mid(index * recordSize, recordSize); }
    QByteArray data = QByteArray(size, 0);
    std::array<int, stride * 8> keys{};
    // Brightness, effect, speed, hue, saturation.
    RGB rgb{151, 30, 127, 26, 71};
    Side side = noSide;
    Lighting lighting() const { return {rgb, side}; }
    int battery = -1;
    bool operator==(const Image &o) const {
        return presets == o.presets && data == o.data && keys == o.keys && lighting() == o.lighting();
    }
};
using Exchange = std::function<QByteArray(QByteArray)>;
QString node();
Exchange openDevice();
int battery(const Exchange &send);
RGB readRGB(const Exchange &send);
void preview(const Exchange &send, const RGB &expected, const RGB &target);
Side readSide(const Exchange &send);
void previewLighting(const Exchange &send, const Lighting &from, const Lighting &to);
void revertLighting(const Exchange &send, const Lighting &from, const Lighting &to);
Image read(const Exchange &send);
void write(const Exchange &send, const Image &from, const Image &to, bool saveRGB, bool saveSide = false);
inline void write(const Exchange &send, const Image &from, const Image &to) {
    write(send, from, to, from.rgb != to.rgb, from.side != to.side);
}
QByteArray pack(const Image &image);
Image unpack(QByteArray bytes);
} // namespace Via
