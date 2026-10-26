#include "application/application_controller.h"
#include "drivers/simulator/fake_digitizer.h"
#include "drivers/simulator/fake_edfa.h"
#include "drivers/simulator/fake_mcu.h"
#include "drivers/replay/replay_digitizer.h"
#include "storage/binary_storage.h"
#include "core/config/config_profile.h"
#include "processing/fft_backends.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QTimer>
#include <atomic>
#include <filesystem>
#include <iostream>
#include <limits>
#include <thread>
#include <utility>

using namespace fmcw;
using namespace std::chrono_literals;
namespace {
int failures = 0;
void expect(bool value, const char* message) { if (!value) { ++failures; std::cerr << message << '\n'; } }
bool until(const std::function<bool()>& ready, int timeout = 4000) {
  QElapsedTimer timer; timer.start();
  while (!ready() && timer.elapsed() < timeout) { QCoreApplication::processEvents(); std::this_thread::sleep_for(1ms); }
  return ready();
}
struct Faults {
  std::atomic_bool fail_connect{false}, output{false}, uploading{false}, hold_upload{false};
  std::atomic_bool fail_off{false};
  std::atomic_bool polygon_fault{false};
  std::atomic_bool waveform_fault{false};
  std::atomic_uint polygon_stop_delay_ms{0};
  std::atomic_uint adapter_calls{0};
  std::atomic_uint delay_commands{0};
  std::atomic_uint polygon_records{0};
  std::atomic_uint polygon_connect_delay{0};
  std::atomic_bool polygon_y_supported{false};
  std::atomic_uint polygon_connect_y_amplitude{500}, y_amplitude_commands{0};
};
class Edfa final : public IEdfaController {
 public:
  explicit Edfa(std::shared_ptr<Faults> faults) : faults_(std::move(faults)) {}
  std::string name() const override { return fake_.name(); }
  EdfaStatus status() const override { return fake_.status(); }
  bool configure(const SystemConfig& c, std::string& e) override { return fake_.configure(c,e); }
  bool connect(std::string& e) override {
    if (faults_->fail_connect.exchange(false)) { e = "Injected connect failure"; return false; }
    return fake_.connect(e);
  }
  void disconnect() override { fake_.disconnect(); }
  bool pollStatus(std::string& e) override { return fake_.pollStatus(e); }
  bool setControlMode(EdfaControlMode m, std::string& e) override { return fake_.setControlMode(m,e); }
  bool setOutputSetpoint(const OpticalPowerSetpoint& p, std::string& e) override { return fake_.setOutputSetpoint(p,e); }
  bool setOutputEnabled(bool value, std::string& e) override {
    if (!value && faults_->fail_off.exchange(false)) { e="Injected off ACK failure"; return false; }
    const auto success = fake_.setOutputEnabled(value,e); if (success) faults_->output = value; return success;
  }
  bool resetAlarm(std::string& e) override { return fake_.resetAlarm(e); }
  bool emergencyOff(std::string& e) override { faults_->output = false; return fake_.emergencyOff(e); }
 private:
  FakeEdfaController fake_;
  std::shared_ptr<Faults> faults_;
};
class Mcu final : public IMcuController {
 public:
  explicit Mcu(std::shared_ptr<Faults> faults) : faults_(std::move(faults)) {}
  std::string name() const override { return fake_.name(); }
  McuStatus status() const override { return polygon_ ? polygon_status_ : fake_.status(); }
  bool configure(const SystemConfig& c, std::string& e) override {
    polygon_ = c.mcu.scanner_type == ScannerType::Polygon;
    if (!polygon_) return fake_.configure(c,e);
    faults_->polygon_records = c.digitizer.records_per_buffer;
    enabled_ = c.mcu.enabled; polygon_status_ = {};
    polygon_status_.trigger_delay_us = polygon_status_.requested_trigger_delay_us = c.mcu.polygon_delay_us;
    polygon_status_.frame_time_ms = 2500.0; polygon_status_.sos_per_slot = 25;
    polygon_status_.y_amplitude_supported = faults_->polygon_y_supported;
    if (polygon_status_.y_amplitude_supported) {
      polygon_status_.y_amplitude_max_pm = 1000;
      polygon_status_.y_amplitude_pm = polygon_status_.requested_y_amplitude_pm = faults_->polygon_connect_y_amplitude;
    }
    e.clear(); return true;
  }
  bool connect(std::string& e) override {
    if (!polygon_) return fake_.connect(e);
    polygon_status_.device.connected = enabled_; polygon_status_.device.ready = true;
    if (const auto observed = faults_->polygon_connect_delay.load(); observed != 0)
      polygon_status_.trigger_delay_us = polygon_status_.requested_trigger_delay_us = observed;
    e.clear(); return true;
  }
  void disconnect() override {
    if (!polygon_) fake_.disconnect();
    else polygon_status_ = {};
  }
  bool uploadWaveform(const std::vector<McuWaveformFrame>& frames, std::string& error,
      const McuUploadProgressCallback& progress, const CancellationCheck& cancelled) override {
    faults_->uploading = true;
    while (faults_->hold_upload && !isCancelled(cancelled)) { std::this_thread::sleep_for(1ms); }
    faults_->uploading = false;
    return fake_.uploadWaveform(frames,error,progress,cancelled);
  }
  McuWaveformSnapshotPtr loadedWaveform() const override { return fake_.loadedWaveform(); }
  bool startScan(std::string& e) override {
    if (!polygon_) return fake_.startScan(e);
    polygon_status_.scan_enabled = polygon_status_.device.running = true; e.clear(); return true;
  }
  bool stopScan(std::string& e) override {
    if (!polygon_) return fake_.stopScan(e);
    std::this_thread::sleep_for(std::chrono::milliseconds(faults_->polygon_stop_delay_ms.load()));
    polygon_status_.scan_enabled = polygon_status_.device.running = false; e.clear(); return true;
  }
  bool emergencyStop(std::string& e) override { return stopScan(e); }
  bool pollStatus(std::string& e) override {
    if (!polygon_ && faults_->waveform_fault.load()) {
      e = "ERR:PLAYBACK_OVERRUN"; return false;
    }
    if (polygon_ && faults_->polygon_fault.load()) {
      polygon_status_.device.ready = false; e = "Injected Polygon SOS fault"; return false;
    }
    e.clear(); return true;
  }
  bool clearFault(std::string& e) override {
    faults_->polygon_fault = false; polygon_status_.device.ready = true; e.clear(); return true;
  }
  bool setTriggerDelay(std::uint32_t delay_us, std::string& e) override {
    if (!polygon_) { e = "Wrong scanner"; return false; }
    ++faults_->delay_commands;
    polygon_status_.trigger_delay_us = polygon_status_.requested_trigger_delay_us = delay_us;
    e.clear(); return true;
  }
  bool setYAmplitude(std::uint32_t amplitude_pm, std::string& e) override {
    if (!polygon_ || !polygon_status_.y_amplitude_supported) { e = "YAMP is unsupported"; return false; }
    ++faults_->y_amplitude_commands;
    polygon_status_.y_amplitude_pm = polygon_status_.requested_y_amplitude_pm = amplitude_pm;
    e.clear(); return true;
  }
 private:
  FakeMcuController fake_;
  bool polygon_ = false, enabled_ = false;
  McuStatus polygon_status_;
  std::shared_ptr<Faults> faults_;
};
class FailedStorage final : public IStorageService {
 public:
  bool start(const WriterOpenOptions&, std::string& e) override { e.clear(); return true; }
  EnqueueResult enqueueRawBatch(RawFrameBatchPtr, std::string&) override { return EnqueueResult::Accepted; }
  EnqueueResult enqueueRaw(RawFramePtr, std::string&) override { return EnqueueResult::Accepted; }
  EnqueueResult enqueuePointCloud(std::shared_ptr<const PointCloudSnapshot>, std::string&) override { return EnqueueResult::Accepted; }
  EnqueueResult enqueueProcessingEvent(ProcessingConfigEvent, std::string&) override { return EnqueueResult::Accepted; }
  void requestStop(std::string, bool) override {}
  bool waitUntilStopped(std::string& e) override { e = "Injected finalize failure"; return false; }
  StorageStatus status() const override { return {}; }
};
RuntimeDependencies dependencies(const std::shared_ptr<Faults>& faults, bool fail_storage) {
  RuntimeDependencies result;
  result.adapters = [faults](AcquisitionSource source) {
    ++faults->adapter_calls;
    std::unique_ptr<IDigitizer> digitizer;
    if (source==AcquisitionSource::Replay) digitizer=std::make_unique<ReplayDigitizer>();
    else digitizer=std::make_unique<FakeDigitizer>();
    return RuntimeAdapters{std::move(digitizer), std::make_unique<Edfa>(faults),
      std::make_unique<Mcu>(faults), "Test adapters"};
  };
  if (fail_storage) result.storage = [] { return std::make_unique<FailedStorage>(); };
  return result;
}
struct Harness {
  std::shared_ptr<Faults> faults = std::make_shared<Faults>();
  ApplicationController app;
  RuntimeStatus status;
  QString failed, completed, detail;
  std::uint64_t waveform_updates = 0, cloud_updates = 0;
  explicit Harness(bool storage = false) : app("Test", dependencies(faults, storage)) {
    QObject::connect(&app,&ApplicationController::statusChanged,[this](RuntimeStatus s) { status = std::move(s); });
    QObject::connect(&app,&ApplicationController::commandFailed,[this](QString c, QString d) { failed=c; detail=d; });
    QObject::connect(&app,&ApplicationController::commandCompleted,[this](QString c, QString) { completed=c; });
    QObject::connect(&app,&ApplicationController::waveformReady,[this](WaveformSnapshotPtr) { ++waveform_updates; });
    QObject::connect(&app,&ApplicationController::pointCloudReady,[this](PointCloudSnapshotPtr) { ++cloud_updates; });
  }
  void clear() { failed.clear(); completed.clear(); detail.clear(); }
};
SystemConfig config() {
  SystemConfig c;
  c.processing.fft_backend = FftwBackend::available() ? FftBackendKind::Fftw : FftBackendKind::Cuda;
  c.digitizer.records_per_buffer = c.digitizer.a_scan_count = c.scan.x_pixel_count = 4;
  c.digitizer.b_scan_count = c.scan.y_line_count = 2;
  return c;
}
void testLifecycle() {
  Harness h;
  auto c = config(); h.faults->fail_connect = true;
  h.app.connectSystem(c);
  expect(until([&] { return h.failed == "Connect"; }), "Connection failure is reported");
  h.clear(); h.app.connectSystem(c);
  expect(until([&] { return h.status.connected; }), "Connection recovers through actual runtime");
  auto invalid = c; invalid.digitizer.records_per_buffer = 0;
  const auto revision = h.status.config_revision;
  h.app.applyConfig(invalid);
  expect(until([&] { return h.failed == "Apply configuration"; }), "Invalid Apply rejected");
  expect(h.status.connected && h.status.config_revision == revision, "Invalid Apply preserves connected setup");
  for (int i=0;i<2;++i) {
    h.clear(); h.app.startSystem();
    expect(until([&] { return h.status.running; }), "Runtime Start succeeds");
    h.app.stopSystem();
    expect(until([&] { return h.completed == "Stop"; }), "Runtime Stop succeeds");
    expect(h.failed.isEmpty(), "Normal stop has no failure");
  }
}
void testSlowStopKeepsGuiResponsive() {
  Harness h;
  auto c = config();
  c.mcu.enabled = true; c.mcu.scanner_type = ScannerType::Polygon; c.mcu.port = "SIM_POLYGON";
  c.scan.y_line_count = c.digitizer.b_scan_count = 24;
  h.app.connectSystem(c);
  expect(until([&] { return h.status.connected; }), "Slow Stop fixture connects");
  h.app.startSystem();
  expect(until([&] { return h.status.running; }), "Slow Stop fixture starts");
  h.faults->polygon_stop_delay_ms = 500;
  unsigned beats = 0;
  QTimer heartbeat; heartbeat.setInterval(10);
  QObject::connect(&heartbeat, &QTimer::timeout, [&] { ++beats; });
  bool requested = false;
  QObject::connect(&h.app, &ApplicationController::stopRequested, [&] { requested = true; });
  heartbeat.start(); h.clear(); h.app.stopSystem();
  expect(requested, "Stop is acknowledged to the GUI synchronously before hardware waiting");
  expect(until([&] { return h.status.state == OperationState::Stopping; }), "Hardware-wait stage is visible");
  expect(until([&] { return h.completed == "Stop"; }), "Slow hardware Stop completes");
  expect(beats >= 10 && h.failed.isEmpty(), "GUI heartbeat continues through delayed device Stop without a false failure");
}
void testStopFailure() {
  Harness h(true); auto c=config(); c.storage.processed_enabled=true;
  h.app.connectSystem(c); expect(until([&] { return h.status.connected; }), "Storage fixture connects");
  h.app.startSystem(); expect(until([&] { return h.status.running; }), "Storage fixture starts");
  h.clear(); h.app.stopSystem();
  expect(until([&] { return h.failed == "Stop"; }), "Finalize failure reaches Stop signal");
  expect(h.detail.contains("Injected finalize failure") && h.completed != "Stop", "No false Stop success");
}
void testWarmupCancel() {
  Harness h; auto c=config(); c.edfa.mode=EdfaMode::Controlled; c.edfa.port="test"; c.edfa.warmup_delay_ms=10000;
  h.app.connectSystem(c); expect(until([&] { return h.status.connected; }), "Warmup fixture connects");
  h.app.startSystem(); expect(until([&] { return h.faults->output.load(); }), "Warmup reached enabled output");
  h.app.emergencyStop();
  expect(until([&] { return !h.faults->output && h.failed == "Start"; }, 2000), "Stop interrupts ten-second warmup");
}
void testHardwareStopFailure() {
  Harness h; auto c=config(); c.edfa.mode=EdfaMode::Controlled; c.edfa.port="test"; c.edfa.warmup_delay_ms=0;
  h.app.connectSystem(c); expect(until([&] { return h.status.connected; }), "Off failure fixture connects");
  h.app.startSystem(); expect(until([&] { return h.status.running; }), "Off failure fixture starts");
  h.clear(); h.faults->fail_off=true; h.app.stopSystem();
  expect(until([&] { return h.failed=="Stop"; }), "Unconfirmed device off reaches Stop failure");
  expect(h.detail.contains("Injected off ACK failure") && h.completed!="Stop",
         "Unconfirmed hardware output is never reported as clean Stop");
}
void testNaturalReplayEnd() {
  auto c=config();
  const auto directory=std::filesystem::temp_directory_path() / ("fmcw_runtime_eof_"+
      std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  WriterOpenOptions options;
  options.session_directory=directory; options.file_stem="eof";
  options.preallocate_raw_parts=false; options.minimum_free_space_bytes=0;
  options.raw_stream.format_version=kRawFrameBatchFormatVersion;
  options.raw_stream.record_length=c.digitizer.sample_point;
  options.raw_stream.sample_rate_hz=c.digitizer.sample_rate_hz;
  options.raw_stream.records_per_buffer=4;
  options.session.config_snapshot_yaml=ConfigProfileCodec::toYaml(c);
  std::string error;
  BinaryRawFrameWriter writer;
  expect(writer.open(options,error), "EOF recording opens");
  FakeDigitizer source;
  expect(source.configure(c,error)&&source.connect(error)&&source.start(error), "EOF data source starts");
  for (int i=0;i<4;++i) {
    MutableRawFrameBatchPtr batch;
    expect(source.waitForBatch(batch,100ms,error)==FrameWaitResult::FrameReady &&
           writer.writeBatch(*batch,error), "EOF fixture writes batch");
  }
  source.stop(error);
  expect(writer.finalize({0,"fixture complete",true},error), "EOF fixture finalizes");
  {
    Harness h;
    c.runtime.acquisition_source=AcquisitionSource::Replay;
    c.runtime.replay_file=(directory/"eof.raw.0000.bin").string();
    h.app.connectSystem(c); expect(until([&] { return h.status.connected; }), "EOF runtime connects");
    h.app.startSystem();
    expect(until([&] { return h.status.frames_processed==16 && !h.status.running; }),
           "Natural EOF drains all records through the actual runtime");
    expect(h.failed.isEmpty(), "Natural EOF is not reported as a failure");
  }
  std::error_code cleanup;
  std::filesystem::remove_all(directory,cleanup);
  expect(!cleanup, "EOF fixture released all file handles");
}
void testUploadAndRetention() {
  Harness h; auto c=config(); c.mcu.enabled=true; c.mcu.port="test";
  c.mcu.waveform_source=McuWaveformSource::GeneratedRaster;
  h.app.connectSystem(c); expect(until([&] { return h.status.connected; }), "MCU fixture connects");
  h.faults->hold_upload=true; h.app.uploadMcuWaveform();
  expect(until([&] { return h.faults->uploading.load(); }), "Upload is in progress");
  h.app.startSystem(); expect(h.failed=="Start", "Start is rejected immediately during upload");
  h.app.stopSystem(); expect(until([&] { return !h.faults->uploading && h.failed=="MCU waveform"; }), "Stop cancels upload");
  h.faults->hold_upload=false; h.clear(); h.app.uploadMcuWaveform();
  expect(until([&] { return h.completed=="MCU waveform"; }), "New upload succeeds after cancellation");
  c.processing.peak_threshold_db=-50; h.clear(); h.app.applyConfig(c);
  expect(until([&] { return h.completed=="Apply configuration"; }), "Non-scanner Apply completes");
  expect(until([&] { return h.status.mcu_waveform_loaded; }), "Waveform is retained by actual runtime");
  h.clear(); h.app.startSystem();
  expect(until([&] { return h.status.running; }), "Waveform monitor fixture starts acquisition");
  h.faults->waveform_fault = true;
  expect(until([&] { return h.failed == "Scanner status" && !h.status.running; }),
         "Waveform playback error must stop acquisition through the shared scanner monitor");
}

void testPolygonLifecycleAndFaultMonitor() {
  Harness h;
  auto c = config();
  h.app.connectSystem(c);
  expect(until([&] { return h.status.connected; }), "Scanner-switch fixture connects in Bypass");
  const auto previous_factories = h.faults->adapter_calls.load();
  c.mcu.enabled = true; c.mcu.scanner_type = ScannerType::Polygon; c.mcu.port = "test";
  c.scan.y_line_count = c.digitizer.b_scan_count = 24;
  h.clear(); h.app.applyConfig(c);
  expect(until([&] { return h.completed == "Apply configuration" && h.status.mcu_ready; }),
         "Changing scanner type applies and reconnects Polygon");
  expect(h.faults->adapter_calls.load() > previous_factories,
         "Changing scanner must recreate adapters even with the same digitizer source");
  expect(!h.status.mcu_waveform_loaded, "Polygon has no uploaded MEMS waveform");
  expect(h.status.mcu_sos_per_slot == 25 && h.status.mcu_frame_time_ms == 2500.0,
         "Runtime must forward slow-profile MCU timing instead of assuming 100 ms");
  const auto adapter_calls = h.faults->adapter_calls.load();
  h.clear(); h.app.setScannerTriggerDelay(650);
  expect(until([&] { return h.completed == "Scanner delay" && h.status.mcu_trigger_delay_us == 650; }),
         "Idle Polygon delay changes without reconnecting");
  h.clear(); h.app.startSystem();
  expect(until([&] { return h.status.running; }), "Runtime Polygon Start must bypass the MEMS upload gate");
  h.clear(); h.app.setScannerTriggerDelay(700);
  expect(until([&] { return h.completed == "Scanner delay" && h.status.mcu_trigger_delay_us == 700; }),
         "Running Polygon accepts a UART delay update");
  expect(h.status.running && h.faults->adapter_calls.load() == adapter_calls,
         "Delay tuning must preserve acquisition and connected adapters");
  const auto sent = h.faults->delay_commands.load();
  h.clear(); h.app.setScannerTriggerDelay(3739);
  expect(until([&] { return h.completed == "Scanner delay" && h.status.mcu_trigger_delay_us == 3739; }),
         "Running delay accepts the MCU endpoint independently of record count");
  expect(h.status.running && h.faults->delay_commands.load() == sent + 1,
         "A valid phase adjustment reaches UART without interrupting acquisition");
  h.faults->polygon_fault = true;
  expect(until([&] { return h.failed == "Scanner status" && !h.status.running; }),
         "Polygon fault monitor must stop acquisition and report the fault");
  h.clear(); h.app.clearScannerFault();
  expect(until([&] { return h.completed == "Clear scanner fault" && h.status.mcu_ready; }),
         "Fault-clear command must recover idle Polygon readiness");
  expect(!h.status.running, "Clearing a scanner fault must not automatically start acquisition");
}

void testPolygonMeasuredDelayAndRecordCount() {
  Harness h;
  h.faults->polygon_y_supported = true;
  auto c = config();
  c.mcu.enabled = true; c.mcu.scanner_type = ScannerType::Polygon; c.mcu.port = "test";
  c.scan.y_line_count = c.digitizer.b_scan_count = 24;
  c.laser.sweep_rate_hz = 200000.0;
  c.digitizer.sample_rate_hz = 1.0e9;
  c.digitizer.records_per_buffer = c.digitizer.a_scan_count = c.scan.x_pixel_count = 798;
  c.digitizer.sample_point = c.digitizer.post_trigger_samples = 4992;
  c.mcu.polygon_delay_us = 3300;
  c.runtime.simulator_realtime_dma = true;
  h.app.connectSystem(c);
  expect(until([&] { return h.status.connected; }), "Measured 798-record/3300-us setup connects");
  const auto adapter_calls = h.faults->adapter_calls.load();
  for (const auto delay : {0U, 3740U}) {
    h.clear(); h.app.setScannerTriggerDelay(delay);
    expect(until([&] { return h.failed == "Scanner delay"; }), "Idle delay keeps MCU range bounds");
  }
  expect(h.faults->delay_commands.load() == 0, "Out-of-range idle tuning must not reach UART");
  h.clear(); h.app.setScannerTriggerDelay(3300);
  // The measured phase is independent of acquisition length, including queued START.
  h.app.startSystem();
  expect(until([&] { return h.status.running; }), "798 records and 3300 us must pass START");
  expect(h.failed.isEmpty() && h.status.mcu_trigger_delay_us == 3300 && h.faults->polygon_records == 798,
         "START must preserve the measured record count and trigger phase");
  h.clear(); h.app.setScannerTriggerDelay(3739);
  expect(until([&] { return h.completed == "Scanner delay" && h.status.mcu_trigger_delay_us == 3739; }),
         "Running 798-record acquisition accepts the full MCU delay range");
  h.clear(); h.app.setScannerTriggerDelay(3300);
  expect(until([&] { return h.completed == "Scanner delay" && h.status.mcu_trigger_delay_us == 3300; }),
         "Running acquisition restores 3300 us without changing records");
  expect(h.status.running && h.faults->polygon_records == 798 && h.faults->adapter_calls.load() == adapter_calls,
         "Phase tuning preserves acquisition length and connected adapters");
  h.clear(); h.app.setScannerYAmplitude(300);
  expect(until([&] { return h.completed == "Scanner Y range" && h.status.mcu_y_amplitude_pm == 300; }),
         "Running acquisition accepts the Python YAMP range command");
  const auto y_commands = h.faults->y_amplitude_commands.load();
  h.clear(); h.app.setScannerYAmplitude(1001);
  expect(until([&] { return h.failed == "Scanner Y range"; }) && h.faults->y_amplitude_commands == y_commands &&
         h.status.running && h.faults->polygon_records == 798 && h.status.mcu_trigger_delay_us == 3300,
         "Invalid Y ranges reach no UART and preserve the existing acquisition settings");
  h.clear(); h.app.stopSystem();
  const bool stopped = until([&] { return h.completed == "Stop" && !h.status.running; });
  if (!stopped) std::cerr << "Measured fixture Stop: " << h.failed.toStdString() << ": " << h.detail.toStdString() << '\n';
  expect(stopped, "Measured phase fixture stops");
}

void testPolygonRecordingDelayLock() {
  Harness h;
  auto c = config();
  c.mcu.enabled = true; c.mcu.scanner_type = ScannerType::Polygon; c.mcu.port = "test";
  c.scan.y_line_count = c.digitizer.b_scan_count = 24;
  c.storage.raw_enabled = true;
  // The Python tester previously set 3300 us; the host profile still says 500.
  h.faults->polygon_connect_delay = 3300;
  h.faults->polygon_y_supported = true;
  h.faults->polygon_connect_y_amplitude = 300;
  QTemporaryDir directory;
  expect(directory.isValid(), "Recording fixture needs a temporary directory");
  c.storage.output_directory = directory.path().toStdString();
  h.app.connectSystem(c);
  expect(until([&] { return h.status.connected; }), "Recording delay-lock fixture connects");
  expect(h.status.mcu_requested_trigger_delay_us == 3300 && h.faults->delay_commands.load() == 0,
         "Connection must adopt the observed MCU delay without sending the profile default");
  h.app.startSystem();
  expect(until([&] { return h.status.running && h.status.recording; }), "Recording delay-lock fixture records");
  h.clear(); h.app.setScannerTriggerDelay(700);
  expect(until([&] { return h.failed == "Scanner delay"; }), "Recording blocks scanner timing changes");
  expect(h.faults->delay_commands.load() == 0 && h.status.running,
         "Recording lock sends no UART and preserves recording");
  h.clear(); h.app.setScannerYAmplitude(700);
  expect(until([&] { return h.failed == "Scanner Y range"; }) && h.faults->y_amplitude_commands == 0 && h.status.running,
         "Recording must preserve its physical Y-range snapshot and send no YAMP change");
  h.clear(); h.app.stopSystem();
  expect(until([&] { return h.completed == "Stop" && !h.status.running; }), "Recording fixture stops");
  bool snapshot_found = false;
  for (const auto& entry : std::filesystem::recursive_directory_iterator(directory.path().toStdString())) {
    if (entry.path().filename() != "fmcw_lidar.setup.yaml") continue;
    const auto recorded = ConfigProfileCodec::loadLayered({entry.path()});
    expect(recorded.ok() && recorded.config.mcu.polygon_delay_us == 3300 &&
           recorded.config.mcu.polygon_y_amplitude_pm == 300,
           "RAW setup snapshot must contain actual MCU delay and Y range readbacks");
    snapshot_found = true;
  }
  expect(snapshot_found, "Recording must persist the actual MCU delay in its setup snapshot");
}

void testLiveDisplayPacing() {
  Harness h;
  auto c = config();
  // A small 200 Hz DMA workload distinguishes display throttling from acquisition pacing.
  c.runtime.simulator_realtime_dma = true;
  c.laser.sweep_rate_hz = 800.0;
  h.app.setLivePlotIndex(0);
  h.app.connectSystem(c);
  expect(until([&] { return h.status.connected; }), "Display pacing fixture connects");
  h.app.startSystem();
  expect(until([&] { return h.status.running && h.waveform_updates > 0; }), "Display pacing fixture starts");
  const auto adapter_calls = h.faults->adapter_calls.load();
  const auto config_revision = h.status.config_revision;
  const auto processing_revision = h.status.processing_revision;
  const auto observe = [](int milliseconds) {
    QElapsedTimer elapsed; elapsed.start();
    until([&] { return elapsed.elapsed() >= milliseconds; }, milliseconds + 1000);
  };
  const auto change_rates = [&](double plot_hz, double cloud_hz) {
    h.clear();
    h.app.setDisplayUpdateRates(plot_hz, cloud_hz);
    expect(until([&] {
      return h.completed == "Display update" && h.status.plot_update_hz == plot_hz &&
             h.status.point_cloud_update_hz == cloud_hz;
    }), "Display update ACK exposes the applied refresh rates");
  };

  change_rates(5.0, 10.0);
  auto before = h.waveform_updates;
  auto batches_before = h.status.acquisition_batches_delivered;
  observe(1100);
  const auto slow_updates = h.waveform_updates - before;
  expect(slow_updates >= 4 && slow_updates <= 7, "5 Hz display delivers about five snapshots per second");
  expect(h.status.acquisition_batches_delivered > batches_before + 60,
         "Slow display retains the full DMA acquisition workload");

  change_rates(20.0, 10.0);
  before = h.waveform_updates;
  batches_before = h.status.acquisition_batches_delivered;
  observe(1100);
  const auto fast_updates = h.waveform_updates - before;
  expect(fast_updates >= 17 && fast_updates <= 25 && fast_updates >= slow_updates * 2,
         "20 Hz live update changes display cadence without restarting the session");
  expect(h.status.acquisition_batches_delivered > batches_before + 60,
         "Faster display preserves continuous DMA delivery");

  change_rates(1.0, 10.0);
  const auto clouds_before = h.cloud_updates;
  h.app.setLivePlotIndex(5);
  expect(until([&] { return h.cloud_updates > clouds_before; }, 200),
         "Switching graph tabs immediately displays the latest available snapshot");
  before = h.cloud_updates;
  observe(1100);
  const auto cloud_updates = h.cloud_updates - before;
  expect(cloud_updates >= 8 && cloud_updates <= 13,
         "10 Hz point clouds remain independent of the 1 Hz line-plot refresh");
  const auto waveforms_before = h.waveform_updates;
  h.app.setLivePlotIndex(0);
  expect(until([&] { return h.waveform_updates > waveforms_before; }, 200),
         "Returning to a slow graph bypasses its deadline once for immediate display");

  for (const auto& invalid : {std::pair<double, double>{0.0, 10.0}, {61.0, 10.0},
                            {5.0, 0.0}, {5.0, 31.0},
                            {std::numeric_limits<double>::quiet_NaN(), 10.0},
                            {5.0, std::numeric_limits<double>::infinity()}}) {
    h.clear();
    h.app.setDisplayUpdateRates(invalid.first, invalid.second);
    expect(until([&] { return h.failed == "Display update"; }), "Invalid refresh rates are rejected");
    expect(h.status.running && h.status.plot_update_hz == 1.0 && h.status.point_cloud_update_hz == 10.0,
           "Invalid refresh rates preserve the active session and display settings");
  }
  expect(h.faults->adapter_calls.load() == adapter_calls && h.status.config_revision == config_revision &&
         h.status.processing_revision == processing_revision,
         "Display updates leave adapters and acquisition/processing revisions unchanged");
  h.clear(); h.app.stopSystem();
  expect(until([&] { return h.completed == "Stop" && !h.status.running; }), "Display pacing fixture stops");
}
}
int main(int argc, char** argv) {
  QCoreApplication app(argc,argv);
  if (!FftwBackend::available() && !CudaFftBackend::available()) return 77;
  testLifecycle(); testSlowStopKeepsGuiResponsive(); testStopFailure(); testWarmupCancel(); testHardwareStopFailure(); testUploadAndRetention();
  testNaturalReplayEnd();
  testPolygonLifecycleAndFaultMonitor();
  testPolygonMeasuredDelayAndRecordCount();
  testPolygonRecordingDelayLock();
  testLiveDisplayPacing();
  return failures ? 1 : 0;
}
