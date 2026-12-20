// Minimal headless smoke test for the Phantom style. Fails on:
// - crash when a style entry point is called with widget == nullptr
//   (QStyle allows a null widget; see the PE_IndicatorToolBarSeparator fix)
// - style entry points that leave the QPainter state modified
//   (pen, brush, render hints; see the CC_ScrollBar thumb fix)
// - any regression that breaks painting of basic widgets
#include <QApplication>
#include <QFontMetrics>
#include <QImage>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>
#include <QSlider>
#include <QStyleFactory>
#include <QStyleOptionButton>
#include <QStyleOptionGroupBox>
#include <QStyleOptionMenuItem>
#include <QStyleOptionProgressBar>
#include <QSpinBox>
#include <QStyleOptionSlider>
#include <QStyleOptionSpinBox>
#include <QTableWidget>
#include <cstdio>

#include "phantomcolor.h"
#include "phantomstyle.h"

static int failures = 0;

// Force an even thickness so the centered handle starts at y == -1 regardless
// of the fonts installed on the machine running the test.
class FixedThicknessPhantomStyle : public PhantomStyle {
 public:
  int pixelMetric(QStyle::PixelMetric metric, const QStyleOption* option,
                  const QWidget* widget) const override {
    if (metric == QStyle::PM_SliderThickness)
      return 16;
    return PhantomStyle::pixelMetric(metric, option, widget);
  }
};

static void require(bool ok, const char* what) {
  if (!ok) {
    fprintf(stderr, "FAIL: %s\n", what);
    ++failures;
  }
}

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  app.setStyle(new PhantomStyle);
  require(QApplication::style()->inherits("PhantomStyle"), "style instantiated");

  {
    QTableWidget table(8, 3);
    for (int r = 0; r < 8; ++r)
      for (int c = 0; c < 3; ++c)
        table.setItem(r, c, new QTableWidgetItem(QString("%1,%2").arg(r).arg(c)));
    table.resize(400, 300);
    QImage img = table.grab().toImage();
    require(!img.isNull() && img.size() == QSize(400, 300), "table rendered");

    QPushButton button("OK");
    button.resize(120, 32);
    img = button.grab().toImage();
    require(!img.isNull(), "button rendered");
  }

  {
    QImage img(220, 240, QImage::Format_ARGB32_Premultiplied);
    img.fill(0xffffffff);
    QPainter p(&img);
    QStyle* style = app.style();

    QStyleOption opt;
    opt.rect = QRect(0, 0, 200, 30);
    opt.state = QStyle::State_Enabled;
    for (int pe = QStyle::PE_Frame; pe <= QStyle::PE_IndicatorTabTear; ++pe)
      style->drawPrimitive((QStyle::PrimitiveElement)pe, &opt, &p, nullptr);

    QStyleOptionButton bopt;
    bopt.rect = opt.rect;
    bopt.state = opt.state;
    bopt.text = "OK";
    style->drawControl(QStyle::CE_PushButton, &bopt, &p, nullptr);
    style->drawControl(QStyle::CE_CheckBox, &bopt, &p, nullptr);
    style->drawControl(QStyle::CE_RadioButton, &bopt, &p, nullptr);

    QStyleOptionSlider sopt;
    sopt.rect = QRect(0, 0, 20, 200);
    sopt.state = QStyle::State_Enabled | QStyle::State_MouseOver;
    sopt.minimum = 0;
    sopt.maximum = 100;
    sopt.sliderPosition = 40;
    sopt.sliderValue = 40;
    sopt.orientation = Qt::Vertical;
    sopt.subControls = QStyle::SC_All;
    style->drawComplexControl(QStyle::CC_ScrollBar, &sopt, &p, nullptr);
    p.end();
  }

  {
    QImage img(220, 240, QImage::Format_ARGB32_Premultiplied);
    img.fill(0xffffffff);
    QPainter p(&img);
    QStyleOptionSlider sopt;
    sopt.rect = QRect(0, 0, 20, 200);
    sopt.state = QStyle::State_Enabled | QStyle::State_MouseOver;
    sopt.minimum = 0;
    sopt.maximum = 100;
    sopt.sliderPosition = 40;
    sopt.sliderValue = 40;
    sopt.orientation = Qt::Vertical;
    sopt.subControls = QStyle::SC_All;
    const int beforeHints = (int)p.renderHints();
    const int beforePen = (int)p.pen().style();
    const int beforeBrush = (int)p.brush().style();
    app.style()->drawComplexControl(QStyle::CC_ScrollBar, &sopt, &p, nullptr);
    require((int)p.renderHints() == beforeHints &&
                (int)p.pen().style() == beforePen &&
                (int)p.brush().style() == beforeBrush,
            "CC_ScrollBar leaves painter state unchanged");
    p.end();
  }

  {
    // Regression test: the centered handle used to start at -1 for even
    // thicknesses, so its 1 px leading outline was clipped away.
    FixedThicknessPhantomStyle style;
    for (int vertical = 0; vertical < 2; ++vertical) {
      for (int dim : {15, 16}) {
        QStyleOptionSlider sopt;
        sopt.state = QStyle::State_Enabled;
        sopt.rect = vertical ? QRect(0, 0, dim, 120) : QRect(0, 0, 120, dim);
        sopt.minimum = 0;
        sopt.maximum = 100;
        sopt.sliderPosition = 40;
        sopt.sliderValue = 40;
        sopt.orientation = vertical ? Qt::Vertical : Qt::Horizontal;
        sopt.subControls = QStyle::SC_All;
        const QRect handle = style.subControlRect(
            QStyle::CC_Slider, &sopt, QStyle::SC_SliderHandle, nullptr);
        require(handle.top() >= 0 && handle.left() >= 0,
                "slider handle outline is not clipped");
      }
    }
  }

  {
    // With an odd widget height the up button is 1 px shorter than the down
    // button; the lower chevron used to end up 1 px off the symmetry axis.
    QSpinBox spin;
    spin.setRange(0, 100);
    spin.setValue(42);
    spin.resize(spin.sizeHint().width(), 21);
    const QImage img = spin.grab().toImage();
    QStyleOptionSpinBox opt;
    opt.initFrom(&spin);
    opt.frame = true;
    opt.buttonSymbols = QAbstractSpinBox::UpDownArrows;
    opt.stepEnabled = QAbstractSpinBox::StepUpEnabled |
                      QAbstractSpinBox::StepDownEnabled;
    opt.activeSubControls = QStyle::SC_None;
    const QRect up = app.style()->subControlRect(QStyle::CC_SpinBox, &opt,
                                                 QStyle::SC_SpinBoxUp, &spin);
    const QRect down = app.style()->subControlRect(QStyle::CC_SpinBox, &opt,
                                                   QStyle::SC_SpinBoxDown, &spin);
    auto arrowCenterY = [&](const QRect& r) {
      int min = 100000, max = -1;
      for (int y = r.top(); y <= r.bottom(); ++y) {
        for (int x = r.left(); x <= r.right(); ++x) {
          if (qGray(img.pixel(x, y)) < 200) {
            min = qMin(min, y);
            max = qMax(max, y);
          }
        }
      }
      return (min + max) / 2.0;
    };
    // Search only the arrow rects, not the button borders.
    const int downInset = 2 + (spin.height() & 1);
    const QRect upArrow = up.adjusted(4, 3, -5, -2);
    const QRect downArrow = down.adjusted(4, downInset, -5, -3);
    const double center = (spin.height() - 1) / 2.0;
    const double delta =
        (arrowCenterY(upArrow) - center) - (center - arrowCenterY(downArrow));
    require(qAbs(delta) <= 0.3, "spinbox chevrons symmetric at odd height");
  }

  {
    // A dark palette is allowed to have a light Highlight color (it is used
    // for selection). Hover must not turn that into a glaring white outline.
    QPalette dark;
    dark.setColor(QPalette::Window, QColor(60, 61, 64));
    dark.setColor(QPalette::Button, QColor(74, 75, 80));
    dark.setColor(QPalette::Base, QColor(46, 47, 49));
    dark.setColor(QPalette::Highlight, QColor(0xbfc7d5));
    auto outlineLum = [&](bool hover) {
      QImage img(80, 30, QImage::Format_ARGB32);
      img.fill(dark.color(QPalette::Window));
      QPainter p(&img);
      QStyleOptionButton opt;
      opt.rect = QRect(2, 2, 60, 22);
      opt.state = QStyle::State_Enabled |
                  (hover ? QStyle::State_MouseOver : QStyle::State_None);
      opt.palette = dark;
      app.style()->drawPrimitive(QStyle::PE_PanelButtonCommand, &opt, &p,
                                 nullptr);
      p.end();
      return qGray(img.pixel(opt.rect.center().x(), opt.rect.top()));
    };
    require(qAbs(outlineLum(true) - outlineLum(false)) <= 20,
            "dark hover outline stays subtle");
  }

  {
    // A dark palette built from QPalette() keeps Qt's light-gray Midlight.
    // Table grid lines (S_base_divider) must be derived from the dark Base.
    QPalette dark;
    dark.setColor(QPalette::Window, QColor(60, 61, 64));
    dark.setColor(QPalette::Button, QColor(74, 75, 80));
    dark.setColor(QPalette::Base, QColor(46, 47, 49));
    dark.setColor(QPalette::WindowText, QColor(208, 209, 212));
    QStyleOption opt;
    opt.palette = dark;
    const QColor grid(
        app.style()->styleHint(QStyle::SH_Table_GridLineColor, &opt));
    require(qGray(grid.rgb()) < 120, "dark grid divider derived from Base");
  }

  {
    // Palette roles read by the swatch must invalidate the cache too.
    QPalette a;
    a.setColor(QPalette::Disabled, QPalette::WindowText, QColor(255, 0, 0));
    QPalette b = a;
    b.setColor(QPalette::Disabled, QPalette::WindowText, QColor(0, 255, 0));
    auto drawCheckMark = [&](const QPalette& pal) {
      QImage img(24, 24, QImage::Format_ARGB32);
      img.fill(Qt::white);
      QPainter p(&img);
      QStyleOption opt;
      opt.rect = QRect(2, 2, 20, 20);
      opt.state = QStyle::State_None;
      opt.palette = pal;
      app.style()->drawPrimitive(QStyle::PE_IndicatorMenuCheckMark, &opt, &p,
                                 nullptr);
      p.end();
      return img;
    };
    require(drawCheckMark(a) != drawCheckMark(b),
            "palette hash covers disabled-group colors");
    QPalette translucent = a;
    translucent.setColor(QPalette::Disabled, QPalette::WindowText,
                         QColor(255, 0, 0, 64));
    require(drawCheckMark(a) != drawCheckMark(translucent),
            "palette hash includes alpha");
  }

  {
    // Slider and scrollbar metrics must follow the widget's own font.
    QSlider slider;
    const int baseThick = app.style()->pixelMetric(
        QStyle::PM_SliderThickness, nullptr, &slider);
    QFont big = slider.font();
    big.setPointSize(big.pointSize() + 12);
    slider.setFont(big);
    const int thick = app.style()->pixelMetric(QStyle::PM_SliderThickness,
                                               nullptr, &slider);
    require(thick > baseThick, "slider thickness follows the widget font");

    QScrollBar scrollBar(Qt::Vertical);
    const int baseExtent = app.style()->pixelMetric(
        QStyle::PM_ScrollBarExtent, nullptr, &scrollBar);
    QFont bigBar = scrollBar.font();
    bigBar.setPointSize(bigBar.pointSize() + 12);
    scrollBar.setFont(bigBar);
    const int extent = app.style()->pixelMetric(
        QStyle::PM_ScrollBarExtent, nullptr, &scrollBar);
    require(extent > baseExtent, "scrollbar extent follows the widget font");
  }

  {
    // activeSubControls is a flag set: extra bits must not hide the pressed
    // fill of a spinbox arrow button.
    auto renderSpin = [&](QStyle::SubControls active) {
      QImage img(120, 40, QImage::Format_ARGB32);
      img.fill(Qt::white);
      QPainter p(&img);
      QStyleOptionSpinBox opt;
      opt.rect = QRect(2, 2, 80, 30);
      opt.state = QStyle::State_Enabled | QStyle::State_Sunken;
      opt.frame = true;
      opt.buttonSymbols = QAbstractSpinBox::UpDownArrows;
      opt.stepEnabled = QAbstractSpinBox::StepUpEnabled |
                        QAbstractSpinBox::StepDownEnabled;
      opt.activeSubControls = active;
      opt.subControls = QStyle::SC_All;
      opt.palette = app.palette();
      opt.fontMetrics = QFontMetrics(app.font());
      app.style()->drawComplexControl(QStyle::CC_SpinBox, &opt, &p, nullptr);
      p.end();
      return img;
    };
    const QImage one = renderSpin(QStyle::SC_SpinBoxUp);
    const QImage extra =
        renderSpin(QStyle::SC_SpinBoxUp | QStyle::SC_SpinBoxFrame);
    require(one == extra, "spinbox pressed fill ignores extra active bits");
  }

  {
    // Exclusive (radio) menu item: the dot must sit at the center of the
    // check rect, not at rw / dim from its top-left corner.
    QFont big = app.font();
    big.setPointSize(big.pointSize() + 20);
    const QFontMetrics fm(big);
    QStyleOptionMenuItem mopt;
    mopt.rect = QRect(0, 0, 420, fm.height() * 2);
    mopt.state = QStyle::State_Enabled;
    mopt.menuItemType = QStyleOptionMenuItem::Normal;
    mopt.checkType = QStyleOptionMenuItem::Exclusive;
    mopt.checked = true;
    mopt.text = QStringLiteral("Item");
    QPalette menuPal;
    menuPal.setColor(QPalette::Window, QColor(255, 255, 255));
    menuPal.setColor(QPalette::Button, QColor(255, 255, 255));
    menuPal.setColor(QPalette::ButtonText, QColor(0, 0, 0));
    menuPal.setColor(QPalette::WindowText, QColor(0, 0, 0));
    menuPal.setColor(QPalette::Text, QColor(0, 0, 0));
    menuPal.setColor(QPalette::HighlightedText, QColor(255, 255, 255));
    mopt.palette = menuPal;
    mopt.fontMetrics = fm;
    mopt.font = big;
    QImage img(mopt.rect.size(), QImage::Format_ARGB32);
    img.fill(menuPal.color(QPalette::Window));
    QPainter p(&img);
    app.style()->drawControl(QStyle::CE_MenuItem, &mopt, &p, nullptr);
    p.end();
    int minX = 100000, maxX = -1, minY = 100000, maxY = -1;
    for (int y = mopt.rect.top(); y <= mopt.rect.bottom(); ++y) {
      for (int x = mopt.rect.left(); x < 60; ++x) {
        if (qGray(img.pixel(x, y)) < 128) {
          minX = qMin(minX, x);
          maxX = qMax(maxX, x);
          minY = qMin(minY, y);
          maxY = qMax(maxY, y);
        }
      }
    }
    const int fh = fm.height();
    const int frame = 1;
    const int leftMargin = fh / 4;
    const int topMargin = fh / 4;
    const int checkVMargin = (int)(fh * 0.2);
    const int checkWidth = fh - 2 * checkVMargin;
    const int checkRightSpace = 2 * (fh / 3 - fh / 4);
    const double expectedX = mopt.rect.left() + frame + leftMargin +
                             checkRightSpace + checkWidth / 2.0;
    const double expectedY = mopt.rect.top() + frame + topMargin + fh / 2.0;
    const double dotX = (minX + maxX) / 2.0;
    const double dotY = (minY + maxY) / 2.0;
    require(maxX >= minX && qAbs(dotX - expectedX) <= 1.5 &&
                qAbs(dotY - expectedY) <= 1.5,
            "exclusive menu dot is centered in its check rect");
  }

  {
    // The groove thickness must be exactly half of PM_SliderThickness (the
    // metric is already DPI-scaled; it must not be scaled twice).
    FixedThicknessPhantomStyle style;
    QStyleOptionSlider sopt;
    sopt.state = QStyle::State_Enabled;
    sopt.rect = QRect(0, 0, 120, 16);
    sopt.minimum = 0;
    sopt.maximum = 100;
    sopt.sliderPosition = 40;
    sopt.sliderValue = 40;
    sopt.orientation = Qt::Horizontal;
    sopt.subControls = QStyle::SC_All;
    const QRect groove = style.subControlRect(
        QStyle::CC_Slider, &sopt, QStyle::SC_SliderGroove, nullptr);
    require(groove.height() == 16 / 2,
            "slider groove thickness is half the slider thickness");
  }

  {
    // Color math invariants.
    require(Phantom::normalizeHue(-1.0) == 359.0,
            "normalizeHue wraps negative angles");
    require(Phantom::normalizeHue(360.0) == 0.0,
            "normalizeHue wraps 360 to 0");
    require(!qIsNaN(Phantom::normalizeHue(qQNaN())),
            "normalizeHue maps NaN to a finite hue");
    require(Phantom::saturate(qQNaN()) == 0.0, "saturate maps NaN to 0");
    const Phantom::Hsl clamps(-45.0, 2.0, -1.0);
    require(clamps.h >= 0.0 && clamps.h < 360.0 && clamps.s == 1.0 &&
                clamps.l == 0.0,
            "Hsl constructor clamps and wraps its inputs");
    auto near = [](const QColor& a, const QColor& b, int tol) {
      return qAbs(a.red() - b.red()) <= tol &&
             qAbs(a.green() - b.green()) <= tol &&
             qAbs(a.blue() - b.blue()) <= tol;
    };
    require(near(Phantom::Hsl(0.0, 0.0, 0.0).toQColor(), QColor(0, 0, 0), 1),
            "Hsl black round-trip");
    require(near(Phantom::Hsl(0.0, 0.0, 1.0).toQColor(),
                 QColor(255, 255, 255), 1),
            "Hsl white round-trip");
    const QColor red(200, 40, 40);
    require(near(Phantom::Hsl::ofQColor(red).toQColor(), red, 2),
            "Hsl/QColor round-trip");
  }

  {
    // Group box top margin must use the font-derived indicator height, not
    // the 14 px fallback of pixelMetric called without option/widget.
    QFont f = app.font();
    f.setPixelSize(8);
    const int fh = QFontMetrics(f).height();
    QStyleOptionGroupBox gopt;
    gopt.rect = QRect(0, 0, 200, 100);
    gopt.fontMetrics = QFontMetrics(f);
    gopt.subControls = QStyle::SC_GroupBoxFrame | QStyle::SC_GroupBoxLabel;
    gopt.text = QStringLiteral("Group");
    gopt.palette = app.palette();
    const QRect frame = app.style()->subControlRect(
        QStyle::CC_GroupBox, &gopt, QStyle::SC_GroupBoxFrame, nullptr);
    require(frame.top() == gopt.rect.top() + fh / 2,
            "group box top margin follows the font");
  }

  {
    // Dock widget frame must use derived swatch colors, not palette.light().
    QPalette dark;
    dark.setColor(QPalette::Window, QColor(60, 61, 64));
    dark.setColor(QPalette::Button, QColor(74, 75, 80));
    dark.setColor(QPalette::Base, QColor(46, 47, 49));
    dark.setColor(QPalette::WindowText, QColor(208, 209, 212));
    QImage img(40, 30, QImage::Format_ARGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    QStyleOption opt;
    opt.rect = QRect(0, 0, 40, 30);
    opt.state = QStyle::State_Enabled;
    opt.palette = dark;
    app.style()->drawPrimitive(QStyle::PE_FrameDockWidget, &opt, &p, nullptr);
    p.end();
    require(qGray(img.pixel(1, 15)) < 140,
            "dock frame highlight is derived from the palette");
  }

  {
    // Progress bar fill must follow progress and invertedAppearance.
    auto renderBar = [&](int progress, bool inverted) {
      QImage img(120, 30, QImage::Format_ARGB32);
      img.fill(Qt::white);
      QPainter p(&img);
      QStyleOptionProgressBar bar;
      bar.rect = QRect(2, 2, 100, 16);
      bar.state = QStyle::State_Enabled | QStyle::State_Horizontal;
      bar.minimum = 0;
      bar.maximum = 100;
      bar.progress = progress;
      bar.invertedAppearance = inverted;
      bar.palette = app.palette();
      bar.fontMetrics = QFontMetrics(app.font());
      app.style()->drawControl(QStyle::CE_ProgressBarGroove, &bar, &p, nullptr);
      app.style()->drawControl(QStyle::CE_ProgressBarContents, &bar, &p,
                               nullptr);
      p.end();
      return img;
    };
    const QColor base = app.palette().color(QPalette::Base);
    auto filledAt = [base](const QImage& img, int x) {
      const QColor c(img.pixel(x, 10));
      return qAbs(c.red() - base.red()) + qAbs(c.green() - base.green()) +
                 qAbs(c.blue() - base.blue()) >
             30;
    };
    const QImage normal = renderBar(50, false);
    const QImage invertedBar = renderBar(50, true);
    require(filledAt(normal, 12) && !filledAt(normal, 90) &&
                !filledAt(invertedBar, 12) && filledAt(invertedBar, 90),
            "progress bar fill respects progress and inversion");
  }

  if (failures) {
    fprintf(stderr, "smoketest: %d failure(s)\n", failures);
    return 1;
  }
  printf("smoketest: all checks passed\n");
  return 0;
}
