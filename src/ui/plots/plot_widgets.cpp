#include "ui/plots/plot_widgets.h"

#include <QImage>
#include <QAction>
#include <QActionGroup>
#include <QCheckBox>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QDoubleValidator>
#include <QFormLayout>
#include <QFontMetrics>
#include <QIcon>
#include <QLabel>
#include <QLinearGradient>
#include <QLine>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QPalette>
#include <QPoint>
#include <QPixmap>
#include <QPushButton>
#include <QResizeEvent>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <limits>
#include <functional>

namespace fmcw {
namespace {

constexpr int kLeft = 68;
constexpr int kTop = 42;
constexpr int kRight = 22;
constexpr int kBottom = 54;

QRectF plotRect(const QWidget& widget) {
  return QRectF(kLeft, kTop, std::max(1, widget.width() - kLeft - kRight),
                std::max(1, widget.height() - kTop - kBottom));
}

void drawFrame(QPainter& painter, const QWidget& widget, const QString& title,
               const QString& x_label, const QString& y_label, int header_reserved_width = 0) {
  const auto area = plotRect(widget);
  const auto palette = widget.palette();
  painter.fillRect(widget.rect(), palette.color(QPalette::Base));
  painter.setRenderHint(QPainter::Antialiasing);
  auto grid_color = palette.color(QPalette::Mid);
  grid_color.setAlpha(150);
  painter.setPen(grid_color);
  for (int index = 0; index <= 5; ++index) {
    const auto x = area.left() + area.width() * index / 5.0;
    const auto y = area.top() + area.height() * index / 5.0;
    painter.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()));
    painter.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
  }
  painter.setPen(QPen(palette.color(QPalette::Midlight), 1.0));
  painter.drawRect(area);

  QFont title_font = painter.font();
  title_font.setPointSize(10);
  title_font.setBold(true);
  painter.setFont(title_font);
  painter.setPen(palette.color(QPalette::Text));
  const auto title_width = std::max(0, static_cast<int>(area.width()) - header_reserved_width);
  painter.drawText(QRectF(kLeft, 10, title_width, 24), Qt::AlignLeft | Qt::AlignVCenter,
                   painter.fontMetrics().elidedText(title, Qt::ElideRight, title_width));

  QFont axis_font = painter.font();
  axis_font.setPointSize(8);
  axis_font.setBold(false);
  painter.setFont(axis_font);
  painter.setPen(palette.color(QPalette::PlaceholderText));
  painter.drawText(QRectF(area.left(), area.bottom() + 31, area.width(), 18),
                   Qt::AlignCenter, x_label);
  painter.save();
  painter.translate(16, area.center().y());
  painter.rotate(-90.0);
  painter.drawText(QRectF(-area.height() / 2.0, -10, area.height(), 20), Qt::AlignCenter, y_label);
  painter.restore();
}

QString axisValue(double value, bool integer) {
  if (integer) {
    return QString::number(static_cast<qlonglong>(std::llround(value)));
  }
  const auto magnitude = std::abs(value);
  if (magnitude >= 10000.0 || (magnitude > 0.0 && magnitude < 0.001)) {
    return QString::number(value, 'e', 2);
  }
  return QString::number(value, 'g', 4);
}

double percentile(std::vector<double> values, double quantile) {
  if (values.empty()) {
    return 0.0;
  }
  std::sort(values.begin(), values.end());
  const auto rank = static_cast<std::size_t>(std::ceil(
      std::clamp(quantile, 0.0, 1.0) * static_cast<double>(values.size())));
  return values[std::min(values.size() - 1U, rank == 0U ? 0U : rank - 1U)];
}

void drawAxisTicks(QPainter& painter, const QWidget& widget, double x_minimum, double x_maximum,
                   double y_minimum, double y_maximum, bool integer_x, bool integer_y = false) {
  const auto area = plotRect(widget);
  const auto color = widget.palette().color(QPalette::PlaceholderText);
  painter.save();
  painter.setClipping(false);
  painter.setPen(color);
  QFont tick_font = painter.font();
  tick_font.setPointSize(8);
  tick_font.setBold(false);
  painter.setFont(tick_font);

  constexpr int kTickCount = 5;
  for (int index = 0; index <= kTickCount; ++index) {
    const auto ratio = static_cast<double>(index) / kTickCount;
    const auto x = area.left() + area.width() * ratio;
    const auto x_value = x_minimum + (x_maximum - x_minimum) * ratio;
    painter.drawLine(QPointF(x, area.bottom()), QPointF(x, area.bottom() + 4));
    const QRectF label_rect(index == 0 ? area.left() :
                            index == kTickCount ? area.right() - 68.0 : x - 34.0,
                            area.bottom() + 5.0, 68.0, 17.0);
    const auto alignment = index == 0 ? Qt::AlignLeft :
                           index == kTickCount ? Qt::AlignRight : Qt::AlignHCenter;
    painter.drawText(label_rect, alignment | Qt::AlignTop, axisValue(x_value, integer_x));

    const auto y = area.bottom() - area.height() * ratio;
    const auto y_value = y_minimum + (y_maximum - y_minimum) * ratio;
    painter.drawLine(QPointF(area.left() - 4, y), QPointF(area.left(), y));
    painter.drawText(QRectF(2, y - 9.0, kLeft - 8.0, 18.0), Qt::AlignRight | Qt::AlignVCenter,
                     axisValue(y_value, integer_y));
  }
  painter.restore();
}

QColor heatColor(float value) {
  value = std::clamp(value, 0.0F, 1.0F);
  if (value < 0.25F) {
    return QColor::fromRgbF(0.06F, 0.12F + value * 1.8F, 0.30F + value * 2.0F);
  }
  if (value < 0.55F) {
    const auto t = (value - 0.25F) / 0.30F;
    return QColor::fromRgbF(0.05F, 0.57F + t * 0.25F, 0.62F - t * 0.35F);
  }
  if (value < 0.80F) {
    const auto t = (value - 0.55F) / 0.25F;
    return QColor::fromRgbF(0.05F + t * 0.90F, 0.82F - t * 0.14F, 0.27F - t * 0.15F);
  }
  const auto t = (value - 0.80F) / 0.20F;
  return QColor::fromRgbF(0.95F, 0.68F - t * 0.55F, 0.12F - t * 0.08F);
}

std::size_t displayedValueCount(const PlotSeries& series) {
  if (series.values == nullptr) {
    return 0U;
  }
  return series.display_count == 0U
      ? series.values->size()
      : std::min(series.display_count, series.values->size());
}

QIcon plotSettingsIcon(const QColor& color) {
  QIcon icon;
  for (const int scale : {1, 2}) {
    QPixmap pixmap(20 * scale, 20 * scale);
    pixmap.setDevicePixelRatio(scale);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(10, 10);
    QPainterPath gear;
    for (int index = 0; index < 32; ++index) {
      const auto angle = 6.283185307179586 * index / 32.0;
      const auto radius = index % 4 < 2 ? 8.0 : 6.0;
      const QPointF point(radius * std::cos(angle), radius * std::sin(angle));
      if (index == 0) gear.moveTo(point); else gear.lineTo(point);
    }
    gear.closeSubpath();
    gear.addEllipse(QPointF(0, 0), 3.0, 3.0);
    gear.setFillRule(Qt::OddEvenFill);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawPath(gear);
    painter.end();
    icon.addPixmap(pixmap);
  }
  return icon;
}

void positionSettingsButton(const QWidget& widget, QToolButton& button) {
  button.setGeometry(std::max(0, widget.width() - kRight - 28), 8, 26, 26);
  button.raise();
}

QToolButton* createSettingsButton(QWidget& widget, const QString& title) {
  auto* button = new QToolButton(&widget);
  button->setObjectName("plotSettingsButton");
  button->setAutoRaise(true);
  button->setIcon(plotSettingsIcon(widget.palette().color(QPalette::ButtonText)));
  button->setIconSize(QSize(18, 18));
  button->setAccessibleName(title + " settings");
  button->setToolTip(title + " settings");
  positionSettingsButton(widget, *button);
  return button;
}

class PlotRangeSpinBox final : public QDoubleSpinBox {
 public:
  explicit PlotRangeSpinBox(QWidget* parent) : QDoubleSpinBox(parent) {
    setDecimals(50);
    setRange(-1.0e100, 1.0e100);
  }
 protected:
  QString textFromValue(double value) const override { return locale().toString(value, 'g', 9); }
  double valueFromText(const QString& text) const override {
    bool valid = false;
    const auto parsed = locale().toDouble(text, &valid);
    return valid ? parsed : value();
  }
  QValidator::State validate(QString& text, int& position) const override {
    QDoubleValidator validator(minimum(), maximum(), decimals());
    validator.setLocale(locale());
    validator.setNotation(QDoubleValidator::ScientificNotation);
    return validator.validate(text, position);
  }
};

struct PlotSettings {
  bool automatic = true;
  float minimum = -1.0F;
  float maximum = 1.0F;
  double line_width = 2.0;
};

bool editPlotSettings(QWidget& owner, const QString& title, bool heatmap,
                      bool automatic, const std::function<QPair<float, float>()>& current_range,
                      std::optional<double> line_width, PlotSettings& settings) {
  QDialog dialog(&owner);
  dialog.setObjectName("plotSettingsDialog");
  dialog.setWindowTitle(title + " settings");
  dialog.setMinimumWidth(400);
  auto* layout = new QVBoxLayout(&dialog);
  auto* form = new QFormLayout;
  auto* auto_range = new QCheckBox(heatmap ? "Auto depth color scale" : "Auto Y scale", &dialog);
  auto_range->setObjectName("plotSettingsAutoRange");
  auto_range->setChecked(automatic);
  auto* minimum = new PlotRangeSpinBox(&dialog);
  auto* maximum = new PlotRangeSpinBox(&dialog);
  minimum->setObjectName("plotSettingsMinimum");
  maximum->setObjectName("plotSettingsMaximum");
  const auto range = current_range();
  minimum->setValue(range.first);
  maximum->setValue(range.second);
  const auto step = std::max(1.0e-45, (static_cast<double>(range.second) - range.first) / 100.0);
  minimum->setSingleStep(step);
  maximum->setSingleStep(step);
  form->addRow(auto_range);
  const auto range_label = heatmap ? QString("Depth color (m)") : QString("Y");
  form->addRow(range_label + " minimum", minimum);
  form->addRow(range_label + " maximum", maximum);
  const auto update_range_controls = [=](bool enabled) {
    minimum->setEnabled(!enabled);
    maximum->setEnabled(!enabled);
    form->labelForField(minimum)->setEnabled(!enabled);
    form->labelForField(maximum)->setEnabled(!enabled);
  };
  update_range_controls(automatic);
  QObject::connect(auto_range, &QCheckBox::toggled, &dialog, [=](bool enabled) {
    if (!enabled) {
      const auto current = current_range();
      minimum->setValue(current.first);
      maximum->setValue(current.second);
    }
    update_range_controls(enabled);
  });
  QDoubleSpinBox* width = nullptr;
  if (line_width) {
    width = new QDoubleSpinBox(&dialog);
    width->setObjectName("plotSettingsLineWidth");
    width->setRange(1.0, 5.0);
    width->setDecimals(1);
    width->setSingleStep(0.5);
    width->setSuffix(" px");
    width->setValue(*line_width);
    form->addRow("Line width", width);
  }
  layout->addLayout(form);
  auto* validation = new QLabel(&dialog);
  validation->setObjectName("plotSettingsValidation");
  validation->setWordWrap(true);
  validation->setStyleSheet("color: #e28b7a;");
  validation->hide();
  layout->addWidget(validation);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->setObjectName("plotSettingsButtons");
  layout->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    constexpr auto float_limit = static_cast<double>(std::numeric_limits<float>::max());
    const bool representable = std::isfinite(minimum->value()) && std::isfinite(maximum->value()) &&
        std::abs(minimum->value()) <= float_limit && std::abs(maximum->value()) <= float_limit;
    const auto low = representable ? static_cast<float>(minimum->value()) : 0.0F;
    const auto high = representable ? static_cast<float>(maximum->value()) : 0.0F;
    if (!auto_range->isChecked() && (!representable || !(low < high))) {
      validation->setText("Enter finite limits with minimum smaller than maximum. The limits must remain distinct at float precision.");
      validation->show();
      return;
    }
    settings.automatic = auto_range->isChecked();
    settings.minimum = low;
    settings.maximum = high;
    settings.line_width = width ? width->value() : 2.0;
    dialog.accept();
  });
  return dialog.exec() == QDialog::Accepted;
}

void showPlotContextMenu(QWidget& widget, QContextMenuEvent& event, bool automatic,
                         const std::function<void()>& settings, const std::function<void(bool)>& auto_range) {
  QMenu menu(&widget);
  menu.setObjectName("plotSettingsMenu");
  auto* open = menu.addAction("Settings...");
  open->setObjectName("plotSettingsOpen");
  menu.addSeparator();
  auto* lock = menu.addAction("Lock current scale");
  lock->setObjectName("plotSettingsLockCurrent");
  lock->setCheckable(true);
  lock->setChecked(!automatic);
  auto* automatic_action = menu.addAction("Auto scale");
  automatic_action->setObjectName("plotSettingsAuto");
  automatic_action->setCheckable(true);
  automatic_action->setChecked(automatic);
  QActionGroup modes(&menu);
  modes.setExclusive(true);
  modes.addAction(lock);
  modes.addAction(automatic_action);
  const auto* selected = menu.exec(event.globalPos());
  if (selected == open) settings();
  else if (selected == lock) auto_range(false);
  else if (selected == automatic_action) auto_range(true);
  event.accept();
}

int mappedY(float value, const QRectF& area, float minimum, float maximum, double painter_scale) {
  const auto normalized = (static_cast<double>(value) - minimum) /
      (static_cast<double>(maximum) - minimum);
  const auto y = area.bottom() - area.height() * normalized;
  // A fixed, very narrow range can put valid samples billions of pixels away.
  // Keep the guard region centered on the plot, within Qt's raster coordinate
  // limit, before conversion to int; the painter still clips it to the plot.
  const auto raster_limit = 32760.0 / std::max(1.0, painter_scale);
  const auto guard_extent = raster_limit * 0.48;
  const auto center = std::clamp(area.center().y(), -raster_limit, raster_limit);
  const auto lower = std::max(-raster_limit, center - guard_extent);
  const auto upper = std::min(raster_limit, center + guard_extent);
  return qRound(std::clamp(y, lower, upper));
}

QPair<float, float> finiteDataRange(float minimum, float maximum, bool padded) {
  double low = minimum;
  double high = maximum;
  if (high - low < 1.0e-6) {
    // Keep a visible span even when adding one is below the float's precision.
    const auto expansion = std::max(1.0, std::abs(low) * 1.0e-6);
    if (padded) low -= expansion;
    high += expansion;
  }
  if (padded) {
    const auto padding = (high - low) * 0.08;
    low -= padding;
    high += padding;
  }
  constexpr auto limit = static_cast<double>(std::numeric_limits<float>::max());
  QPair<float, float> range{static_cast<float>(std::clamp(low, -limit, limit)),
                            static_cast<float>(std::clamp(high, -limit, limit))};
  if (range.first >= range.second) {
    range.first = std::nextafter(range.first, -std::numeric_limits<float>::infinity());
  }
  return range;
}

void drawDenseEnvelope(QPainter& painter, const std::vector<float>& values,
                       std::size_t value_count, const QRectF& area,
                       float minimum, float maximum) {
  const int column_count = std::max(1, std::min(
      static_cast<int>(value_count), static_cast<int>(std::floor(area.width()))));
  std::vector<QLine> lines;
  const auto painter_scale = std::abs(painter.deviceTransform().m22());
  lines.reserve(static_cast<std::size_t>(column_count));
  for (int column = 0; column < column_count; ++column) {
    const auto begin = static_cast<std::size_t>(column) * value_count /
        static_cast<std::size_t>(column_count);
    const auto end = std::max(begin + 1U,
        static_cast<std::size_t>(column + 1) * value_count /
            static_cast<std::size_t>(column_count));
    float bucket_minimum = std::numeric_limits<float>::max();
    float bucket_maximum = std::numeric_limits<float>::lowest();
    bool valid = false;
    for (std::size_t index = begin; index < std::min(end, value_count); ++index) {
      const float value = values[index];
      if (!std::isfinite(value)) {
        continue;
      }
      bucket_minimum = std::min(bucket_minimum, value);
      bucket_maximum = std::max(bucket_maximum, value);
      valid = true;
    }
    if (!valid) {
      continue;
    }
    // Include the segment crossing this pixel bucket's left boundary. Without
    // it, steep slopes leave gaps between independent min/max bars. Adjacent
    // non-finite samples must still break the displayed trace.
    if (begin > 0U && std::isfinite(values[begin - 1U]) && std::isfinite(values[begin])) {
      bucket_minimum = std::min(bucket_minimum, values[begin - 1U]);
      bucket_maximum = std::max(bucket_maximum, values[begin - 1U]);
    }
    const int x = qRound(area.left() +
        (static_cast<double>(column) + 0.5) * area.width() /
            static_cast<double>(column_count));
    lines.emplace_back(x, mappedY(bucket_maximum, area, minimum, maximum, painter_scale),
                       x, mappedY(bucket_minimum, area, minimum, maximum, painter_scale));
  }
  if (!lines.empty()) {
    painter.drawLines(lines.data(), static_cast<int>(lines.size()));
  }
}

void drawSparsePolyline(QPainter& painter, const std::vector<float>& values,
                        std::size_t value_count, const QRectF& area,
                        float minimum, float maximum) {
  std::vector<QPoint> points;
  const auto painter_scale = std::abs(painter.deviceTransform().m22());
  points.reserve(value_count);
  const auto flush = [&painter, &points] {
    if (points.size() >= 2U) {
      painter.drawPolyline(points.data(), static_cast<int>(points.size()));
    } else if (points.size() == 1U) {
      painter.drawPoint(points.front());
    }
    points.clear();
  };
  for (std::size_t index = 0; index < value_count; ++index) {
    const float value = values[index];
    if (!std::isfinite(value)) {
      flush();
      continue;
    }
    const int x = qRound(area.left() + area.width() * static_cast<double>(index) /
        static_cast<double>(value_count - 1U));
    points.emplace_back(x, mappedY(value, area, minimum, maximum, painter_scale));
  }
  flush();
}

}  // namespace

LinePlotWidget::LinePlotWidget(QWidget* parent) : QWidget(parent) {
  setObjectName("plotSurface");
  setAutoFillBackground(true);
  setMinimumSize(360, 220);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  setMouseTracking(true);
  setAttribute(Qt::WA_OpaquePaintEvent);
  settings_button_ = createSettingsButton(*this, "Plot");
  connect(settings_button_, &QToolButton::clicked, this, [this] { showSettings(); });
  display_metrics_timer_.start();
}

void LinePlotWidget::setTitle(QString title) {
  title_ = std::move(title);
  settings_button_->setAccessibleName(title_ + " settings");
  settings_button_->setToolTip(title_ + " settings");
  update();
}

void LinePlotWidget::setAxisLabels(QString x_label, QString y_label) {
  x_label_ = std::move(x_label);
  y_label_ = std::move(y_label);
  update();
}

void LinePlotWidget::setSeries(QVector<PlotSeries> series,
                               std::optional<std::uint64_t> source_sequence) {
  QElapsedTimer elapsed;
  elapsed.start();
  series_ = std::move(series);
  longest_series_ = 0U;
  has_finite_value_ = false;
  data_minimum_ = std::numeric_limits<float>::max();
  data_maximum_ = std::numeric_limits<float>::lowest();
  for (auto& series_item : series_) {
    series_item.contains_gap = false;
    if (series_item.values == nullptr) {
      continue;
    }
    const auto value_count = displayedValueCount(series_item);
    longest_series_ = std::max(longest_series_, value_count);
    for (std::size_t index = 0; index < value_count; ++index) {
      const float value = (*series_item.values)[index];
      if (!std::isfinite(value)) {
        series_item.contains_gap = true;
        continue;
      }
      has_finite_value_ = true;
      data_minimum_ = std::min(data_minimum_, value);
      data_maximum_ = std::max(data_maximum_, value);
    }
  }
  ++display_delivery_count_;
  ++pending_series_updates_;
  if (source_sequence.has_value()) {
    if (has_source_sequence_ && *source_sequence > last_source_sequence_) {
      const auto step = *source_sequence - last_source_sequence_;
      display_source_sequence_advance_ += step;
      display_maximum_dma_step_ = std::max(display_maximum_dma_step_, step);
      if (step > 1U) {
        display_dma_sequences_not_delivered_ += step - 1U;
      }
    }
    last_source_sequence_ = *source_sequence;
    has_source_sequence_ = true;
  }
  set_series_durations_ms_.push_back(static_cast<double>(elapsed.nsecsElapsed()) / 1.0e6);
  update();
}

void LinePlotWidget::setAutoRange(bool enabled) {
  if (auto_range_ && !enabled) {
    const auto range = currentRange();
    range_minimum_ = range.first;
    range_maximum_ = range.second;
  }
  auto_range_ = enabled;
  update();
}

void LinePlotWidget::setManualRange(float minimum, float maximum) {
  if (std::isfinite(minimum) && std::isfinite(maximum) && minimum < maximum) {
    range_minimum_ = minimum;
    range_maximum_ = maximum;
    auto_range_ = false;
    update();
  }
}

QPair<float, float> LinePlotWidget::currentRange() const {
  if (auto_range_ && has_finite_value_) {
    return finiteDataRange(data_minimum_, data_maximum_, true);
  }
  return {range_minimum_, range_maximum_};
}

void LinePlotWidget::setLineWidth(double width) {
  if (!std::isfinite(width)) return;
  line_width_ = std::clamp(width, 1.0, 5.0);
  update();
}

void LinePlotWidget::showSettings() {
  PlotSettings settings;
  if (!editPlotSettings(*this, title_.isEmpty() ? QString("Plot") : title_, false, auto_range_,
                         [this] { return currentRange(); }, line_width_, settings)) return;
  if (settings.automatic) setAutoRange(true);
  else setManualRange(settings.minimum, settings.maximum);
  setLineWidth(settings.line_width);
}

void LinePlotWidget::contextMenuEvent(QContextMenuEvent* event) {
  showPlotContextMenu(*this, *event, auto_range_, [this] { showSettings(); },
                       [this](bool enabled) { setAutoRange(enabled); });
}

void LinePlotWidget::resizeEvent(QResizeEvent* event) {
  QWidget::resizeEvent(event);
  if (settings_button_) positionSettingsButton(*this, *settings_button_);
}

PlotDisplayMetrics LinePlotWidget::takeDisplayMetrics() {
  PlotDisplayMetrics metrics;
  const auto elapsed_ms = std::max<qint64>(1, display_metrics_timer_.elapsed());
  metrics.interval_seconds = static_cast<double>(elapsed_ms) / 1000.0;
  metrics.observed_source_hz = static_cast<double>(display_source_sequence_advance_) /
      metrics.interval_seconds;
  metrics.delivery_hz = static_cast<double>(display_delivery_count_) / metrics.interval_seconds;
  metrics.paint_hz = static_cast<double>(display_paint_count_) / metrics.interval_seconds;
  metrics.set_series_p95_ms = percentile(set_series_durations_ms_, 0.95);
  metrics.paint_p95_ms = percentile(paint_durations_ms_, 0.95);
  metrics.paint_max_ms = paint_durations_ms_.empty()
      ? 0.0
      : *std::max_element(paint_durations_ms_.begin(), paint_durations_ms_.end());
  metrics.dma_sequences_not_delivered = display_dma_sequences_not_delivered_;
  metrics.gui_updates_merged = display_gui_updates_merged_;
  metrics.maximum_dma_step = display_maximum_dma_step_;
  metrics.delivery_count = display_delivery_count_;
  metrics.paint_count = display_paint_count_;

  display_delivery_count_ = 0;
  display_paint_count_ = 0;
  display_source_sequence_advance_ = 0;
  display_dma_sequences_not_delivered_ = 0;
  display_gui_updates_merged_ = 0;
  display_maximum_dma_step_ = 0;
  set_series_durations_ms_.clear();
  paint_durations_ms_.clear();
  display_metrics_timer_.restart();
  return metrics;
}

void LinePlotWidget::resetDisplayMetrics() {
  display_delivery_count_ = 0;
  display_paint_count_ = 0;
  display_source_sequence_advance_ = 0;
  display_dma_sequences_not_delivered_ = 0;
  display_gui_updates_merged_ = 0;
  display_maximum_dma_step_ = 0;
  pending_series_updates_ = 0;
  last_source_sequence_ = 0;
  has_source_sequence_ = false;
  set_series_durations_ms_.clear();
  paint_durations_ms_.clear();
  display_metrics_timer_.restart();
}

void LinePlotWidget::clear() {
  series_.clear();
  longest_series_ = 0U;
  has_finite_value_ = false;
  update();
}

void LinePlotWidget::paintEvent(QPaintEvent* event) {
  QElapsedTimer elapsed;
  elapsed.start();
  const auto finish_measurement = [this, &elapsed] {
    if (pending_series_updates_ == 0U) {
      return;
    }
    ++display_paint_count_;
    if (pending_series_updates_ > 1U) {
      display_gui_updates_merged_ += pending_series_updates_ - 1U;
    }
    pending_series_updates_ = 0U;
    paint_durations_ms_.push_back(static_cast<double>(elapsed.nsecsElapsed()) / 1.0e6);
  };
  static_cast<void>(event);
  QPainter painter(this);
  const auto area = plotRect(*this);
  QFont legend_font = font();
  legend_font.setPointSize(8);
  const QFontMetrics legend_metrics(legend_font);
  const auto available_header = std::max(0, static_cast<int>(area.width()) - 40);
  const auto label_budget = std::max(0, available_header / 2 / std::max(1, static_cast<int>(series_.size())) - 26);
  QStringList legend_labels;
  int legend_width = 0;
  for (const auto& series : series_) {
    const auto label = legend_metrics.elidedText(series.name, Qt::ElideRight, label_budget);
    legend_labels.append(label);
    legend_width += legend_metrics.horizontalAdvance(label) + 26;
  }
  drawFrame(painter, *this, title_, x_label_, y_label_, 40 + legend_width + 8);
  const auto range = currentRange();
  const auto minimum = range.first;
  const auto maximum = range.second;

  if (longest_series_ < 2U || !has_finite_value_) {
    drawAxisTicks(painter, *this, 0.0, 1.0, minimum, maximum, false);
    painter.setPen(palette().color(QPalette::PlaceholderText));
    painter.drawText(area, Qt::AlignCenter, "Waiting for data");
    finish_measurement();
    return;
  }
  range_minimum_ = minimum;
  range_maximum_ = maximum;

  drawAxisTicks(painter, *this, 0.0, static_cast<double>(longest_series_ - 1U), minimum, maximum, true);

  painter.setClipRect(area.adjusted(1, 1, -1, -1));
  painter.setRenderHint(QPainter::Antialiasing, false);
  for (const auto& series : series_) {
    const auto value_count = displayedValueCount(series);
    if (value_count < 2U) {
      continue;
    }
    QPen pen(series.color);
    // Logical pixel widths follow display scaling; square caps retain constant
    // dense buckets whose minimum and maximum map to the same point.
    pen.setWidthF(line_width_);
    pen.setCosmetic(false);
    pen.setCapStyle(Qt::SquareCap);
    pen.setJoinStyle(Qt::MiterJoin);
    painter.setPen(pen);
    if (value_count > static_cast<std::size_t>(std::floor(area.width()))) {
      drawDenseEnvelope(painter, *series.values, value_count, area, minimum, maximum);
    } else {
      drawSparsePolyline(painter, *series.values, value_count, area, minimum, maximum);
    }
  }
  painter.setClipping(false);

  painter.setFont(legend_font);
  int legend_x = static_cast<int>(area.right()) - 40;
  for (int index = series_.size() - 1; index >= 0; --index) {
    const auto width = painter.fontMetrics().horizontalAdvance(legend_labels[index]) + 26;
    legend_x -= width;
    painter.setPen(QPen(series_[index].color, 3));
    painter.drawLine(legend_x, 23, legend_x + 14, 23);
    painter.setPen(palette().color(QPalette::Text));
    painter.drawText(legend_x + 18, 28, legend_labels[index]);
  }
  finish_measurement();
}

void LinePlotWidget::mouseMoveEvent(QMouseEvent* event) {
  const auto area = plotRect(*this);
  if (!area.contains(event->position())) {
    QToolTip::hideText();
    return;
  }
  qsizetype longest = 0;
  for (const auto& series : series_) {
    longest = std::max(longest, static_cast<qsizetype>(displayedValueCount(series)));
  }
  if (longest < 2) {
    return;
  }
  const auto normalized = std::clamp((event->position().x() - area.left()) / area.width(), 0.0, 1.0);
  const auto index = static_cast<qsizetype>(std::round(normalized * static_cast<double>(longest - 1)));
  QStringList lines{QString("Index %1").arg(index)};
  for (const auto& series : series_) {
    if (series.values != nullptr && index < static_cast<qsizetype>(displayedValueCount(series)) &&
        std::isfinite((*series.values)[static_cast<std::size_t>(index)])) {
      lines.append(QString("%1: %2").arg(series.name)
                       .arg((*series.values)[static_cast<std::size_t>(index)], 0, 'g', 6));
    }
  }
  QToolTip::showText(event->globalPosition().toPoint(), lines.join('\n'), this);
}

HeatmapWidget::HeatmapWidget(QWidget* parent) : QWidget(parent) {
  setObjectName("plotSurface");
  setAutoFillBackground(true);
  setMinimumSize(480, 280);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  setMouseTracking(true);
  settings_button_ = createSettingsButton(*this, "B-scan Depth Map");
  connect(settings_button_, &QToolButton::clicked, this, [this] { showSettings(); });
}

void HeatmapWidget::setData(std::uint32_t width, std::uint32_t height, const std::vector<float>& values,
                            const std::vector<std::uint8_t>& valid, std::uint32_t completed_lines,
                            std::uint64_t scan_frame_index) {
  width_ = width;
  height_ = height;
  completed_lines_ = completed_lines;
  scan_frame_index_ = scan_frame_index;
  values_ = QVector<float>(values.begin(), values.end());
  valid_ = QVector<std::uint8_t>(valid.begin(), valid.end());
  has_finite_value_ = false;
  data_minimum_ = std::numeric_limits<float>::max();
  data_maximum_ = std::numeric_limits<float>::lowest();
  const auto expected = static_cast<std::size_t>(width_) * height_;
  for (std::size_t index = 0; index < std::min(expected, values.size()) && index < valid.size(); ++index) {
    if (valid[index] != 0U && std::isfinite(values[index])) {
      has_finite_value_ = true;
      data_minimum_ = std::min(data_minimum_, values[index]);
      data_maximum_ = std::max(data_maximum_, values[index]);
    }
  }
  update();
}

void HeatmapWidget::setAutoRange(bool enabled) {
  if (auto_range_ && !enabled) {
    const auto range = currentRange();
    range_minimum_ = range.first;
    range_maximum_ = range.second;
  }
  auto_range_ = enabled;
  update();
}

void HeatmapWidget::setManualRange(float minimum, float maximum) {
  if (std::isfinite(minimum) && std::isfinite(maximum) && minimum < maximum) {
    range_minimum_ = minimum;
    range_maximum_ = maximum;
    auto_range_ = false;
    update();
  }
}

QPair<float, float> HeatmapWidget::currentRange() const {
  if (auto_range_ && has_finite_value_) {
    return finiteDataRange(data_minimum_, data_maximum_, false);
  }
  return {range_minimum_, range_maximum_};
}

void HeatmapWidget::showSettings() {
  PlotSettings settings;
  if (!editPlotSettings(*this, "B-scan Depth Map", true, auto_range_,
                         [this] { return currentRange(); }, std::nullopt, settings)) return;
  if (settings.automatic) setAutoRange(true);
  else setManualRange(settings.minimum, settings.maximum);
}

void HeatmapWidget::contextMenuEvent(QContextMenuEvent* event) {
  showPlotContextMenu(*this, *event, auto_range_, [this] { showSettings(); },
                       [this](bool enabled) { setAutoRange(enabled); });
}

void HeatmapWidget::resizeEvent(QResizeEvent* event) {
  QWidget::resizeEvent(event);
  if (settings_button_) positionSettingsButton(*this, *settings_button_);
}

void HeatmapWidget::clear() {
  width_ = 0;
  height_ = 0;
  completed_lines_ = 0;
  scan_frame_index_ = 0;
  values_.clear();
  valid_.clear();
  has_finite_value_ = false;
  update();
}

void HeatmapWidget::paintEvent(QPaintEvent* event) {
  static_cast<void>(event);
  QPainter painter(this);
  const auto area = plotRect(*this);
  const auto range = currentRange();
  const auto minimum = range.first;
  const auto maximum = range.second;
  QFont summary_font = font();
  summary_font.setPointSize(8);
  const QFontMetrics summary_metrics(summary_font);
  const auto summary = QString("Frame %1 | %2 lines | Depth %3 to %4 m")
      .arg(scan_frame_index_ + 1U).arg(completed_lines_).arg(minimum, 0, 'g', 4).arg(maximum, 0, 'g', 4);
  const auto summary_label = summary_metrics.elidedText(summary, Qt::ElideRight,
      std::max(0, (static_cast<int>(area.width()) - 40) / 2));
  const auto summary_width = summary_metrics.horizontalAdvance(summary_label);
  drawFrame(painter, *this, "B-scan Depth Map", "X pixel", "B-scan line", 40 + summary_width + 8);
  const auto expected = static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_);
  if (width_ == 0U || height_ == 0U || static_cast<std::size_t>(values_.size()) < expected) {
    drawAxisTicks(painter, *this, 0.0, 1.0, 0.0, 1.0, false);
    painter.setPen(palette().color(QPalette::PlaceholderText));
    painter.drawText(area, Qt::AlignCenter, "Waiting for a complete raster frame");
    return;
  }

  range_minimum_ = minimum;
  range_maximum_ = maximum;

  QImage image(static_cast<int>(width_), static_cast<int>(height_), QImage::Format_RGB32);
  for (std::uint32_t y = 0; y < height_; ++y) {
    for (std::uint32_t x = 0; x < width_; ++x) {
      const auto index = static_cast<int>(y * width_ + x);
      const bool is_valid = index < valid_.size() && valid_[index] != 0U &&
          std::isfinite(values_[index]);
      const auto normalized = is_valid ? static_cast<float>((static_cast<double>(values_[index]) - minimum) /
          (static_cast<double>(maximum) - minimum)) : 0.0F;
      image.setPixelColor(static_cast<int>(x), static_cast<int>(y),
                          is_valid ? heatColor(normalized) : palette().color(QPalette::AlternateBase));
    }
  }
  painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
  painter.drawImage(area, image);
  drawAxisTicks(painter, *this, 0.0, static_cast<double>(width_ - 1U),
                static_cast<double>(height_ - 1U), 0.0, true, true);
  painter.setPen(palette().color(QPalette::Text));
  painter.setFont(summary_font);
  painter.drawText(QRectF(area.right() - 40 - summary_width, 10, summary_width, 24),
                   Qt::AlignRight | Qt::AlignVCenter, summary_label);
}

void HeatmapWidget::mouseMoveEvent(QMouseEvent* event) {
  const auto area = plotRect(*this);
  if (!area.contains(event->position()) || width_ == 0U || height_ == 0U) {
    QToolTip::hideText();
    return;
  }
  const auto x = std::min(width_ - 1U, static_cast<std::uint32_t>(
      (event->position().x() - area.left()) / area.width() * static_cast<double>(width_)));
  const auto y = std::min(height_ - 1U, static_cast<std::uint32_t>(
      (event->position().y() - area.top()) / area.height() * static_cast<double>(height_)));
  const auto index = static_cast<int>(y * width_ + x);
  const bool valid = index < valid_.size() && valid_[index] != 0U && index < values_.size();
  const auto text = valid ? QString("X %1 | Line %2 | Depth %3 m").arg(x).arg(y).arg(values_[index], 0, 'f', 5)
                          : QString("X %1 | Line %2 | Invalid").arg(x).arg(y);
  QToolTip::showText(event->globalPosition().toPoint(), text, this);
}

SegmentationPlotWidget::SegmentationPlotWidget(QWidget* parent) : QWidget(parent) {
  setObjectName("plotSurface");
  setAutoFillBackground(true);
  setMinimumSize(520, 280);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void SegmentationPlotWidget::setSnapshot(WaveformSnapshotPtr snapshot) {
  snapshot_ = std::move(snapshot);
  if (snapshot_ != nullptr) {
    up_ = snapshot_->up_segment;
    down_ = snapshot_->down_segment;
  }
  update();
}

void SegmentationPlotWidget::setSegments(SegmentRange up, SegmentRange down, std::uint32_t guard_samples) {
  up_ = up;
  down_ = down;
  guard_samples_ = guard_samples;
  update();
}

void SegmentationPlotWidget::clear() {
  snapshot_.reset();
  update();
}

void SegmentationPlotWidget::paintEvent(QPaintEvent* event) {
  static_cast<void>(event);
  QPainter painter(this);
  drawFrame(painter, *this, "Frozen Full-period Chirp Segmentation", "Sample", "ADC full scale");
  const auto area = plotRect(*this);
  if (snapshot_ == nullptr || snapshot_->full_scale_samples.size() < 2U) {
    drawAxisTicks(painter, *this, 0.0, 1.0, -1.0, 1.0, false);
    painter.setPen(palette().color(QPalette::PlaceholderText));
    painter.drawText(area, Qt::AlignCenter, "Capture a frame while running");
    return;
  }

  const auto sample_count = static_cast<double>(snapshot_->full_scale_samples.size());
  auto sampleToX = [&](std::uint32_t sample) {
    return area.left() + area.width() * std::clamp(static_cast<double>(sample) / sample_count, 0.0, 1.0);
  };
  const auto drawBand = [&](SegmentRange range, const QColor& color) {
    const auto left = sampleToX(range.start_sample);
    const auto right = sampleToX(range.end_sample_exclusive);
    painter.fillRect(QRectF(left, area.top(), std::max(1.0, right - left), area.height()), color);
  };
  drawBand(up_, QColor(30, 154, 113, 42));
  drawBand(down_, QColor(227, 111, 57, 42));
  if (guard_samples_ > 0U) {
    drawBand({up_.end_sample_exclusive,
              std::min(down_.start_sample, up_.end_sample_exclusive + guard_samples_)},
             QColor(237, 183, 52, 55));
    drawBand({down_.start_sample > guard_samples_ ? down_.start_sample - guard_samples_ : 0U,
              down_.start_sample}, QColor(237, 183, 52, 55));
  }

  QPainterPath path;
  for (std::size_t index = 0; index < snapshot_->full_scale_samples.size(); ++index) {
    const auto x = area.left() + area.width() * static_cast<double>(index) /
                                    static_cast<double>(snapshot_->full_scale_samples.size() - 1U);
    const auto y = area.center().y() - snapshot_->full_scale_samples[index] * area.height() * 0.45;
    if (index == 0U) {
      path.moveTo(x, y);
    } else {
      path.lineTo(x, y);
    }
  }
  painter.setClipRect(area);
  painter.setPen(QPen(palette().color(QPalette::Highlight), 1.2));
  painter.drawPath(path);
  painter.setClipping(false);
  drawAxisTicks(painter, *this, 0.0,
                static_cast<double>(snapshot_->full_scale_samples.size() - 1U), -1.0, 1.0, true);
  painter.setPen(QColor("#4bc596"));
  painter.drawText(QPointF(sampleToX(up_.start_sample) + 5, area.top() + 18), "UP");
  painter.setPen(QColor("#e78a59"));
  painter.drawText(QPointF(sampleToX(down_.start_sample) + 5, area.top() + 18), "DOWN");
  painter.setPen(palette().color(QPalette::PlaceholderText));
  painter.drawText(QRectF(area.left(), 10, area.width(), 24), Qt::AlignRight | Qt::AlignVCenter,
                   QString("Frozen frame %1").arg(snapshot_->frame_id));
}

}  // namespace fmcw
