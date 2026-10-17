#include "ui/plots/plot_widgets.h"

#include <QApplication>
#include <QAction>
#include <QCheckBox>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>

#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {
void check(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

void checkRange(QPair<float, float> actual, float minimum, float maximum, const char* message) {
  check(std::abs(actual.first - minimum) < 1.0e-4F &&
        std::abs(actual.second - maximum) < 1.0e-4F, message);
}

QVector<fmcw::PlotSeries> series(std::vector<float> values) {
  return {{"Trace", std::make_shared<const std::vector<float>>(std::move(values)), QColor(255, 0, 255)}};
}

bool chooseContextAction(QWidget& plot, const char* action_name) {
  bool chosen = false;
  QObject callbacks;
  QTimer watchdog;
  watchdog.setSingleShot(true);
  QObject::connect(&watchdog, &QTimer::timeout, &plot, [] {
    if (auto* popup = QApplication::activePopupWidget()) popup->close();
  });
  watchdog.start(1000);
  QTimer::singleShot(0, &callbacks, [&] {
    auto* menu = plot.findChild<QMenu*>("plotSettingsMenu");
    auto* action = menu ? menu->findChild<QAction*>(action_name) : nullptr;
    if (!action) {
      if (auto* popup = QApplication::activePopupWidget()) popup->close();
      return;
    }
    chosen = true;
    menu->setActiveAction(action);
    QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(menu, &enter);
  });
  const QPoint position(100, 80);
  QContextMenuEvent event(QContextMenuEvent::Mouse, position, plot.mapToGlobal(position));
  QApplication::sendEvent(&plot, &event);
  return chosen;
}

template <typename Plot>
bool settingsDialog(Plot& plot, bool context_menu,
                    const std::function<bool(QDialog&)>& edit) {
  bool edited = false;
  QObject callbacks;
  QTimer watchdog;
  watchdog.setSingleShot(true);
  QObject::connect(&watchdog, &QTimer::timeout, &plot, [] {
    if (auto* modal = QApplication::activeModalWidget()) modal->close();
    if (auto* popup = QApplication::activePopupWidget()) popup->close();
  });
  watchdog.start(1500);
  // The menu gets the first timer event; its Settings action opens the dialog next.
  const auto schedule_edit = [&] {
    QTimer::singleShot(0, &callbacks, [&] {
      auto* dialog = plot.template findChild<QDialog*>("plotSettingsDialog");
      if (!dialog) return;
      edited = edit(*dialog);
      if (dialog->isVisible()) dialog->reject();
    });
  };
  if (context_menu) {
    QTimer::singleShot(0, &callbacks, schedule_edit);
    if (!chooseContextAction(plot, "plotSettingsOpen")) return false;
  } else {
    auto* gear = plot.template findChild<QToolButton*>("plotSettingsButton");
    if (!gear) return false;
    schedule_edit();
    gear->click();
  }
  return edited;
}

QImage render(QWidget& widget, int scale) {
  widget.ensurePolished();
  QImage image(widget.width() * scale, widget.height() * scale, QImage::Format_ARGB32_Premultiplied);
  image.setDevicePixelRatio(scale);
  image.fill(Qt::transparent);
  widget.render(&image);
  check(!image.isNull(), "Plot rendering returned an empty image");
  return image;
}

bool tracePixel(const QImage& image, int x, int y) {
  const auto color = image.pixelColor(x, y);
  return color.red() > 180 && color.blue() > 180 && color.green() < 100;
}

int traceThickness(const QImage& image, int scale) {
  // The zero line is halfway through the drawable Y region, away from grid lines.
  const int x = 343 * scale;
  const int center_y = 174 * scale;
  int count = 0;
  for (int y = center_y - 10 * scale; y <= center_y + 10 * scale; ++y) {
    if (tracePixel(image, x, y)) ++count;
  }
  return count;
}

int tracePixelsInsidePlot(const QImage& image, int scale) {
  int count = 0;
  for (int y = 45 * scale; y < 303 * scale; ++y) {
    for (int x = 71 * scale; x < 615 * scale; ++x) {
      if (tracePixel(image, x, y)) ++count;
    }
  }
  return count;
}

int traceComponentsInsidePlot(const QImage& image, int scale) {
  const int left = 71 * scale, right = 615 * scale;
  const int top = 45 * scale, bottom = 303 * scale;
  const auto stride = image.width();
  std::vector<std::uint8_t> visited(static_cast<std::size_t>(image.width()) * image.height());
  std::vector<int> pending;
  int components = 0;
  for (int y = top; y < bottom; ++y) {
    for (int x = left; x < right; ++x) {
      const auto offset = y * stride + x;
      if (visited[offset] || !tracePixel(image, x, y)) continue;
      ++components;
      visited[offset] = 1;
      pending.push_back(offset);
      while (!pending.empty()) {
        const auto current = pending.back();
        pending.pop_back();
        const int current_x = current % stride, current_y = current / stride;
        for (int dy = -1; dy <= 1; ++dy) {
          for (int dx = -1; dx <= 1; ++dx) {
            const int neighbor_x = current_x + dx, neighbor_y = current_y + dy;
            if (neighbor_x < left || neighbor_x >= right || neighbor_y < top || neighbor_y >= bottom) continue;
            const auto neighbor = neighbor_y * stride + neighbor_x;
            if (!visited[neighbor] && tracePixel(image, neighbor_x, neighbor_y)) {
              visited[neighbor] = 1;
              pending.push_back(neighbor);
            }
          }
        }
      }
    }
  }
  return components;
}

void checkRanges() {
  fmcw::LinePlotWidget plot;
  plot.setSeries(series({1.0F, 3.0F}));
  check(plot.isAutoRange(), "Line plots must initially use automatic range");
  checkRange(plot.currentRange(), 0.84F, 3.16F, "Automatic range must be available before the first paint");
  plot.setAutoRange(false);
  plot.setSeries(series({-100.0F, 100.0F}));
  check(!plot.isAutoRange(), "Locking the current range must turn automatic range off");
  checkRange(plot.currentRange(), 0.84F, 3.16F, "New outliers must not rescale a locked plot");
  plot.setManualRange(-4.0F, 8.0F);
  plot.setSeries({});
  checkRange(plot.currentRange(), -4.0F, 8.0F, "An empty update must retain manual range");
  plot.clear();
  plot.resize(640, 360);
  render(plot, 1);
  checkRange(plot.currentRange(), -4.0F, 8.0F, "Painting a cleared plot must retain manual range");
  plot.setSeries(series({0.0F, 1.0F}));
  checkRange(plot.currentRange(), -4.0F, 8.0F, "New data after clear must retain manual range");
  const auto nan = std::numeric_limits<float>::quiet_NaN();
  plot.setManualRange(2.0F, 2.0F);
  plot.setManualRange(3.0F, -3.0F);
  plot.setManualRange(nan, 4.0F);
  plot.setManualRange(-4.0F, std::numeric_limits<float>::infinity());
  checkRange(plot.currentRange(), -4.0F, 8.0F, "Invalid manual ranges must leave the existing range intact");
  fmcw::LinePlotWidget independent;
  independent.setSeries(series({10.0F, 20.0F}));
  independent.setManualRange(5.0F, 25.0F);
  plot.setAutoRange(true);
  checkRange(plot.currentRange(), -0.08F, 1.08F, "Returning to automatic range must use the latest data");
  checkRange(independent.currentRange(), 5.0F, 25.0F, "Changing one plot must not alter another plot's range");
  independent.setAutoRange(true);
  independent.setSeries(series({std::numeric_limits<float>::max(), std::numeric_limits<float>::max()}));
  auto extreme = independent.currentRange();
  check(std::isfinite(extreme.first) && std::isfinite(extreme.second) && extreme.first < extreme.second,
        "Finite constant input must always produce a finite, distinct automatic range");

  fmcw::HeatmapWidget heatmap;
  heatmap.setData(2, 2, {3.0F, 900.0F, nan, 7.0F}, {1, 0, 1, 1}, 2, 0);
  check(heatmap.isAutoRange(), "Heatmaps must initially use automatic range");
  checkRange(heatmap.currentRange(), 3.0F, 7.0F, "Heatmap range before paint must exclude invalid and non-finite cells");
  heatmap.setAutoRange(false);
  heatmap.setData(2, 1, {-100.0F, 100.0F}, {1, 1}, 1, 1);
  checkRange(heatmap.currentRange(), 3.0F, 7.0F, "A locked heatmap must retain its previous depth scale");
  heatmap.setManualRange(1.0F, 9.0F);
  heatmap.setData(0, 0, {}, {}, 0, 2);
  heatmap.clear();
  render(heatmap, 1);
  checkRange(heatmap.currentRange(), 1.0F, 9.0F, "An empty or cleared heatmap must retain manual range");
  heatmap.setManualRange(nan, 2.0F);
  heatmap.setManualRange(9.0F, 1.0F);
  checkRange(heatmap.currentRange(), 1.0F, 9.0F, "Invalid heatmap ranges must be ignored");
  heatmap.setAutoRange(true);
  heatmap.setData(2, 1, {std::numeric_limits<float>::max(), std::numeric_limits<float>::max()}, {1, 1}, 1, 3);
  extreme = heatmap.currentRange();
  check(std::isfinite(extreme.first) && std::isfinite(extreme.second) && extreme.first < extreme.second,
        "A constant heatmap at the float limit must still have a valid range");
}

bool applyManualSettings(QDialog& dialog, double minimum, double maximum, double width = 0.0) {
  auto* automatic = dialog.findChild<QCheckBox*>("plotSettingsAutoRange");
  auto* lower = dialog.findChild<QDoubleSpinBox*>("plotSettingsMinimum");
  auto* upper = dialog.findChild<QDoubleSpinBox*>("plotSettingsMaximum");
  auto* thickness = dialog.findChild<QDoubleSpinBox*>("plotSettingsLineWidth");
  auto* buttons = dialog.findChild<QDialogButtonBox*>("plotSettingsButtons");
  if (!automatic || !lower || !upper || !buttons || (width > 0.0 && !thickness)) return false;
  automatic->setChecked(false);
  lower->setValue(minimum); upper->setValue(maximum);
  if (thickness) thickness->setValue(width);
  const bool valid = lower->isEnabled() && upper->isEnabled() && buttons->button(QDialogButtonBox::Ok)->isEnabled();
  if (valid) buttons->button(QDialogButtonBox::Ok)->click();
  return valid;
}

void checkPerPlotSettings() {
  fmcw::LinePlotWidget index, magnitude;
  index.setTitle("Peak Index vs A-scan");
  magnitude.setTitle("Peak Value vs A-scan");
  index.setSeries(series({250.0F, 750.0F}));
  magnitude.setSeries(series({-80.0F, -20.0F}));
  check(index.findChild<QToolButton*>("plotSettingsButton") &&
        magnitude.findChild<QToolButton*>("plotSettingsButton"), "Both Peak graphs must own a settings button");
  check(settingsDialog(index, false, [](QDialog& dialog) {
    return dialog.windowTitle().contains("Peak Index") && applyManualSettings(dialog, 100.0, 900.0, 4.0);
  }), "Peak Index gear must open its own settings dialog");
  checkRange(index.currentRange(), 100.0F, 900.0F, "Peak Index settings must update its own range");
  check(index.lineWidth() == 4.0 && magnitude.lineWidth() == 2.0 && magnitude.isAutoRange(),
        "Peak Index settings must not change Peak Value range or width");
  check(settingsDialog(magnitude, true, [](QDialog& dialog) {
    return dialog.windowTitle().contains("Peak Value") && applyManualSettings(dialog, -100.0, 0.0, 1.5);
  }), "Right-click Settings must target Peak Value rather than its sibling");
  checkRange(magnitude.currentRange(), -100.0F, 0.0F, "Peak Value must keep a separate manual range");
  check(index.lineWidth() == 4.0 && magnitude.lineWidth() == 1.5,
        "Each Peak graph must keep its own line width");

  check(settingsDialog(index, false, [&](QDialog& dialog) {
    auto* automatic = dialog.findChild<QCheckBox*>("plotSettingsAutoRange");
    auto* lower = dialog.findChild<QDoubleSpinBox*>("plotSettingsMinimum");
    auto* upper = dialog.findChild<QDoubleSpinBox*>("plotSettingsMaximum");
    auto* thickness = dialog.findChild<QDoubleSpinBox*>("plotSettingsLineWidth");
    auto* buttons = dialog.findChild<QDialogButtonBox*>("plotSettingsButtons");
    if (!automatic || !lower || !upper || !thickness || !buttons) return false;
    automatic->setChecked(false);
    lower->setValue(5.0); upper->setValue(1.0); thickness->setValue(2.5);
    auto* accept = buttons->button(QDialogButtonBox::Ok);
    if (accept->isEnabled()) accept->click();
    auto* validation = dialog.findChild<QLabel*>("plotSettingsValidation");
    const bool blocked = dialog.isVisible() &&
        (!accept->isEnabled() || (validation && !validation->text().isEmpty())) && index.lineWidth() == 4.0 &&
        index.currentRange() == QPair<float, float>(100.0F, 900.0F);
    buttons->button(QDialogButtonBox::Cancel)->click();
    return blocked;
  }), "Invalid settings must remain open and leave the graph unchanged");
  check(settingsDialog(magnitude, false, [&](QDialog& dialog) {
    auto* automatic = dialog.findChild<QCheckBox*>("plotSettingsAutoRange");
    auto* thickness = dialog.findChild<QDoubleSpinBox*>("plotSettingsLineWidth");
    auto* buttons = dialog.findChild<QDialogButtonBox*>("plotSettingsButtons");
    if (!automatic || !thickness || !buttons) return false;
    automatic->setChecked(true); thickness->setValue(5.0);
    const bool unchanged = !magnitude.isAutoRange() && magnitude.lineWidth() == 1.5;
    buttons->button(QDialogButtonBox::Cancel)->click();
    return unchanged;
  }), "Cancel must discard automatic range and width edits together");
  check(!magnitude.isAutoRange() && magnitude.lineWidth() == 1.5,
        "Cancelled settings must not leak into either graph");
  check(settingsDialog(index, true, [](QDialog& dialog) {
    auto* automatic = dialog.findChild<QCheckBox*>("plotSettingsAutoRange");
    auto* lower = dialog.findChild<QDoubleSpinBox*>("plotSettingsMinimum");
    auto* upper = dialog.findChild<QDoubleSpinBox*>("plotSettingsMaximum");
    auto* thickness = dialog.findChild<QDoubleSpinBox*>("plotSettingsLineWidth");
    auto* buttons = dialog.findChild<QDialogButtonBox*>("plotSettingsButtons");
    if (!automatic || !lower || !upper || !thickness || !buttons) return false;
    automatic->setChecked(true); thickness->setValue(3.0);
    const bool valid = !lower->isEnabled() && !upper->isEnabled() && buttons->button(QDialogButtonBox::Ok)->isEnabled();
    if (valid) buttons->button(QDialogButtonBox::Ok)->click();
    return valid;
  }), "Automatic range must be selectable through the context settings dialog");
  check(index.isAutoRange() && index.lineWidth() == 3.0 && !magnitude.isAutoRange(),
        "Auto settings must affect only their owning graph");
  check(chooseContextAction(index, "plotSettingsLockCurrent") && !index.isAutoRange(),
        "Context Lock current scale must freeze its owning plot");
  const auto locked = index.currentRange();
  index.setSeries(series({-10000.0F, 10000.0F}));
  magnitude.setSeries(series({-200.0F, 200.0F}));
  check(index.currentRange() == locked && magnitude.lineWidth() == 1.5,
        "New data must retain per-plot ranges and line widths");
  check(chooseContextAction(magnitude, "plotSettingsAuto") && magnitude.isAutoRange() && !index.isAutoRange(),
        "Context Auto scale must leave the other graph locked");

  fmcw::HeatmapWidget heatmap;
  heatmap.setData(2, 1, {3.0F, 7.0F}, {1, 1}, 1, 0);
  check(settingsDialog(heatmap, false, [](QDialog& dialog) {
    return !dialog.findChild<QDoubleSpinBox*>("plotSettingsLineWidth") && applyManualSettings(dialog, 2.0, 9.0);
  }), "Heatmap gear must expose only its depth-color settings");
  heatmap.setData(2, 1, {-100.0F, 100.0F}, {1, 1}, 1, 1);
  checkRange(heatmap.currentRange(), 2.0F, 9.0F, "Heatmap settings must survive new depth data");
  check(settingsDialog(heatmap, true, [](QDialog& dialog) {
    auto* automatic = dialog.findChild<QCheckBox*>("plotSettingsAutoRange");
    auto* lower = dialog.findChild<QDoubleSpinBox*>("plotSettingsMinimum");
    auto* upper = dialog.findChild<QDoubleSpinBox*>("plotSettingsMaximum");
    auto* buttons = dialog.findChild<QDialogButtonBox*>("plotSettingsButtons");
    if (!automatic || !lower || !upper || !buttons) return false;
    automatic->setChecked(false); lower->setValue(9.0); upper->setValue(2.0);
    auto* accept = buttons->button(QDialogButtonBox::Ok);
    if (accept->isEnabled()) accept->click();
    auto* validation = dialog.findChild<QLabel*>("plotSettingsValidation");
    const bool blocked = dialog.isVisible() &&
        (!accept->isEnabled() || (validation && !validation->text().isEmpty()));
    dialog.reject();
    return blocked;
  }), "Heatmap context settings must reject an inverted range without applying it");
  checkRange(heatmap.currentRange(), 2.0F, 9.0F, "Cancelling heatmap settings must preserve its range");
  check(chooseContextAction(heatmap, "plotSettingsAuto") && heatmap.isAutoRange() && !index.isAutoRange(),
        "Heatmap context Auto scale must be independent of the line graphs");
}

void checkRendering() {
  fmcw::LinePlotWidget plot;
  plot.resize(640, 360);
  plot.setManualRange(-1.0F, 1.0F);
  check(plot.lineWidth() == 2.0, "The default trace must be two logical pixels wide");
  plot.setLineWidth(std::numeric_limits<double>::quiet_NaN());
  check(plot.lineWidth() == 2.0, "Non-finite line widths must be ignored");
  plot.setLineWidth(0.0);
  check(plot.lineWidth() == 1.0, "Line width must not fall below one logical pixel");
  plot.setLineWidth(10.0);
  check(plot.lineWidth() == 5.0, "Line width must not exceed five logical pixels");
  for (const int scale : {1, 2}) {
    for (const std::size_t count : {2U, 4096U}) {
      plot.setSeries(series(std::vector<float>(count, 0.0F)));
      int previous_thickness = 0;
      for (const double width : {1.0, 2.0, 4.0}) {
        plot.setLineWidth(width);
        const auto image = render(plot, scale);
        const auto thickness = traceThickness(image, scale);
        check(thickness >= static_cast<int>(width * scale) - 1 && thickness > previous_thickness,
              "Sparse and dense constant traces must remain visible and scale with logical width and DPI");
        check(thickness <= static_cast<int>(width * scale) + 2, "A trace rendered much wider than its selected width");
        previous_thickness = thickness;
      }
    }
    const auto nan = std::numeric_limits<float>::quiet_NaN();
    plot.setLineWidth(4.0);
    plot.setSeries(series({0.0F, 0.0F, nan, 0.0F, 0.0F}));
    check(traceThickness(render(plot, scale), scale) == 0, "A thick sparse trace must not join across a NaN gap");
    auto dense_gap = std::vector<float>(4096, 0.0F);
    std::fill(dense_gap.begin() + 1024, dense_gap.begin() + 3072, nan);
    plot.setSeries(series(std::move(dense_gap)));
    check(traceThickness(render(plot, scale), scale) == 0, "Dense invalid buckets must remain gaps");
    plot.setManualRange(0.0F, 1.0e-6F);
    plot.setSeries(series({100.0F, 100.0F}));
    check(tracePixelsInsidePlot(render(plot, scale), scale) == 0,
          "Out-of-range samples must stay offscreen when a very tight manual range is selected");
    plot.setSeries(series({-100.0F, 100.0F}));
    check(tracePixelsInsidePlot(render(plot, scale), scale) > 100 * scale,
          "Opposite offscreen samples must cross the plot instead of overflowing integer coordinates");
    std::vector<float> dense_outliers(4096);
    for (std::size_t index = 0; index < dense_outliers.size(); ++index)
      dense_outliers[index] = index % 2 == 0 ? -100.0F : 100.0F;
    plot.setSeries(series(std::move(dense_outliers)));
    check(tracePixelsInsidePlot(render(plot, scale), scale) > 100 * scale,
          "Dense min/max envelopes must survive tight manual ranges without coordinate overflow");
    plot.setManualRange(-1.0F, 1.0F);
  }
}

void checkDenseContinuity() {
  fmcw::LinePlotWidget plot;
  plot.resize(640, 360);
  plot.setManualRange(-1.0F, 1.0F);
  constexpr std::size_t count = 4096;
  std::vector<float> sine(count), ramp(count);
  for (std::size_t index = 0; index < count; ++index) {
    sine[index] = static_cast<float>(0.8 * std::sin(6.283185307179586 * 32.0 * index / (count - 1)));
    ramp[index] = -0.8F + 1.6F * static_cast<float>(index % 64U) / 63.0F;
  }
  for (const int scale : {1, 2}) {
    for (const double width : {1.0, 2.0}) {
      plot.setLineWidth(width);
      for (const auto* values : {&sine, &ramp}) {
        plot.setSeries(series(*values));
        const auto components = traceComponentsInsidePlot(render(plot, scale), scale);
        check(components == 1, "A continuous dense steep signal must render as one connected trace, without bucket gaps");
      }
      // The middle sample is exactly a pixel-bucket boundary. Either adjacent
      // sample being NaN must prevent an invented segment between the levels.
      for (const std::size_t invalid : {2047U, 2048U}) {
        std::vector<float> gap(count, 0.75F);
        std::fill(gap.begin(), gap.begin() + 2048, -0.75F);
        gap[invalid] = std::numeric_limits<float>::quiet_NaN();
        plot.setSeries(series(std::move(gap)));
        check(traceThickness(render(plot, scale), scale) == 0,
              "A NaN on either side of a bucket boundary must prevent a connecting segment");
      }
    }
  }
}
}  // namespace

int main(int argc, char** argv) {
#ifndef _WIN32
  if (qEnvironmentVariableIsEmpty("DISPLAY") && qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY") &&
      qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "offscreen");
#endif
  QApplication app(argc, argv);
  try {
    checkRanges();
    checkPerPlotSettings();
    checkRendering();
    checkDenseContinuity();
    std::cout << "Plot range locking, manual ranges, logical widths, DPI and NaN rendering passed\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
