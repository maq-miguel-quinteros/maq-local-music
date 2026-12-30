#include "theme.h"

#include <QVariant>
#include <cmath>

namespace {

const QHash<QString, QColor> &fallbackColors() {
    static const QHash<QString, QColor> colors{
        {"accent", QColor("#FFD60A")},  {"background", QColor("#0e0e10")}, {"foreground", QColor("#e6e6e9")},
        {"selection", QColor("#3a3a40")}, {"muted", QColor("#5c5c66")},    {"red", QColor("#f7768e")},
        {"green", QColor("#9ece6a")},   {"yellow", QColor("#e0af68")},     {"orange", QColor("#ff9e64")},
        {"blue", QColor("#7aa2f7")},    {"magenta", QColor("#bb9af7")},    {"cyan", QColor("#7dcfff")},
    };
    return colors;
}

double luminance(const QColor &color) {
    const auto linear = [](double value) { return value <= .04045 ? value / 12.92 : std::pow((value + .055) / 1.055, 2.4); };
    return .2126 * linear(color.redF()) + .7152 * linear(color.greenF()) + .0722 * linear(color.blueF());
}

} // namespace

Theme::Theme(QObject *parent) : QObject(parent) {}

QColor Theme::color(const QString &key) const {
    if (const auto it = m_colors.constFind(key); it != m_colors.constEnd())
        return *it;
    return fallbackColors().value(key, fallbackColors().value("foreground"));
}

QVariantMap Theme::colors() const {
    QVariantMap result;
    for (auto it = fallbackColors().cbegin(); it != fallbackColors().cend(); ++it)
        result.insert(it.key(), it.value());
    for (auto it = m_colors.cbegin(); it != m_colors.cend(); ++it)
        result.insert(it.key(), it.value());
    return result;
}

QColor Theme::accentForeground() const {
    return luminance(accent()) > .179 ? QColor("black") : QColor("white");
}

void Theme::applySystemTheme(const QVariantMap &colors, bool light, int radius) {
    QHash<QString, QColor> nextColors;
    for (auto it = colors.cbegin(); it != colors.cend(); ++it) {
        const QColor color = it.value().value<QColor>();
        if (color.isValid())
            nextColors.insert(it.key(), color);
    }

    const int nextRadius = qMax(0, radius);
    if (nextColors == m_colors && light == m_light && nextRadius == m_radius)
        return;
    m_colors = nextColors;
    m_light = light;
    m_radius = nextRadius;
    emit changed();
}
