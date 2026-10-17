#include "ui/main_window.h"

#include <QApplication>
#include <QComboBox>
#include <QListWidget>
#include <QTabWidget>
#include <QToolButton>
#include <QSpinBox>
#include <QTimer>
#include <QElapsedTimer>
#include <QLabel>
#include <QPushButton>
#include <QDoubleSpinBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QAction>
#include <QCheckBox>
#include <QContextMenuEvent>
#include <QKeyEvent>
#include <QMenu>

#include <cmath>
#include <iostream>

namespace {
bool editSettings(fmcw::LinePlotWidget& plot, double minimum, double maximum, double width,
                  bool context_menu = false) {
  QObject callbacks;
  bool edited = false;
  QTimer watchdog;
  watchdog.setSingleShot(true);
  QObject::connect(&watchdog, &QTimer::timeout, &callbacks, [] {
    if (auto* modal = QApplication::activeModalWidget()) modal->close();
    if (auto* popup = QApplication::activePopupWidget()) popup->close();
  });
  watchdog.start(1500);
  const auto edit = [&] {
    auto* dialog = plot.findChild<QDialog*>("plotSettingsDialog");
    if (!dialog) return;
    auto* automatic = dialog->findChild<QCheckBox*>("plotSettingsAutoRange");
    auto* lower = dialog->findChild<QDoubleSpinBox*>("plotSettingsMinimum");
    auto* upper = dialog->findChild<QDoubleSpinBox*>("plotSettingsMaximum");
    auto* thickness = dialog->findChild<QDoubleSpinBox*>("plotSettingsLineWidth");
    auto* buttons = dialog->findChild<QDialogButtonBox*>("plotSettingsButtons");
    if (!automatic || !lower || !upper || !thickness || !buttons) { dialog->reject(); return; }
    automatic->setChecked(false); lower->setValue(minimum); upper->setValue(maximum); thickness->setValue(width);
    edited = buttons->button(QDialogButtonBox::Ok)->isEnabled();
    if (edited) buttons->button(QDialogButtonBox::Ok)->click();
    else dialog->reject();
  };
  if (context_menu) {
    QTimer::singleShot(0, &callbacks, [&] {
      auto* menu = plot.findChild<QMenu*>("plotSettingsMenu");
      auto* action = menu ? menu->findChild<QAction*>("plotSettingsOpen") : nullptr;
      if (!action) { if (auto* popup = QApplication::activePopupWidget()) popup->close(); return; }
      QTimer::singleShot(0, &callbacks, edit);
      menu->setActiveAction(action);
      QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
      QApplication::sendEvent(menu, &enter);
    });
    const QPoint position(120, 80);
    QContextMenuEvent event(QContextMenuEvent::Mouse, position, plot.mapToGlobal(position));
    QApplication::sendEvent(&plot, &event);
  } else {
    auto* gear = plot.findChild<QToolButton*>("plotSettingsButton");
    if (!gear) return false;
    QTimer::singleShot(0, &callbacks, edit);
    gear->click();
  }
  return edited;
}
}

int main(int argc, char** argv) {
  qputenv("FMCW_CENTERPOINT_WEIGHTS_ROOT", "model-path-must-not-enable-detection");
  QCoreApplication::setAttribute(Qt::AA_UseStyleSheetPropagationInWidgetStyles, true);
  QApplication app(argc, argv);
  fmcw::applyDarkApplicationTheme(app);
  fmcw::MainWindow window("Windows");
  bool startup_applied = false;
  unsigned apply_completions = 0;
  auto* controller = window.findChild<fmcw::ApplicationController*>();
  if (!controller) return 1;
  QObject::connect(controller, &fmcw::ApplicationController::commandCompleted, &window,
      [&](const QString& command, const QString&) {
        if (command == "Apply configuration") { startup_applied = true; ++apply_completions; }
      });

  auto* scanner = window.findChild<QComboBox*>("scannerType");
  auto* refresh = window.findChild<QDoubleSpinBox*>("plotRefreshHz");
  auto* line_width = window.findChild<QDoubleSpinBox*>("plotLineWidth");
  auto* time_plot = static_cast<fmcw::LinePlotWidget*>(window.findChild<QWidget*>("liveTimePlot"));
  auto* fft_plot = static_cast<fmcw::LinePlotWidget*>(window.findChild<QWidget*>("liveFftPlot"));
  auto* peak_index = static_cast<fmcw::LinePlotWidget*>(window.findChild<QWidget*>("livePeakIndexPlot"));
  auto* peak_value = static_cast<fmcw::LinePlotWidget*>(window.findChild<QWidget*>("livePeakValuePlot"));
  if (!refresh || !line_width || !time_plot || !fft_plot || !peak_index || !peak_value ||
      refresh->value() != 10.0 || line_width->value() != 2.0) return 1;
  if (!peak_index->findChild<QToolButton*>("plotSettingsButton") ||
      !peak_value->findChild<QToolButton*>("plotSettingsButton")) return 1;
  for (const auto* name : {"plotScaleTarget", "plotScaleLock", "plotManualRange", "plotScaleStatus"}) {
    if (window.findChild<QObject*>(name)) {
      std::cerr << "Range settings must belong to each graph rather than a global selector\n"; return 1;
    }
  }
  // Preferences changed before the startup setup ACK must survive that older ACK.
  refresh->setValue(5.0);
  line_width->setValue(3.0);
  auto* delay = window.findChild<QSpinBox*>("polygonDelayUs");
  auto* send_delay = window.findChild<QPushButton*>("polygonDelaySend");
  auto* delay_readback = window.findChild<QLabel*>("polygonDelayReadback");
  auto* records = window.findChild<QSpinBox*>("recordsPerBuffer");
  auto* y_amplitude = window.findChild<QDoubleSpinBox*>("polygonYAmplitude");
  auto* y_send = window.findChild<QPushButton*>("polygonYAmplitudeSend");
  auto* y_readback = window.findChild<QLabel*>("polygonYAmplitudeReadback");
  if (!scanner || scanner->count() != 3 || scanner->currentText() != "Bypass" || !delay ||
      !send_delay || !delay_readback || !records || !y_amplitude || !y_send || !y_readback ||
      y_send->isEnabled() || send_delay->isEnabled() ||
      window.findChild<QLabel*>("polygonTimingHint")) return 1;
  records->setValue(798);
  scanner->setCurrentIndex(scanner->findText("Polygon"));
  if (delay->parentWidget()->isHidden() || send_delay->parentWidget()->isHidden() ||
      !delay->isEnabled() || delay->value() != 500 || send_delay->isEnabled() || records->value() != 798) return 1;
  if (y_amplitude->isEnabled() || y_send->isEnabled() || y_amplitude->parentWidget()->isHidden()) return 1;
  scanner->setCurrentIndex(scanner->findText("MEMS Mirror"));
  if (!delay->parentWidget()->isHidden() || !send_delay->parentWidget()->isHidden() || !delay_readback->isHidden()) return 1;
  scanner->setCurrentIndex(scanner->findText("Bypass"));
  // A startup ACK arriving after selection must not label the new scanner applied.
  scanner->setCurrentIndex(scanner->findText("Polygon"));
  auto* port = window.findChild<QComboBox*>("scannerPort");
  auto* scanner_status = window.findChild<QLabel*>("scannerStatus");
  if (!port || !scanner_status) return 1;
  port->addItem("Test only", "TEST_UART");
  port->setCurrentIndex(port->count() - 1);
  QElapsedTimer wait; wait.start();
  while (!startup_applied && wait.elapsed() < 4000) QApplication::processEvents();
  if (!startup_applied || !scanner_status->text().contains("Apply Setup")) {
    std::cerr << "A stale startup ACK discarded the pending scanner selection\n";
    return 1;
  }
  if (refresh->value() != 5.0 || line_width->value() != 3.0 || time_plot->lineWidth() != 3.0) return 1;
  scanner->setCurrentIndex(scanner->findText("Bypass"));

  const auto* navigation = window.findChild<QListWidget*>("navigation");
  if (!navigation || navigation->count() != 8 || navigation->currentRow() != 0 ||
      navigation->item(0)->text() != "Overview") {
    std::cerr << "Basic application must retain the acquisition pages and open Overview\n";
    return 1;
  }
  bool acquisition_source = false;
  for (const auto* combo : window.findChildren<QComboBox*>()) {
    if (combo->findText("Simulator") >= 0 && combo->findText("AlazarTech ATS") >= 0 &&
        combo->findText("Raw Replay") >= 0) acquisition_source = true;
  }
  bool raw_file_control = false;
  for (const auto* button : window.findChildren<QToolButton*>()) {
    if (button->toolTip() == "Select raw replay file") raw_file_control = true;
    if (button->toolTip().contains("point-cloud replay", Qt::CaseInsensitive)) return 1;
  }
  bool cloud_tab = false;
  for (const auto* tabs : window.findChildren<QTabWidget*>()) {
    for (int index = 0; index < tabs->count(); ++index) {
      if (tabs->tabText(index) == "3D Point Cloud") cloud_tab = true;
    }
  }
  for (const auto* name : {"pointCloudReplayPlay", "pointCloudReplayStep",
                          "pointCloudReplayStop", "objectDetectionWeightsButton",
                          "objectDetectionToggle"}) {
    if (window.findChild<QObject*>(name)) return 1;
  }
  if (!acquisition_source || !raw_file_control || !cloud_tab) {
    std::cerr << "Basic acquisition, RAW replay or live point-cloud display was removed\n";
    return 1;
  }
  // Apply configuration only (no Connect/serial IO), then feed MCU telemetry to the view.
  scanner->setCurrentIndex(scanner->findText("Polygon"));
  auto* apply = window.findChild<QPushButton*>("applyButton");
  auto* validation = window.findChild<QPushButton*>("validationButton");
  delay->setValue(3300);
  if (!apply || !validation || !apply->isEnabled()) return 1;
  if (records->value() != 798 || validation->text().contains("ERROR")) {
    std::cerr << "798 records and 3300 us must be independently configurable\n"; return 1;
  }
  const auto previous_applies = apply_completions;
  apply->click();
  wait.restart();
  while (apply_completions == previous_applies && wait.elapsed() < 4000) QApplication::processEvents();
  if (apply_completions == previous_applies) return 1;
  fmcw::RuntimeStatus telemetry;
  telemetry.state = fmcw::OperationState::Ready;
  telemetry.configured = telemetry.connected = telemetry.mcu_ready = true;
  telemetry.mcu_bypassed = false;
  telemetry.mcu_trigger_delay_us = telemetry.mcu_requested_trigger_delay_us = 3300;
  telemetry.mcu_frame_time_ms = 2500.0; telemetry.mcu_sos_per_slot = 25;
  controller->statusChanged(telemetry);
  auto* start = window.findChild<QPushButton*>("startButton");
  if (!start || !start->isEnabled() || records->value() != 798 || validation->text().contains("ERROR")) {
    std::cerr << "Applied 798-record/3300-us setup must enable START\n"; return 1;
  }
  telemetry.mcu_trigger_delay_us = telemetry.mcu_requested_trigger_delay_us = 3400;
  controller->statusChanged(telemetry);
  controller->commandCompleted("Connect", "MCU readback only");
  if (delay->value() != 3400 || !start->isEnabled() || records->value() != 798) {
    std::cerr << "Connect must adopt the MCU delay without changing the record count\n"; return 1;
  }
  delay->setValue(3739);
  telemetry.mcu_trigger_delay_us = telemetry.mcu_requested_trigger_delay_us = 3300;
  controller->statusChanged(telemetry);
  controller->commandCompleted("Connect", "MCU readback with a newer user edit");
  if (delay->value() != 3739 || !send_delay->isEnabled()) {
    std::cerr << "MCU readback must preserve a newer unsent delay edit\n"; return 1;
  }
  delay->setValue(3300);
  controller->commandCompleted("Connect", "Observed delay restored");
  if (!start->isEnabled()) return 1;
  telemetry.running = true;
  telemetry.state = fmcw::OperationState::Acquiring;
  // Display controls remain live while recording; each visible graph owns its settings.
  telemetry.recording = true;
  controller->statusChanged(telemetry);
  if (!refresh->isEnabled() || !line_width->isEnabled()) return 1;
  window.showPage(1);
  window.showLiveTab(0);
  const auto series = [](std::vector<float> data) {
    return QVector<fmcw::PlotSeries>{{"Test", std::make_shared<const std::vector<float>>(std::move(data)), QColor("#5fd9eb")}};
  };
  time_plot->setSeries(series({-2.0F, 2.0F}));
  time_plot->setAutoRange(false);
  const auto locked_range = time_plot->currentRange();
  time_plot->setSeries(series({-200.0F, 200.0F}));
  if (time_plot->isAutoRange() || time_plot->currentRange() != locked_range) return 1;
  window.showLiveTab(1);
  if (!fft_plot->isAutoRange()) return 1;
  fft_plot->setSeries(series({-80.0F, -10.0F}));
  if (!editSettings(*fft_plot, -100.0, 0.0, 3.0) || fft_plot->isAutoRange() ||
      fft_plot->currentRange() != QPair<float, float>(-100.0F, 0.0F)) return 1;
  window.showLiveTab(2);
  peak_index->setSeries(series({300.0F, 700.0F}));
  peak_value->setSeries(series({-80.0F, -20.0F}));
  if (!editSettings(*peak_index, 100.0, 900.0, 4.0) ||
      !editSettings(*peak_value, -100.0, 0.0, 1.5, true)) return 1;
  if (peak_index->currentRange() != QPair<float, float>(100.0F, 900.0F) ||
      peak_value->currentRange() != QPair<float, float>(-100.0F, 0.0F) ||
      peak_index->lineWidth() != 4.0 || peak_value->lineWidth() != 1.5) {
    std::cerr << "Peak gear/context settings did not target their own graph\n"; return 1;
  }
  refresh->setValue(4.0);
  controller->commandCompleted("Apply configuration", "Earlier setup ACK");
  peak_index->setSeries(series({10000.0F, 20000.0F}));
  peak_value->setSeries(series({-500.0F, 500.0F}));
  window.showLiveTab(5);
  if (line_width->isEnabled() ||
      refresh->maximum() != 30.0 || refresh->value() != 10.0) return 1;
  refresh->setValue(2.0);
  window.showLiveTab(0);
  if (refresh->value() != 4.0 || refresh->maximum() != 60.0 ||
      time_plot->currentRange() != locked_range || fft_plot->lineWidth() != 3.0) return 1;
  window.showLiveTab(2);
  if (peak_index->lineWidth() != 4.0 || peak_value->lineWidth() != 1.5 ||
      peak_index->currentRange() != QPair<float, float>(100.0F, 900.0F) ||
      peak_value->currentRange() != QPair<float, float>(-100.0F, 0.0F)) {
    std::cerr << "Refresh, setup ACK, new data or tab switching reset per-plot settings\n"; return 1;
  }
  line_width->setValue(2.5);
  for (auto* plot : {time_plot, fft_plot, peak_index, peak_value}) {
    if (plot->lineWidth() != 2.5) {
      std::cerr << "An explicit All lines change must update every line graph\n"; return 1;
    }
  }
  window.showLiveTab(0);
  time_plot->setAutoRange(true);
  if (!time_plot->isAutoRange()) return 1;
  refresh->setValue(10.0);
  line_width->setValue(2.0);
  window.showPage(0);
  telemetry.recording = false;
  telemetry.running = false;
  telemetry.state = fmcw::OperationState::Ready;
  controller->statusChanged(telemetry);
  delay->setValue(3739);
  if (!send_delay->isEnabled() || validation->text().contains("ERROR") || records->value() != 798) {
    std::cerr << "Idle UART tuning must keep the full MCU range without changing records\n";
    return 1;
  }
  telemetry.running = true;
  telemetry.state = fmcw::OperationState::Acquiring;
  controller->statusChanged(telemetry);
  if (!send_delay->isEnabled()) {
    std::cerr << "Running delay tuning must remain independent of acquisition record count\n"; return 1;
  }
  delay->setValue(510);
  if (!delay->isEnabled() || !send_delay->isEnabled()) return 1;
  controller->commandCompleted("Processing update", "Test telemetry");
  if (!validation->text().contains("APPLY")) {
    std::cerr << "Processing ACK discarded an unsent scanner delay edit\n"; return 1;
  }
  telemetry.mcu_trigger_delay_us = 490;
  telemetry.mcu_trigger_delay_pending = true;
  controller->statusChanged(telemetry);
  if (!send_delay->isEnabled() || !delay->isEnabled() || !delay_readback->text().contains("pending")) return 1;
  telemetry.running = false;
  telemetry.state = fmcw::OperationState::Ready;
  controller->statusChanged(telemetry);
  delay->setValue(3300);
  if (!send_delay->isEnabled() || start->isEnabled()) {
    std::cerr << "A pending delay must permit explicit same-value reapply after CLEAR\n"; return 1;
  }
  delay->setValue(510);
  telemetry.running = true;
  telemetry.state = fmcw::OperationState::Acquiring;
  telemetry.mcu_trigger_delay_us = 3300;
  telemetry.mcu_trigger_delay_pending = false;
  controller->statusChanged(telemetry);
  if (!send_delay->isEnabled() || !delay->isEnabled() || !delay_readback->text().contains("Applied 3300")) {
    std::cerr << "Applied-delay telemetry did not release the pending UI lock\n"; return 1;
  }
  telemetry.recording = true;
  controller->statusChanged(telemetry);
  if (send_delay->isEnabled() || delay->isEnabled() || !delay_readback->text().contains("recording")) return 1;
  delay->setValue(3300);
  telemetry.recording = telemetry.running = false;
  telemetry.state = fmcw::OperationState::Ready;
  telemetry.mcu_y_amplitude_supported = true;
  telemetry.mcu_y_amplitude_max_pm = 1000;
  telemetry.mcu_y_amplitude_pm = telemetry.mcu_requested_y_amplitude_pm = 300;
  controller->statusChanged(telemetry);
  controller->commandCompleted("Connect", "YAMP support and physical range readback");
  if (!y_amplitude->isEnabled() || y_amplitude->value() != 0.300 || y_send->isEnabled() ||
      !y_readback->text().contains("Applied +/- 0.300")) {
    std::cerr << "A supporting MCU must expose its real normalized Y range without sending a default\n"; return 1;
  }
  y_amplitude->setValue(0.250);
  if (!y_send->isEnabled() || records->value() != 798 || delay->value() != 3300) return 1;
  telemetry.mcu_y_amplitude_pending = true;
  telemetry.mcu_requested_y_amplitude_pm = 250;
  controller->statusChanged(telemetry);
  if (!y_send->isEnabled() || !y_readback->text().contains("pending next frame") || start->isEnabled()) return 1;
  telemetry.running = telemetry.recording = true;
  telemetry.state = fmcw::OperationState::Acquiring;
  controller->statusChanged(telemetry);
  if (y_amplitude->isEnabled() || y_send->isEnabled() || !y_readback->text().contains("recording")) return 1;
  telemetry.running = telemetry.recording = false;
  telemetry.state = fmcw::OperationState::Ready;
  telemetry.mcu_y_amplitude_supported = false;
  controller->statusChanged(telemetry);
  if (y_amplitude->isEnabled() || y_send->isEnabled() || !y_readback->text().contains("does not report YAMP")) return 1;
  y_amplitude->setValue(0.300);
  telemetry = {};
  telemetry.configured = true; telemetry.mcu_bypassed = false;
  telemetry.state = fmcw::OperationState::Configured;
  controller->statusChanged(telemetry);
  std::cout << "Basic workspace retains acquisition/RAW/live 3D and excludes PCD/model UI\n";
  // Old acquisition telemetry may already be queued when Stop is clicked.
  // It must not clear the immediate pending display or unlock setup controls.
  telemetry.running = true; telemetry.state = fmcw::OperationState::Acquiring;
  controller->statusChanged(telemetry);
  controller->stopRequested();
  controller->statusChanged(telemetry);
  if (start->text() != "STOPPING..." || start->isEnabled() || apply->isEnabled()) {
    std::cerr << "Stop must respond immediately while a previous device transaction is still queued\n"; return 1;
  }
  telemetry.running = false; telemetry.state = fmcw::OperationState::Ready;
  controller->statusChanged(telemetry);
  if (start->isEnabled()) { std::cerr << "Stop must remain pending until completion is confirmed\n"; return 1; }
  controller->commandCompleted("Stop", "Fixture Stop acknowledged");
  if (start->text() != "START") return 1;
  for (const auto& argument : app.arguments()) {
    if (argument.startsWith("--peak-settings-screenshot=")) {
      const auto path = argument.mid(QString("--peak-settings-screenshot=").size());
      std::vector<float> up_index(512), down_index(512), up_value(512), down_value(512);
      for (std::size_t i = 0; i < up_index.size(); ++i) {
        up_index[i] = static_cast<float>(410.0 + 55.0 * std::sin(i * 0.025));
        down_index[i] = static_cast<float>(465.0 + 40.0 * std::sin(i * 0.025 + 0.7));
        up_value[i] = static_cast<float>(-72.0 + 7.0 * std::sin(i * 0.031));
        down_value[i] = static_cast<float>(-52.0 + 5.0 * std::cos(i * 0.031));
      }
      const auto values = [](std::vector<float> data) {
        return std::make_shared<const std::vector<float>>(std::move(data));
      };
      peak_index->setSeries({{"UP", values(std::move(up_index)), QColor("#50d6af")},
                             {"DOWN", values(std::move(down_index)), QColor("#ffb45b")}});
      peak_value->setSeries({{"UP", values(std::move(up_value)), QColor("#50d6af")},
                             {"DOWN", values(std::move(down_value)), QColor("#ffb45b")}});
      peak_index->setManualRange(250.0F, 650.0F); peak_index->setLineWidth(4.0);
      peak_value->setManualRange(-100.0F, -20.0F); peak_value->setLineWidth(1.5);
      window.showPage(1); window.showLiveTab(2); window.show();
      QTimer::singleShot(500, &window, [&] { app.exit(window.grab().save(path, "PNG") ? 0 : 2); });
      return app.exec();
    }
    if (argument.startsWith("--live-screenshot=")) {
      const auto path = argument.mid(QString("--live-screenshot=").size());
      std::vector<float> samples(4096);
      for (std::size_t i = 0; i < samples.size(); ++i)
        samples[i] = static_cast<float>(0.45 * std::sin(i * 0.027) + 0.10 * std::sin(i * 0.081));
      time_plot->setSeries(series(std::move(samples)));
      time_plot->setManualRange(-1.0F, 1.0F);
      window.showPage(1); window.showLiveTab(1); window.showLiveTab(0);
      window.show();
      QTimer::singleShot(500, &window, [&] { app.exit(window.grab().save(path, "PNG") ? 0 : 2); });
      return app.exec();
    }
    const bool timing_capture = argument.startsWith("--polygon-timing-screenshot=");
    const bool range_capture = argument.startsWith("--polygon-y-range-screenshot=");
    if (!timing_capture && !range_capture && !argument.startsWith("--screenshot=")) continue;
    const auto path = argument.mid(QString(range_capture ? "--polygon-y-range-screenshot=" :
        timing_capture ? "--polygon-timing-screenshot=" : "--screenshot=").size());
    std::cerr << "Scanner UI capture: selecting Polygon\n";
    scanner->setCurrentIndex(scanner->findText("Polygon"));
    if (timing_capture) delay->setValue(3300);
    if (range_capture) {
      telemetry.configured = telemetry.connected = telemetry.running = telemetry.mcu_ready = true;
      telemetry.state = fmcw::OperationState::Acquiring;
      telemetry.mcu_trigger_delay_us = telemetry.mcu_requested_trigger_delay_us = 3300;
      telemetry.mcu_y_amplitude_supported = telemetry.mcu_y_amplitude_pending = true;
      telemetry.mcu_y_amplitude_pm = 500; telemetry.mcu_requested_y_amplitude_pm = 300;
      telemetry.mcu_y_amplitude_max_pm = 1000;
      controller->statusChanged(telemetry);
    }
    window.showPage(4);
    std::cerr << "Scanner UI capture: showing window\n";
    window.show();
    QTimer::singleShot(500, &window, [&] {
      std::cerr << "Scanner UI capture: saving framebuffer\n";
      app.exit(window.grab().save(path, "PNG") ? 0 : 2);
    });
    return app.exec();
  }
  return 0;
}
