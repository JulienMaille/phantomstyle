#ifndef PHANTOMCOLOR_H
#define PHANTOMCOLOR_H

#include <QtCore/qnumeric.h>
#include <QtGui/qcolor.h>
#include <cmath>

namespace Phantom {
struct Rgb;
struct Hsl;

// A color presumed to be in linear space, represented as RGB. Values are in
// the range 0.0 - 1.0. Conversions to and from QColor will assume the QColor
// is in sRGB space, and sRGB conversion will be performed.
struct Rgb {
  qreal r = 0.0, g = 0.0, b = 0.0; // value-init: no indeterminate members
  Rgb() = default;
  Rgb(qreal r, qreal g, qreal b) : r(r), g(g), b(b) {}

  inline Hsl toHsl() const;
  inline QColor toQColor() const;
  static inline Rgb ofHsl(const Hsl&);
  static inline Rgb ofQColor(const QColor&);

  static Rgb lerp(const Rgb& x, const Rgb& y, qreal a);
};

// A color represented as pseudo-CIE hue, saturation, and lightness. Hue is in
// the range 0.0 - 360.0 (degrees). Lightness and saturation are in the range
// 0.0 - 1.0. Using this and making adjustments to the L value will produce
// more consistent and predictable results than QColor's .darker()/.lighter().
// Note that this is not strictly CIE -- some of the colorspace is distorted so
// that it can represented as a continuous coordinate space. Therefore not all
// adjustments to the parameters will produce perfectly linear results with
// regards to saturation and lightness. But it's still useful, and better than
// QColor's .darker()/.lighter(). Additionally, the L value is more useful for
// performing comparisons between two colors to measure relative and absolute
// brightness.
//
// See the documentation for the hsluv library for more information. (Note that
// for consistency we treat the S and L values in the range 0.0 - 1.0 instead
// of 0.0 - 100.0 like hsluv-c on its own does.)
struct Hsl {
  qreal h = 0.0, s = 0.0, l = 0.0; // value-init; Hsl() clamps/wraps below
  Hsl() = default;
  Hsl(qreal h, qreal s, qreal l);

  inline Rgb toRgb() const;
  inline QColor toQColor() const;
  static inline Hsl ofRgb(const Rgb&);
  static inline Hsl ofQColor(const QColor&);
};
Rgb rgb_of_qcolor(const QColor& color);
QColor qcolor_of_rgb(qreal r, qreal g, qreal b);
Hsl hsl_of_rgb(qreal r, qreal g, qreal b);
Rgb rgb_of_hsl(qreal h, qreal s, qreal l);
// Wrap hue to [0, 360); never saturate() a hue (destroys wraparound).
// NaN maps to 0.0, like saturate() below.
inline qreal normalizeHue(qreal h) {
  if (qIsNaN(h))
    return 0.0;
  qreal w = std::fmod(h, 360.0);
  if (w < 0.0)
    w += 360.0;
  return w + 0.0; // normalize a possible -0.0
}
// Clip to 0.0 - 1.0; NaN maps to 0.0 (else it passes through unchanged).
inline qreal saturate(qreal x) {
  if (qIsNaN(x))
    return 0.0;
  if (x < 0.0)
    return 0.0;
  if (x > 1.0)
    return 1.0;
  return x;
}
inline qreal lerp(qreal x, qreal y, qreal a) { return (1.0 - a) * x + a * y; }
// NOTE: Rgb/Hsl carry no alpha; transparent QColors become opaque.
// Linearly interpolate two QColors after trasnforming them to linear color
// space, treating the QColor values as if they were in sRGB space. The
// returned QColor is converted back to sRGB space.
QColor lerpQColor(const QColor& x, const QColor& y, qreal a);

Hsl Rgb::toHsl() const { return hsl_of_rgb(r, g, b); }
QColor Rgb::toQColor() const { return qcolor_of_rgb(r, g, b); }
Rgb Rgb::ofHsl(const Hsl& hsl) { return rgb_of_hsl(hsl.h, hsl.s, hsl.l); }
Rgb Rgb::ofQColor(const QColor& color) { return rgb_of_qcolor(color); }
Rgb Hsl::toRgb() const { return rgb_of_hsl(h, s, l); }
QColor Hsl::toQColor() const {
  Rgb rgb = rgb_of_hsl(h, s, l);
  return qcolor_of_rgb(rgb.r, rgb.g, rgb.b);
}
Hsl Hsl::ofRgb(const Rgb& rgb) { return hsl_of_rgb(rgb.r, rgb.g, rgb.b); }
Hsl Hsl::ofQColor(const QColor& color) {
  Rgb rgb = rgb_of_qcolor(color);
  return hsl_of_rgb(rgb.r, rgb.g, rgb.b);
}
} // namespace Phantom
#endif
