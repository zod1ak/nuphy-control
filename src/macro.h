#pragma once
#include "via.h"
#include <QStringList>
#include <QVariantList>

namespace Macro {
QStringList keys();
QByteArray chord(int key, int modifiers);
QVariantList steps(const QByteArray &slot);
QList<QByteArray> split(const Via::Image &image);
int used(const Via::Image &image);
bool replace(Via::Image &image, int slot, const QByteArray &value);
} // namespace Macro
