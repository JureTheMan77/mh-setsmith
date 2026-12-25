#include "card_colours.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>

namespace {
    const QColor GOOD_HUE(46, 160, 90);
    const QColor BAD_HUE(217, 83, 79);
    const QColor WARN_HUE(214, 137, 16);
    const QColor MUTED_HUE(132, 132, 138);

    double luminance(const QColor& colour) {
        const auto channel = [](const double value) { return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4); };
        return 0.2126 * channel(colour.redF()) + 0.7152 * channel(colour.greenF()) + 0.0722 * channel(colour.blueF());
    }

    QColor over(const QColor& ground, const double part) {
        const auto mix = [part](const int from) { return static_cast<int>(std::lround(from * (1 - part) + 128 * part)); };
        return {mix(ground.red()), mix(ground.green()), mix(ground.blue())};
    }

    // blending rounds a ground by a step, so each ground counts with its neighbours a step away in every channel
    std::vector<double> ground_luminances(const std::span<const QColor> grounds) {
        std::vector<double> out;
        for (const QColor& ground : grounds) {
            out.push_back(luminance(ground));
            for (const int step : {-1, 1}) {
                for (int channel = 0; channel < 3; channel++) {
                    std::array<int, 3> rgb = {ground.red(), ground.green(), ground.blue()};
                    rgb.at(channel) = std::clamp(rgb.at(channel) + step, 0, 255);
                    out.push_back(luminance(QColor(rgb.at(0), rgb.at(1), rgb.at(2))));
                }
            }
        }
        return out;
    }

    double ratio(const double one, const double other) {
        return (std::max(one, other) + 0.05) / (std::min(one, other) + 0.05);
    }

    double weakest(const double colour, const std::vector<double>& grounds) {
        double out = std::numeric_limits<double>::max();
        for (const double ground : grounds) {
            out = std::min(out, ratio(colour, ground));
        }
        return out;
    }

    // the pane of a tab, as Fusion fills it
    QColor tab_pane(const QPalette& palette) {
        QColor button = palette.color(QPalette::Button);
        const int grey = qGray(button.rgb());
        button = button.lighter(100 + std::max(1, (180 - grey) / 6));
        button.setHsv(button.hue(), static_cast<int>(button.saturation() * 0.75), button.value(), button.alpha());
        return QColor::fromRgb(button.lighter(104).rgb());
    }

    QColor role(const QColor& hue, const QPalette& palette, const surface on, const double minimum) {
        return readable(hue, grounds(palette, on), minimum);
    }
}

double contrast_ratio(const QColor& first, const QColor& second) {
    return ratio(luminance(first), luminance(second));
}

std::vector<QColor> grounds(const QPalette& palette, const surface on) {
    if (on == surface::view) {
        return {palette.color(QPalette::Base), palette.color(QPalette::AlternateBase)};
    }
    const QColor window = palette.color(QPalette::Window);
    return {window, tab_pane(palette), over(window, CARD_TINT), over(window, CARD_HOVER_TINT)};
}

QColor readable(const QColor& hue, const std::span<const QColor> grounds, const double minimum) {
    const std::vector<double> lights = ground_luminances(grounds);
    if (weakest(luminance(hue), lights) >= minimum) {
        return hue;
    }
    const int own = hue.lightness();
    std::optional<QColor> nearest;
    int distance = std::numeric_limits<int>::max();
    QColor strongest = hue;
    double best = 0;
    for (int lightness = 0; lightness <= 255; lightness++) {
        const QColor candidate = QColor::fromHsl(hue.hslHue(), hue.hslSaturation(), lightness);
        const double reached = weakest(luminance(candidate), lights);
        if (reached >= minimum && std::abs(lightness - own) < distance) {
            nearest = candidate;
            distance = std::abs(lightness - own);
        }
        if (reached > best) {
            best = reached;
            strongest = candidate;
        }
    }
    return nearest.value_or(strongest);
}

QColor muted_colour(const QPalette& palette, const surface on) {
    return role(MUTED_HUE, palette, on, TEXT_CONTRAST);
}

QColor good_colour(const QPalette& palette, const surface on) {
    return role(GOOD_HUE, palette, on, TEXT_CONTRAST);
}

QColor bad_colour(const QPalette& palette, const surface on) {
    return role(BAD_HUE, palette, on, TEXT_CONTRAST);
}

QColor warn_colour(const QPalette& palette, const surface on) {
    return role(WARN_HUE, palette, on, TEXT_CONTRAST);
}

QColor link_colour(const QPalette& palette, const surface on) {
    return role(palette.color(QPalette::Link), palette, on, TEXT_CONTRAST);
}

QColor highlight_colour(const QPalette& palette, const surface on) {
    return role(palette.color(QPalette::Highlight), palette, on, GRAPHIC_CONTRAST);
}

QColor line_colour(const QPalette& palette, const surface on) {
    // between the text and its ground, so that it shows on light and dark palettes alike
    const QColor text = palette.color(on == surface::view ? QPalette::Text : QPalette::WindowText);
    const QColor ground = palette.color(on == surface::view ? QPalette::Base : QPalette::Window);
    const auto mix = [](const int from, const int to) { return (from * 45 + to * 55) / 100; };
    return role(QColor(mix(text.red(), ground.red()), mix(text.green(), ground.green()), mix(text.blue(), ground.blue())), palette, on, GRAPHIC_CONTRAST);
}

QColor blended(const QColor& ground, const QColor& hue, const double share) {
    const auto mix = [share](const int from, const int to) { return static_cast<int>(std::lround(from * (1 - share) + to * share)); };
    return {mix(ground.red(), hue.red()), mix(ground.green(), hue.green()), mix(ground.blue(), hue.blue())};
}
