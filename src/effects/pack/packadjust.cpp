// Extended effects: adjustments and colour operations.
#include "packcommon.h"

namespace Pack {
namespace {

struct Tone {
    float exposure = 0;     // stops
    float brightness = 0, contrast = 0, highlights = 0, shadows = 0;   // -1..1
    float gamma = 1;
    float temperature = 0, tint = 0, saturation = 0, vibrance = 0, lightness = 0;   // -1..1
    float hue = 0;          // degrees
};

float contrasted(float v, float c) { return (v - 0.5f) * (c < 0 ? 1 + c : 1 + 3 * c) + 0.5f; }

Px applyTone(Px p, const Tone &t) {
    const auto each = [&p](auto fn) { p.r = fn(p.r); p.g = fn(p.g); p.b = fn(p.b); };
    if (t.exposure != 0) {
        const float k = std::pow(2.f, t.exposure);
        each([k](float v) { return v * k; });
    }
    if (t.temperature != 0) { p.r += t.temperature * 0.2f; p.b -= t.temperature * 0.2f; }
    if (t.tint != 0) { p.g -= t.tint * 0.2f; p.r += t.tint * 0.07f; p.b += t.tint * 0.07f; }
    if (t.highlights != 0 || t.shadows != 0) {
        const float l = clamp01(luma(p));
        const float add = 0.4f * (t.highlights * smooth(0.4f, 0.9f, l) + t.shadows * (1 - smooth(0.1f, 0.6f, l)));
        each([add](float v) { return v + add; });
    }
    if (t.brightness != 0) each([&](float v) { return v + t.brightness * 0.5f; });
    if (t.contrast != 0) each([&](float v) { return contrasted(v, t.contrast); });
    if (t.gamma != 1) each([&](float v) { return std::pow(clamp01(v), 1 / t.gamma); });
    if (t.saturation != 0 || t.vibrance != 0) {
        const float hi = std::max({p.r, p.g, p.b}), lo = std::min({p.r, p.g, p.b});
        const float k = (1 + t.saturation) * (1 + t.vibrance * (1 - clamp01(hi - lo)));
        const float l = luma(p);
        each([&](float v) { return l + (v - l) * k; });
    }
    if (t.hue != 0 || t.lightness != 0) {
        each(clamp01);
        Hsl c = toHsl(p);
        c.h += t.hue;
        p = fromHsl(c, p.a);
        const float to = t.lightness > 0 ? 1.f : 0.f, k = std::abs(t.lightness);
        each([&](float v) { return mix(v, to, k); });
    }
    return p;
}

QImage blackAndWhitePlus(const QImage &in, const Args &a) {
    const float r = a.pct("red"), g = a.pct("green"), b = a.pct("blue");
    const float light = a.pct("brightness") * 0.5f, contrast = a.pct("contrast");
    const float strength = a.b("tint") ? a.pct("tintAmount") : 0.f;
    const Hsl tint = toHsl(toPx(a.color("tintColor")));
    return mapPixels(in, [&](Px p, int, int) {
        const float v = clamp01(contrasted(p.r * r + p.g * g + p.b * b + light, contrast));
        const Px gray{v, v, v, p.a};
        return strength > 0 ? mixRgb(gray, fromHsl({tint.h, tint.s, v}, p.a), strength) : gray;
    });
}

QImage colorBalancePlus(const QImage &in, const Args &a) {
    const float r = a.pct("red") * 0.5f, g = a.pct("green") * 0.5f, b = a.pct("blue") * 0.5f;
    const int range = a.i("range");
    const bool keep = a.b("keepLuminosity");
    return mapPixels(in, [&](Px p, int, int) {
        const float l = luma(p);
        const float lo = 1 - smooth(0.1f, 0.6f, l), hi = smooth(0.4f, 0.9f, l);
        const float w = range == 0 ? 1 : range == 1 ? lo : range == 3 ? hi : clamp01(1 - lo - hi);
        Px q{clamp01(p.r + r * w), clamp01(p.g + g * w), clamp01(p.b + b * w), p.a};
        if (keep) {
            const float d = l - luma(q);
            q.r += d; q.g += d; q.b += d;
        }
        return q;
    });
}

QImage combinedAdjustments(const QImage &in, const Args &a) {
    Tone t;
    t.exposure = a.i("exposure") / 100.f;
    t.brightness = a.pct("brightness");
    t.contrast = a.pct("contrast");
    t.gamma = std::max(0.01, a.pct("gamma"));
    t.highlights = a.pct("highlights");
    t.shadows = a.pct("shadows");
    t.temperature = a.pct("temperature");
    t.tint = a.pct("tint");
    t.hue = a.i("hue");
    t.saturation = a.pct("saturation");
    t.vibrance = a.pct("vibrance");
    t.lightness = a.pct("lightness");
    return mapPixels(in, [&](Px p, int, int) { return applyTone(p, t); });
}

QImage transparency(const QImage &in, const Args &a) {
    const float k = a.pct("opacity");
    const bool absolute = a.i("mode") == 1;
    return mapPixels(in, [&](Px p, int, int) {
        // Setting an absolute value must not reveal the undefined colour of empty pixels.
        p.a = absolute ? (p.a > 0 ? k : 0) : p.a * k;
        return p;
    });
}

QImage hueSaturationPlus(const QImage &in, const Args &a) {
    const float hue = a.i("hue"), sat = a.pct("saturation"), light = a.pct("lightness");
    const int range = a.i("range");
    const bool colorize = a.b("colorize");
    Tone t;
    t.hue = hue; t.saturation = sat; t.lightness = light;
    return mapPixels(in, [&](Px p, int, int) {
        const Hsl c = toHsl(p);
        float w = 1;
        if (range > 0) {
            float d = std::abs(c.h - (range - 1) * 60);
            d = std::min(d, 360 - d);
            w = (1 - smooth(25, 55, d)) * smooth(0, 0.1f, c.s);   // greys belong to no range
            if (w <= 0) return p;
        }
        Px q = p;
        if (colorize) {
            Tone lightOnly;
            lightOnly.lightness = light;
            q = applyTone(fromHsl({hue, 0.5f + sat * 0.5f, c.l}, p.a), lightOnly);
        } else {
            q = applyTone(p, t);
        }
        return mixRgb(p, q, w);
    });
}

QImage photoAdjustments(const QImage &in, const Args &a) {
    Tone t;
    t.exposure = a.i("exposure") / 100.f;
    t.contrast = a.pct("contrast");
    t.highlights = a.pct("highlights");
    t.shadows = a.pct("shadows");
    t.temperature = a.pct("temperature");
    t.tint = a.pct("tint");
    t.vibrance = a.pct("vibrance");
    t.saturation = a.pct("saturation");
    QImage out = mapPixels(in, [&](Px p, int, int) { return applyTone(p, t); });
    if (const float clarity = a.pct("clarity"); clarity != 0)   // local contrast, midtones only
        out = addDetail(out, 40, clarity, [](float l, float) { return 4 * l * (1 - l); });
    if (const float sharp = a.pct("sharpness"); sharp > 0)
        out = addDetail(out, 2, sharp * 2, [](float, float) { return 1.f; });
    return out;
}

QImage complementary(const QImage &in, const Args &a) {
    static const float shift[] = {180, 150, 210, 120, 240, 90, 270};
    const float hue = shift[std::clamp(a.i("scheme"), 0, 6)], k = a.pct("amount");
    return mapPixels(in, [&](Px p, int, int) {
        Hsl c = toHsl(p);
        c.h += hue;
        return mixRgb(p, fromHsl(c, p.a), k);
    });
}

} // namespace

void addAdjustments(std::vector<Definition> &list) {
    using Id = MenuIcons::Id;
    list.push_back({"blackWhitePlus", "Noir et blanc+", Menu::Adjustments, Id::BlackWhitePlus,
        {intP("red", "Rouge", -100, 200, 30, " %"), intP("green", "Vert", -100, 200, 59, " %"),
         intP("blue", "Bleu", -100, 200, 11, " %"), intP("brightness", "Luminosité", -100, 100, 0),
         intP("contrast", "Contraste", -100, 100, 0), boolP("tint", "Teinter", false),
         colorP("tintColor", "Couleur de la teinte", QColor(160, 112, 60)),
         intP("tintAmount", "Intensité de la teinte", 0, 100, 60, " %")},
        blackAndWhitePlus});
    list.push_back({"colorBalancePlus", "Balance des couleurs+", Menu::Adjustments, Id::ColorBalancePlus,
        {choiceP("range", "Tons", {"Tous les tons", "Tons sombres", "Tons moyens", "Tons clairs"}),
         intP("red", "Cyan / Rouge", -100, 100, 0), intP("green", "Magenta / Vert", -100, 100, 0),
         intP("blue", "Jaune / Bleu", -100, 100, 0), boolP("keepLuminosity", "Préserver la luminosité", true)},
        colorBalancePlus});
    list.push_back({"combined", "Ajustements combinés", Menu::Adjustments, Id::CombinedAdjustments,
        {intP("exposure", "Exposition", -300, 300, 0, "", 2), intP("brightness", "Luminosité", -100, 100, 0),
         intP("contrast", "Contraste", -100, 100, 0), intP("gamma", "Gamma", 20, 500, 100, "", 2),
         intP("highlights", "Hautes lumières", -100, 100, 0), intP("shadows", "Basses lumières", -100, 100, 0),
         intP("temperature", "Température", -100, 100, 0), intP("tint", "Teinte vert / magenta", -100, 100, 0),
         intP("hue", "Teinte", -180, 180, 0, "°"), intP("saturation", "Saturation", -100, 100, 0),
         intP("vibrance", "Vibrance", -100, 100, 0), intP("lightness", "Clarté", -100, 100, 0)},
        combinedAdjustments});
    list.push_back({"transparency", "Transparence", Menu::Adjustments, Id::Transparency,
        {intP("opacity", "Opacité", 0, 100, 50, " %"),
         choiceP("mode", "Mode", {"Relatif à l'opacité actuelle", "Opacité uniforme"})},
        transparency});
    list.push_back({"hueSatPlus", "Teinte / Saturation+", Menu::Adjustments, Id::HueSaturationPlus,
        {choiceP("range", "Couleurs", {"Toutes les couleurs", "Rouges", "Jaunes", "Verts", "Cyans", "Bleus", "Magentas"}),
         intP("hue", "Teinte", -180, 180, 0, "°"), intP("saturation", "Saturation", -100, 100, 0),
         intP("lightness", "Clarté", -100, 100, 0), boolP("colorize", "Coloriser", false)},
        hueSaturationPlus});
    list.push_back({"complementary", "Couleurs complémentaires", Menu::Color, Id::ComplementaryColors,
        {choiceP("scheme", "Harmonie", {"Complémentaire (180°)", "Complémentaire divisée (150°)",
                 "Complémentaire divisée (210°)", "Triadique (120°)", "Triadique (240°)",
                 "Tétradique (90°)", "Tétradique (270°)"}),
         intP("amount", "Intensité", 0, 100, 100, " %")},
        complementary});
    list.push_back({"photoAdjustments", "Réglages photo", Menu::Photo, Id::PhotoAdjustments,
        {intP("exposure", "Exposition", -300, 300, 0, "", 2), intP("contrast", "Contraste", -100, 100, 0),
         intP("highlights", "Hautes lumières", -100, 100, 0), intP("shadows", "Basses lumières", -100, 100, 0),
         intP("clarity", "Contraste local", -100, 100, 0), intP("temperature", "Température", -100, 100, 0),
         intP("tint", "Teinte vert / magenta", -100, 100, 0), intP("vibrance", "Vibrance", -100, 100, 0),
         intP("saturation", "Saturation", -100, 100, 0), intP("sharpness", "Netteté", 0, 100, 0)},
        photoAdjustments});
}

} // namespace Pack
