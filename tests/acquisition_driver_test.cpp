#include "core/acquisition/acquisition_session.h"
#include "core/acquisition/continuous_acquisition_worker.h"
#include "core/devices/digitizer_capabilities.h"
#include "core/acquisition/raw_frame_batch_pool.h"
#include "core/types/scan_trajectory.h"
#include "drivers/alazar/alazar_digitizer.h"
#include "drivers/alazar/alazar_sample_conversion.h"
#include "drivers/edfa/edfa_protocol.h"
#include "drivers/edfa/edfa_serial_controller.h"
#include "drivers/mcu/mcu_protocol.h"
#include "drivers/mcu/mcu_serial_controller.h"
#include "drivers/runtime_adapter_factory.h"
#include "drivers/serial/serial_transport.h"
#include "drivers/simulator/fake_digitizer.h"
#include "drivers/simulator/fake_edfa.h"
#include "drivers/simulator/fake_mcu.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cmath>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

int failures = 0;

void expect(bool condition, const std::string& message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    ++failures;
  }
}

std::uint8_t sum(const std::vector<std::uint8_t>& bytes) {
  std::uint32_t value = 0;
  for (const auto byte : bytes) {
    value += byte;
  }
  return static_cast<std::uint8_t>(value & 0xFFU);
}

std::vector<std::uint8_t> edfaResponse(std::uint8_t address, const std::vector<std::uint8_t>& data) {
  std::vector<std::uint8_t> bytes{0xED, 0xFA, static_cast<std::uint8_t>(data.size() + 2U), address};
  bytes.insert(bytes.end(), data.begin(), data.end());
  bytes.push_back(sum(bytes));
  return bytes;
}

class ScriptedSerialTransport final : public fmcw::ISerialTransport {
 public:
  bool open(const fmcw::SerialSettings& settings, std::string& error) override {
    open_ = !settings.port.empty();
    error = open_ ? std::string{} : "missing scripted port";
    return open_;
  }

  void close() override { open_ = false; }

  bool isOpen() const override { return open_; }

  bool purge(std::string& error) override {
    bytes_.clear();
    lines_.clear();
    error.clear();
    return open_;
  }

  bool write(const std::vector<std::uint8_t>& data, std::string& error) override {
    if (!open_ || data.empty()) {
      error = "scripted transport is closed or received empty write";
      return false;
    }
    if (data[0] == 0xEF) {
      scriptEdfa(data);
    } else {
      scriptMcu(std::string(data.begin(), data.end()));
    }
    error.clear();
    return true;
  }

  bool readExact(std::size_t byte_count, std::vector<std::uint8_t>& data,
                 std::chrono::milliseconds, std::string& error) override {
    if (bytes_.empty() && byte_count == 1U && !lines_.empty()) {
      const auto reply = lines_.front() + "\n";
      lines_.pop_front();
      bytes_.insert(bytes_.end(), reply.begin(), reply.end());
    }
    if (bytes_.size() < byte_count) {
      error = "scripted binary response exhausted";
      return false;
    }
    data.clear();
    for (std::size_t index = 0; index < byte_count; ++index) {
      data.push_back(bytes_.front());
      bytes_.pop_front();
    }
    error.clear();
    return true;
  }

  bool readLine(std::string& line, std::chrono::milliseconds, std::string& error) override {
    if (lines_.empty()) {
      error = "scripted line response exhausted";
      return false;
    }
    line = lines_.front();
    lines_.pop_front();
    error.clear();
    return true;
  }

 private:
  void queueBytes(const std::vector<std::uint8_t>& bytes) {
    bytes_.insert(bytes_.end(), bytes.begin(), bytes.end());
  }

  void scriptEdfa(const std::vector<std::uint8_t>& command) {
    const auto address = command.at(3);
    if (address == 0x00) {
      queueBytes(edfaResponse(0x00, {0x03, 0xE8, 0x00, 0x00, 0x17, 0x70,
                                     0x23, 0x28, 0x00, 0x00, 0x00, 0x00}));
    } else if (address == 0x03) {
      queueBytes(edfaResponse(0x03, {0x23, 0x27}));
    } else if (address == 0x05) {
      queueBytes(edfaResponse(0x05, {0x00}));
    } else if (address == 0x25) {
      queueBytes(edfaResponse(0x25, {0x00}));
    } else if (address == 0x06) {
      queueBytes(edfaResponse(0x05, {command.at(4)}));
    } else if (address == 0x04) {
      queueBytes(edfaResponse(0x03, {command.at(4), command.at(5)}));
    } else if (address == 0x26) {
      queueBytes(edfaResponse(0x25, {command.at(4)}));
    }
  }

  void scriptMcu(const std::string& command) {
    if (command == "CLR\n") {
      data_count_ = 0;
      lines_.push_back("ACK:CLR");
    } else if (command.rfind("DATA,", 0) == 0) {
      ++data_count_;
    } else if (command == "LOAD_DONE\n") {
      lines_.push_back("ACK:LOAD_DONE," + std::to_string(data_count_));
    } else if (command == "START\n") {
      lines_.push_back("ACK:START");
    } else if (command == "STOP\n") {
      lines_.push_back("ACK:STOP," + std::to_string(data_count_));
    } else if (command == "MODE WAVEFORM\n") {
      lines_.push_back("ERR:UNKNOWN_CMD:MODE WAVEFORM");
    }
  }

  bool open_ = false;
  std::uint32_t data_count_ = 0;
  std::deque<std::uint8_t> bytes_;
  std::deque<std::string> lines_;
};

class OrderedDigitizer final : public fmcw::IDigitizer {
 public:
  explicit OrderedDigitizer(std::vector<std::string>& events) : events_(events) {}

  std::string name() const override { return "ordered digitizer"; }
  fmcw::DigitizerTelemetry telemetry() const override { return telemetry_; }
  bool configure(const fmcw::SystemConfig&, std::string& error) override {
    error.clear();
    return true;
  }
  bool connect(std::string& error) override {
    telemetry_.device.connected = true;
    telemetry_.device.ready = true;
    error.clear();
    return true;
  }
  void disconnect() override { telemetry_.device = {}; }
  bool start(std::string& error) override {
    events_.push_back("digitizer.start");
    telemetry_.device.running = true;
    error.clear();
    return true;
  }
  fmcw::FrameWaitResult waitForBatch(fmcw::MutableRawFrameBatchPtr&,
                                     std::chrono::milliseconds,
                                     std::string& error) override {
    error.clear();
    return fmcw::FrameWaitResult::Timeout;
  }
  fmcw::FrameWaitResult waitForFrame(fmcw::RawFrame&, std::chrono::milliseconds,
                                     std::string& error) override {
    error.clear();
    return fmcw::FrameWaitResult::Timeout;
  }
  bool abort(std::string& error) override {
    events_.push_back("digitizer.abort");
    telemetry_.device.running = false;
    error.clear();
    return true;
  }
  bool stop(std::string& error) override {
    events_.push_back("digitizer.stop");
    telemetry_.device.running = false;
    error.clear();
    return true;
  }

 private:
  std::vector<std::string>& events_;
  fmcw::DigitizerTelemetry telemetry_;
};

class OrderedEdfa final : public fmcw::IEdfaController {
 public:
  explicit OrderedEdfa(std::vector<std::string>& events) : events_(events) {}

  std::string name() const override { return "ordered EDFA"; }
  fmcw::EdfaStatus status() const override { return status_; }
  bool configure(const fmcw::SystemConfig& config, std::string& error) override {
    status_.mode = config.edfa.mode;
    status_.bypassed = config.edfa.mode == fmcw::EdfaMode::None;
    error.clear();
    return true;
  }
  bool connect(std::string& error) override {
    status_.device.connected = true;
    status_.device.ready = true;
    error.clear();
    return true;
  }
  void disconnect() override { status_.device = {}; }
  bool setControlMode(fmcw::EdfaControlMode mode, std::string& error) override {
    status_.control_mode = mode;
    error.clear();
    return true;
  }
  bool setOutputSetpoint(const fmcw::OpticalPowerSetpoint& setpoint,
                         std::string& error) override {
    status_.setpoint = setpoint;
    error.clear();
    return true;
  }
  bool setOutputEnabled(bool enabled, std::string& error) override {
    events_.push_back(enabled ? "edfa.on" : "edfa.off");
    status_.output_enabled = enabled;
    error.clear();
    return true;
  }
  bool resetAlarm(std::string& error) override {
    error.clear();
    return true;
  }
  bool emergencyOff(std::string& error) override {
    events_.push_back("edfa.emergency_off");
    status_.output_enabled = false;
    error.clear();
    return true;
  }

 private:
  std::vector<std::string>& events_;
  fmcw::EdfaStatus status_;
};

class OrderedMcu final : public fmcw::IMcuController {
 public:
  explicit OrderedMcu(std::vector<std::string>& events) : events_(events) {}

  std::string name() const override { return "ordered MCU"; }
  fmcw::McuStatus status() const override { return status_; }
  bool configure(const fmcw::SystemConfig&, std::string& error) override {
    error.clear();
    return true;
  }
  bool connect(std::string& error) override {
    status_.device.connected = true;
    status_.device.ready = true;
    error.clear();
    return true;
  }
  void disconnect() override { status_.device = {}; }
  bool uploadWaveform(const std::vector<fmcw::McuWaveformFrame>& frames,
                      std::string& error,
                      const fmcw::McuUploadProgressCallback& progress = {},
                      const fmcw::CancellationCheck& cancelled = {}) override {
    if (fmcw::isCancelled(cancelled)) { error = "cancelled"; return false; }
    status_.waveform_points = static_cast<std::uint32_t>(frames.size());
    loaded_waveform_ = fmcw::McuProtocol::snapshotForUploadedWaveform(frames, 100000.0);
    if (progress) {
      const auto count = static_cast<std::uint32_t>(frames.size());
      progress({fmcw::McuUploadStage::Complete, count, count, "ACK:LOAD_DONE"});
    }
    error.clear();
    return true;
  }
  fmcw::McuWaveformSnapshotPtr loadedWaveform() const override { return loaded_waveform_; }
  bool startScan(std::string& error) override {
    events_.push_back("mcu.start");
    status_.scan_enabled = true;
    error.clear();
    return true;
  }
  bool stopScan(std::string& error) override {
    events_.push_back("mcu.stop");
    status_.scan_enabled = false;
    error.clear();
    return true;
  }
  bool emergencyStop(std::string& error) override {
    events_.push_back("mcu.emergency_stop");
    status_.scan_enabled = false;
    error.clear();
    return true;
  }

 private:
  std::vector<std::string>& events_;
  fmcw::McuStatus status_;
  fmcw::McuWaveformSnapshotPtr loaded_waveform_;
};

void testMcuProtocol() {
  const fmcw::McuWaveformFrame frame{1, 2, 3, 4, true};
  expect(fmcw::McuProtocol::clearCommand() == "CLR\n", "MCU clear command matches firmware");
  expect(fmcw::McuProtocol::dataCommand(frame) == "DATA,1,2,3,4,255\n",
         "MCU DATA command drives the firmware trigger output high");
  const auto loaded = fmcw::McuProtocol::parseResponse("ACK:LOAD_DONE,25");
  expect(loaded.acknowledged && loaded.code == "LOAD_DONE" && loaded.has_count && loaded.count == 25,
         "MCU LOAD_DONE count is parsed");
  const auto stopped = fmcw::McuProtocol::parseResponse("ACK:STOP,25");
  expect(stopped.acknowledged && stopped.code == "STOP" && stopped.has_count && stopped.count == 25,
         "MCU STOP acknowledgement confirms the retained waveform count");
  expect(fmcw::McuProtocol::parseResponse("ERR:BUFFER_FULL").error, "MCU error response is recognized");

  fmcw::SystemConfig raster;
  raster.digitizer.records_per_buffer = 4;
  raster.digitizer.a_scan_count = 4;
  raster.scan.x_pixel_count = 4;
  raster.scan.y_line_count = 3;
  raster.digitizer.b_scan_count = 3;
  raster.scan.bidirectional = true;
  std::string waveform_error;
  const auto waveform = fmcw::McuProtocol::buildFullFrameWaveform(raster, waveform_error);
  expect(waveform.size() == 12, "MCU waveform contains one complete 4 by 3 raster frame");
  expect(waveform[0].trigger && waveform[4].trigger && waveform[8].trigger,
         "MCU waveform emits one marker at each B-scan boundary");
  expect(!waveform[1].trigger && !waveform[3].trigger && !waveform[5].trigger,
         "MCU waveform does not hold the marker across a B-scan");
  expect(waveform[0].a < waveform[3].a && waveform[4].a > waveform[7].a,
         "bidirectional raster reverses the X waveform on alternating B-scans");
  expect(waveform.front().command_y == 1.0F && waveform.back().command_y == -1.0F,
         "generated raster commands the slow axis from top to bottom");

  raster.mcu.waveform_source = fmcw::McuWaveformSource::GeneratedRaster;
  raster.scan.trigger_shift_samples = -1;
  fmcw::McuWaveformInfo advanced_info;
  const auto advanced = fmcw::McuProtocol::buildConfiguredWaveform(
      raster, advanced_info, waveform_error);
  expect(waveform_error.empty() && advanced.size() == waveform.size() &&
             advanced[3].trigger && advanced[7].trigger && advanced[11].trigger &&
             !advanced[0].trigger && advanced_info.trigger_shift_samples == -1 &&
             advanced_info.marker_rising_edges == 3U,
         "negative B-trigger offset advances every marker within the repeating waveform");
  const bool advanced_dac_unchanged = std::equal(
      advanced.begin(), advanced.end(), waveform.begin(),
      [](const fmcw::McuWaveformFrame& shifted, const fmcw::McuWaveformFrame& original) {
        return shifted.a == original.a && shifted.b == original.b &&
            shifted.c == original.c && shifted.d == original.d;
      });
  expect(advanced_dac_unchanged,
         "B-trigger offset never shifts or modifies the X/Y DAC waveform");
  const auto shifted_snapshot = fmcw::McuProtocol::snapshotForUploadedWaveform(
      advanced, advanced_info.output_sample_rate_hz);
  expect(shifted_snapshot && shifted_snapshot->logical_marker_indices.front() == 0U &&
             shifted_snapshot->emitted_marker_indices.front() == 3U,
         "trigger compensation keeps the logical coordinate anchor separate from the emitted marker");

  raster.scan.trigger_shift_samples = 1;
  fmcw::McuWaveformInfo delayed_info;
  const auto delayed = fmcw::McuProtocol::buildConfiguredWaveform(
      raster, delayed_info, waveform_error);
  expect(waveform_error.empty() && delayed.size() == waveform.size() &&
             delayed[1].trigger && delayed[5].trigger && delayed[9].trigger &&
             !delayed[0].trigger && delayed_info.trigger_shift_samples == 1 &&
             delayed_info.marker_rising_edges == 3U,
         "positive B-trigger offset delays every marker without changing the edge count");

  const std::filesystem::path source_root = FMCW_TEST_SOURCE_DIR;
  const auto legacy_path = source_root / "config" / "waveforms" / "mems_xym_100ksps.txt";
  fmcw::McuWaveformInfo legacy_info;
  const auto legacy_waveform = fmcw::McuProtocol::loadLegacyXymWaveform(
      legacy_path.string(), legacy_info, waveform_error);
  expect(waveform_error.empty() && legacy_waveform.size() == 10388U,
         "active legacy X/Y/M waveform parses all 10388 source points");
  expect(legacy_info.source_sample_rate_hz == 100000.0 &&
             legacy_info.output_sample_rate_hz == 100000.0 && !legacy_info.resampled,
         "100 kS/s source waveform passes through without interpolation");
  expect(legacy_info.marker_rising_edges == 12U,
         "legacy M values produce the expected 12 B-trigger rising edges");
  expect(!legacy_waveform.empty() && legacy_waveform.front().a == legacy_waveform.front().b &&
             legacy_waveform.front().c == legacy_waveform.front().d,
         "zero X/Y input maps to balanced differential DAC pairs");

  std::ifstream legacy_input(legacy_path, std::ios::binary);
  const std::string legacy_contents{std::istreambuf_iterator<char>(legacy_input),
                                    std::istreambuf_iterator<char>()};
  raster.mcu.waveform_source = fmcw::McuWaveformSource::LegacyXymFile;
  raster.mcu.waveform_file = legacy_path.string();
  raster.scan.trigger_shift_samples = -80;
  fmcw::McuWaveformInfo path_configured_info;
  fmcw::McuWaveformInfo snapshot_configured_info;
  const auto path_configured = fmcw::McuProtocol::buildConfiguredWaveform(
      raster, path_configured_info, waveform_error);
  const auto snapshot_configured = fmcw::McuProtocol::buildConfiguredLegacyXymWaveform(
      raster, legacy_contents, snapshot_configured_info, waveform_error);
  const bool snapshot_matches_path = path_configured.size() == snapshot_configured.size() &&
      std::equal(path_configured.begin(), path_configured.end(), snapshot_configured.begin(),
                 [](const fmcw::McuWaveformFrame& left,
                    const fmcw::McuWaveformFrame& right) {
                   return left.a == right.a && left.b == right.b &&
                       left.c == right.c && left.d == right.d &&
                       left.trigger == right.trigger &&
                       left.command_x == right.command_x &&
                       left.command_y == right.command_y &&
                       left.logical_trigger == right.logical_trigger;
                 });
  expect(legacy_input && !legacy_contents.empty() && waveform_error.empty() &&
             snapshot_matches_path &&
             snapshot_configured_info.trigger_shift_samples ==
                 path_configured_info.trigger_shift_samples,
         "an in-memory legacy waveform snapshot produces the exact uploaded command sequence");

  const auto active_snapshot = fmcw::McuProtocol::snapshotForUploadedWaveform(
      legacy_waveform, legacy_info.output_sample_rate_hz);
  fmcw::SystemConfig active_config;
  active_config.laser.sweep_rate_hz = 200000.0;
  active_config.digitizer.records_per_buffer = 998U;
  active_config.scan.x_pixel_count = 998U;
  active_config.scan.y_line_count = 12U;
  active_config.digitizer.b_scan_count = 12U;
  active_config.scan.x_start_deg = -9.0;
  active_config.scan.x_end_deg = 9.0;
  active_config.scan.y_start_deg = -4.0;
  active_config.scan.y_end_deg = 4.0;
  active_config.scan.bidirectional = true;
  fmcw::TrajectoryLineContext first_line;
  fmcw::TrajectoryLineContext second_line;
  expect(active_snapshot &&
             fmcw::prepareTrajectoryLine(active_config, *active_snapshot, 0U, 998U, first_line) &&
             fmcw::prepareTrajectoryLine(active_config, *active_snapshot, 1U, 998U, second_line) &&
             first_line.fast_axis == fmcw::ScanAxis::Y &&
             first_line.direction == fmcw::ScanDirection::Increasing &&
             second_line.fast_axis == fmcw::ScanAxis::Y &&
             second_line.direction == fmcw::ScanDirection::Decreasing,
         "operator-enabled vector parity alternates the active Y-fast asset line order");
  fmcw::ScanPosition active_first;
  fmcw::ScanPosition active_last;
  expect(active_snapshot &&
             fmcw::mapTrajectoryRecord(active_config, *active_snapshot, first_line, 0U, active_first) &&
             fmcw::mapTrajectoryRecord(active_config, *active_snapshot, first_line, 997U, active_last) &&
             active_first.x_index == 0U && active_last.x_index == 997U &&
             std::abs(active_first.x_angle_deg + 9.0F) < 1.0e-5F &&
             std::abs(active_last.x_angle_deg - 9.0F) < 1.0e-5F &&
             std::abs(active_first.y_angle_deg - 4.0F) < 1.0e-5F,
         "the first acquired vector line maps to the top elevation limit");
  expect(active_snapshot &&
             active_first.trajectory_sample_index < active_snapshot->frames.size() &&
             active_first.x_command ==
                 active_snapshot->frames[active_first.trajectory_sample_index].command_x &&
             active_first.y_command ==
                 active_snapshot->frames[active_first.trajectory_sample_index].command_y,
         "active vector mapping preserves source X/Y commands as trajectory provenance");
}

void testVectorTrajectoryMapping() {
  std::vector<fmcw::McuWaveformFrame> frames;
  const auto append = [&frames](float x, float y, bool marker) {
    fmcw::McuWaveformFrame frame;
    frame.command_x = x;
    frame.command_y = y;
    frame.trigger = marker;
    frame.logical_trigger = marker;
    frames.push_back(frame);
  };
  append(-1.0F, -1.0F, true);
  append(-1.0F / 3.0F, -1.0F, false);
  append(1.0F / 3.0F, -1.0F, false);
  append(1.0F, -1.0F, false);
  append(1.0F, 1.0F, true);
  append(1.0F / 3.0F, 1.0F, false);
  append(-1.0F / 3.0F, 1.0F, false);
  append(-1.0F, 1.0F, false);

  const auto waveform = fmcw::McuProtocol::snapshotForUploadedWaveform(frames, 100000.0);
  fmcw::SystemConfig config;
  config.laser.sweep_rate_hz = 200000.0;
  config.scan.x_start_deg = -9.0;
  config.scan.x_end_deg = 9.0;
  config.scan.y_start_deg = -4.0;
  config.scan.y_end_deg = 4.0;
  config.scan.y_line_count = 2U;
  config.digitizer.b_scan_count = 2U;
  config.scan.bidirectional = true;
  fmcw::TrajectoryLineContext even_line;
  fmcw::TrajectoryLineContext odd_line;
  expect(waveform && fmcw::prepareTrajectoryLine(config, *waveform, 0U, 8U, even_line) &&
             fmcw::prepareTrajectoryLine(config, *waveform, 1U, 8U, odd_line),
         "vector trajectory prepares one context per M-triggered B-scan");
  expect(even_line.fast_axis == fmcw::ScanAxis::X &&
             even_line.direction == fmcw::ScanDirection::Increasing &&
             odd_line.fast_axis == fmcw::ScanAxis::X &&
             odd_line.direction == fmcw::ScanDirection::Decreasing,
         "operator-enabled vector trajectory reverses odd B-scan lines by parity");

  fmcw::ScanPosition even_first;
  fmcw::ScanPosition even_second;
  fmcw::ScanPosition even_last;
  fmcw::ScanPosition odd_first;
  fmcw::ScanPosition odd_last;
  const bool mapped = fmcw::mapTrajectoryRecord(config, *waveform, even_line, 0U, even_first) &&
      fmcw::mapTrajectoryRecord(config, *waveform, even_line, 1U, even_second) &&
      fmcw::mapTrajectoryRecord(config, *waveform, even_line, 7U, even_last) &&
      fmcw::mapTrajectoryRecord(config, *waveform, odd_line, 0U, odd_first) &&
      fmcw::mapTrajectoryRecord(config, *waveform, odd_line, 7U, odd_last);
  expect(mapped && even_first.trajectory_sample_index == even_second.trajectory_sample_index,
         "200 kHz A-scans use the held 100 kS/s command without interpolation");
  expect(std::abs(even_first.x_angle_deg + 9.0F) < 1.0e-5F &&
             std::abs(even_last.x_angle_deg - 9.0F) < 1.0e-5F &&
             even_first.x_index == 0U && even_last.x_index == 7U,
         "increasing vector line maps command minimum to -9 degrees and maximum to +9 degrees");
  expect(std::abs(odd_first.x_angle_deg - 9.0F) < 1.0e-5F &&
             std::abs(odd_last.x_angle_deg + 9.0F) < 1.0e-5F &&
             odd_first.x_index == 7U && odd_last.x_index == 0U,
         "decreasing vector line keeps acquisition order while assigning spatial B-scan columns once");
  expect(even_first.source == fmcw::ScanCoordinateSource::McuTrajectory &&
              even_first.angle_calibrated && even_first.y_index == 0U && odd_first.y_index == 1U &&
              std::abs(even_first.y_angle_deg - 4.0F) < 1.0e-5F &&
              std::abs(odd_first.y_angle_deg + 4.0F) < 1.0e-5F,
         "vector lines map from top to bottom elevation while retaining frame indices");

  auto bypass_config = config;
  bypass_config.scan.bidirectional = false;
  fmcw::TrajectoryLineContext bypass_odd_line;
  fmcw::ScanPosition bypass_odd_first;
  fmcw::ScanPosition bypass_odd_last;
  expect(fmcw::prepareTrajectoryLine(
             bypass_config, *waveform, 1U, 8U, bypass_odd_line) &&
             bypass_odd_line.direction == fmcw::ScanDirection::Increasing &&
             fmcw::mapTrajectoryRecord(
                 bypass_config, *waveform, bypass_odd_line, 0U, bypass_odd_first) &&
             fmcw::mapTrajectoryRecord(
                 bypass_config, *waveform, bypass_odd_line, 7U, bypass_odd_last) &&
             bypass_odd_first.x_index == 0U && bypass_odd_last.x_index == 7U,
         "vector parity bypass keeps an odd line in acquisition order despite decreasing commands");

  std::vector<fmcw::McuWaveformFrame> y_fast_frames;
  const auto append_y_fast = [&y_fast_frames](float slow_x, float fast_y, bool marker) {
    fmcw::McuWaveformFrame frame;
    frame.command_x = slow_x;
    frame.command_y = fast_y;
    frame.trigger = marker;
    frame.logical_trigger = marker;
    y_fast_frames.push_back(frame);
  };
  append_y_fast(-1.0F, -1.0F, true);
  append_y_fast(-1.0F, -0.2F, false);
  append_y_fast(-1.0F, 0.4F, false);
  append_y_fast(-1.0F, 1.0F, false);
  append_y_fast(1.0F, 0.2F, true);
  append_y_fast(1.0F, -1.0F, false);
  append_y_fast(1.0F, -0.4F, false);
  append_y_fast(1.0F, -0.8F, false);

  const auto y_fast_waveform =
      fmcw::McuProtocol::snapshotForUploadedWaveform(y_fast_frames, 100000.0);
  fmcw::SystemConfig y_fast_config;
  y_fast_config.laser.sweep_rate_hz = 100000.0;
  y_fast_config.digitizer.records_per_buffer = 4U;
  y_fast_config.scan.x_pixel_count = 4U;
  y_fast_config.scan.y_line_count = 2U;
  y_fast_config.digitizer.b_scan_count = 2U;
  y_fast_config.scan.x_start_deg = -4.0;
  y_fast_config.scan.x_end_deg = 4.0;
  y_fast_config.scan.y_start_deg = -2.0;
  y_fast_config.scan.y_end_deg = 2.0;
  y_fast_config.scan.bidirectional = true;

  fmcw::TrajectoryLineContext decreasing_y_line;
  expect(y_fast_waveform &&
             fmcw::prepareTrajectoryLine(
                 y_fast_config, *y_fast_waveform, 1U, 4U, decreasing_y_line) &&
             decreasing_y_line.fast_axis == fmcw::ScanAxis::Y &&
             decreasing_y_line.direction == fmcw::ScanDirection::Decreasing,
         "operator-enabled parity marks the odd Y-fast legacy line as decreasing");

  std::vector<fmcw::ScanPosition> decreasing_positions(4U);
  bool mapped_decreasing_line = y_fast_waveform != nullptr;
  for (std::uint32_t record = 0; mapped_decreasing_line && record < 4U; ++record) {
    mapped_decreasing_line = fmcw::mapTrajectoryRecord(
        y_fast_config, *y_fast_waveform, decreasing_y_line, record,
        decreasing_positions[record]);
  }
  expect(mapped_decreasing_line && decreasing_positions[0].x_index == 3U &&
             decreasing_positions[1].x_index == 2U &&
             decreasing_positions[2].x_index == 1U &&
             decreasing_positions[3].x_index == 0U &&
             std::abs(decreasing_positions[0].x_angle_deg - 4.0F) < 1.0e-5F &&
             std::abs(decreasing_positions[3].x_angle_deg + 4.0F) < 1.0e-5F,
         "decreasing Y-fast line assigns B-scan columns and azimuth in the same single reversal");

  std::array<float, 4U> azimuth_by_column{};
  bool source_commands_preserved = mapped_decreasing_line;
  for (const auto& position : decreasing_positions) {
    azimuth_by_column[position.x_index] = position.x_angle_deg;
    const auto& source = y_fast_waveform->frames[position.trajectory_sample_index];
    source_commands_preserved = source_commands_preserved &&
        position.x_command == source.command_x && position.y_command == source.command_y;
  }
  expect(azimuth_by_column[0] < azimuth_by_column[1] &&
             azimuth_by_column[1] < azimuth_by_column[2] &&
             azimuth_by_column[2] < azimuth_by_column[3],
         "point-cloud azimuth remains monotonic in displayed B-scan column order");
  expect(source_commands_preserved,
         "spatial angle alignment does not discard the original non-monotonic X/Y commands");
}

void testEdfaProtocol() {
  expect(fmcw::EdfaProtocol::queryStatus() == std::vector<std::uint8_t>({0xEF, 0xEF, 0x02, 0x00, 0xE0}),
         "EDFA status query matches vendor example");
  expect(fmcw::EdfaProtocol::queryTargetPower() ==
             std::vector<std::uint8_t>({0xEF, 0xEF, 0x02, 0x03, 0xE3}) &&
             fmcw::EdfaProtocol::queryMode() ==
             std::vector<std::uint8_t>({0xEF, 0xEF, 0x02, 0x05, 0xE5}) &&
             fmcw::EdfaProtocol::queryActivation() ==
             std::vector<std::uint8_t>({0xEF, 0xEF, 0x02, 0x25, 0x05}),
         "EDFA target, mode, and activation queries match vendor examples");
  expect(fmcw::EdfaProtocol::setTargetPowerDbm(19.99) ==
             std::vector<std::uint8_t>({0xEF, 0xEF, 0x04, 0x04, 0x23, 0x27, 0x30}),
         "EDFA target power command matches vendor example");
  expect(fmcw::EdfaProtocol::setActivation(true) ==
             std::vector<std::uint8_t>({0xEF, 0xEF, 0x03, 0x26, 0x01, 0x08}),
         "EDFA activation command matches vendor example");

  const std::vector<std::uint8_t> response{0xED, 0xFA, 0x0E, 0x00, 0x03, 0xE8, 0x00, 0x00,
                                            0x17, 0x70, 0x23, 0x28, 0x00, 0x00, 0x00, 0x00, 0xB2};
  fmcw::EdfaPacket packet;
  std::string error;
  expect(fmcw::EdfaProtocol::parseResponse(response, packet, error), "EDFA vendor status response parses");
  fmcw::EdfaDeviceReading reading;
  expect(fmcw::EdfaProtocol::decodeStatus(packet, reading, error), "EDFA status data decodes");
  expect(reading.current_ma == 1000.0 && reading.input_power_dbm == -10.0 && reading.output_power_dbm == 20.0,
         "EDFA current and optical power match vendor example");

  auto corrupted = response;
  corrupted.back() ^= 0x01;
  expect(!fmcw::EdfaProtocol::parseResponse(corrupted, packet, error), "EDFA checksum corruption is rejected");
}

void testSerialControllers() {
  std::string error;
  auto mcu_transport = std::make_shared<ScriptedSerialTransport>();
  fmcw::McuSerialController mcu(mcu_transport);
  fmcw::SystemConfig mcu_config;
  mcu_config.mcu.enabled = true;
  mcu_config.mcu.port = "SCRIPT";
  expect(mcu.configure(mcu_config, error), "MCU serial controller configures");
  expect(mcu.connect(error), "MCU serial controller connects");
  const std::vector<fmcw::McuWaveformFrame> frames{{1, 2, 3, 4, true}, {5, 6, 7, 8, false}};
  std::vector<fmcw::McuUploadProgress> upload_progress;
  expect(mcu.uploadWaveform(frames, error, [&upload_progress](const fmcw::McuUploadProgress& progress) {
           upload_progress.push_back(progress);
         }),
         "MCU waveform upload completes with count acknowledgement");
  expect(!upload_progress.empty() && upload_progress.front().stage == fmcw::McuUploadStage::Clearing &&
             upload_progress.back().stage == fmcw::McuUploadStage::Complete &&
             upload_progress.back().completed_points == frames.size(),
         "MCU upload progress covers clear, transfer, verification, and completion");
  expect(mcu.status().waveform_points == 2 && mcu.status().device.ready, "MCU telemetry exposes loaded count");
  expect(mcu.startScan(error) && mcu.status().scan_enabled, "MCU START acknowledgement enables scan state");
  expect(mcu.stopScan(error) && !mcu.status().scan_enabled && mcu.status().device.ready &&
             mcu.status().waveform_points == frames.size(),
         "MCU STOP retains the verified waveform and returns to Ready");
  expect(mcu.startScan(error) && mcu.status().scan_enabled,
         "MCU restarts after STOP without another waveform upload");
  expect(mcu.stopScan(error), "MCU stops cleanly after the no-reupload restart");
  mcu.disconnect();
  expect(mcu.status().waveform_points == frames.size() && !mcu.status().device.connected &&
             !mcu.status().device.ready && mcu.loadedWaveform() != nullptr,
         "MCU serial disconnect retains the waveform known to remain in device RAM");
  expect(mcu.connect(error) && mcu.status().device.ready && mcu.startScan(error),
         "MCU reconnect reuses a retained waveform without another upload");
  expect(mcu.stopScan(error), "MCU stops after reconnecting with retained waveform");
  mcu.disconnect();

  auto unrelated_config = mcu_config;
  unrelated_config.laser.sweep_bandwidth_hz += 1.0e6;
  expect(mcu.configure(unrelated_config, error) && mcu.loadedWaveform() != nullptr &&
             mcu.status().waveform_points == frames.size(),
         "Unrelated setup changes preserve the uploaded MCU waveform contract");
  auto waveform_config = unrelated_config;
  waveform_config.scan.trigger_shift_samples = 1;
  expect(mcu.configure(waveform_config, error) && mcu.loadedWaveform() == nullptr &&
             mcu.status().waveform_points == 0U,
         "A B-trigger waveform contract change requires another MCU upload");

  auto edfa_transport = std::make_shared<ScriptedSerialTransport>();
  fmcw::EdfaSerialController edfa(edfa_transport);
  fmcw::SystemConfig edfa_config;
  edfa_config.edfa.mode = fmcw::EdfaMode::Controlled;
  edfa_config.edfa.port = "SCRIPT";
  edfa_config.edfa.output_setpoint = {19.99, fmcw::OpticalPowerUnit::Dbm};
  expect(edfa.configure(edfa_config, error), "EDFA serial controller configures");
  expect(edfa.connect(error), "EDFA complete state query confirms connection");
  expect(edfa.pollStatus(error), "EDFA periodic state poll refreshes the complete serial state");
  expect(edfa.status().telemetry_valid && edfa.status().measured_current_ma == 1000.0 &&
             edfa.status().measured_input_dbm == -10.0 &&
             edfa.status().measured_output_dbm == 20.0,
         "EDFA telemetry contains current, input power, and output power");
  expect(edfa.status().control_mode == fmcw::EdfaControlMode::Apc &&
             std::abs(edfa.status().setpoint.value - 19.99) < 0.001 &&
             !edfa.status().output_enabled,
         "EDFA connection reads actual APC mode, target, and soft activation state");
  expect(!edfa.status().interlock_closed, "undefined vendor interlock state is not inferred from connectivity");
  expect(edfa.setControlMode(fmcw::EdfaControlMode::Apc, error), "EDFA APC mode is confirmed");
  expect(edfa.setOutputSetpoint(edfa_config.edfa.output_setpoint, error), "EDFA output setpoint is confirmed");
  expect(edfa.setOutputEnabled(true, error) && edfa.status().output_enabled,
         "EDFA activation acknowledgement enables output state");
  edfa.disconnect();
  expect(!edfa.status().output_enabled && !edfa.status().device.connected,
         "EDFA disconnect confirms output off before closing the serial transport");
  expect(edfa.connect(error), "EDFA reconnects after a safe disconnect");
  expect(edfa.emergencyOff(error) && !edfa.status().output_enabled, "EDFA emergency off confirms shutdown");
}

void testOptionalHardwareAdapterSelection() {
  auto simulator = fmcw::createRuntimeAdapters(fmcw::AcquisitionSource::Simulator);
  expect(dynamic_cast<fmcw::EdfaSerialController*>(simulator.edfa.get()) != nullptr &&
             dynamic_cast<fmcw::McuSerialController*>(simulator.mcu.get()) != nullptr,
         "simulated digitizer keeps real optional EDFA and MCU serial controllers");

  const auto ports = fmcw::availableSerialPorts();
  expect(std::is_sorted(ports.begin(), ports.end()) &&
             std::adjacent_find(ports.begin(), ports.end()) == ports.end(),
         "serial port discovery returns a stable sorted unique list");
}

void testFakeFullPeriodSession() {
  fmcw::FakeDigitizer digitizer;
  fmcw::FakeEdfaController edfa;
  fmcw::FakeMcuController mcu;
  fmcw::AcquisitionSession session(digitizer, edfa, mcu);
  fmcw::SystemConfig config;
  std::string error;

  expect(session.configure(config, 17, error), "fake session configures with EDFA and MCU disabled");
  expect(session.connect(error), "fake session connects with optional devices bypassed");
  expect(session.start(error), "fake session starts without EDFA or MCU hardware");

  fmcw::RawFrame frame;
  expect(session.waitForFrame(frame, std::chrono::milliseconds(10), error) == fmcw::FrameWaitResult::FrameReady,
         "fake digitizer returns a frame");
  expect(frame.samples.size() == config.digitizer.sample_point, "fake frame contains one full record");
  expect(frame.metadata.frame_kind == fmcw::FrameKind::FullChirpPeriod, "fake frame is full-period");
  expect(frame.metadata.channel == fmcw::DigitizerChannel::A, "fake session acquires channel A only");
  expect(frame.metadata.dma_buffer_sequence == 0U && frame.metadata.record_index_in_buffer == 0U &&
             frame.metadata.records_in_buffer == config.digitizer.records_per_buffer,
         "fake frame identifies its DMA buffer and record index");
  expect(frame.metadata.up_segment.start_sample == config.chirp_segmentation.up_segment.start_sample &&
             frame.metadata.down_segment.end_sample_exclusive ==
                 config.chirp_segmentation.down_segment.end_sample_exclusive,
         "fake frame carries up/down segment boundaries");
  expect(frame.metadata.config_revision == 17 && !frame.metadata.optical_state.edfa_used,
         "session stamps config revision and EDFA bypass state");
  expect(std::any_of(frame.samples.begin() + frame.metadata.up_segment.start_sample,
                     frame.samples.begin() + frame.metadata.up_segment.end_sample_exclusive,
                     [](std::int16_t value) { return value != 0; }),
         "fake up-chirp segment contains deterministic signal data");

  const auto telemetry = session.telemetry();
  expect(telemetry.digitizer.frames_received == config.digitizer.records_per_buffer &&
             telemetry.digitizer.dma_buffers_received == 1,
         "legacy frame access still reports the full DMA batch received from the digitizer");
  expect(telemetry.edfa.bypassed && telemetry.edfa.device.ready, "core telemetry exposes EDFA bypass");
  expect(!telemetry.mcu.device.connected && telemetry.mcu.device.ready, "core telemetry exposes optional MCU bypass");
  expect(session.stop(error), "fake session stops cleanly");
}

void testFakeDmaBatchSession() {
  fmcw::FakeDigitizer digitizer;
  fmcw::FakeEdfaController edfa;
  fmcw::FakeMcuController mcu;
  fmcw::AcquisitionSession session(digitizer, edfa, mcu);
  fmcw::SystemConfig config;
  config.digitizer.records_per_buffer = 4;
  config.digitizer.a_scan_count = 4;
  config.scan.x_pixel_count = 4;
  std::string error;

  expect(session.configure(config, 18, error) && session.connect(error) && session.start(error),
         "batch session configures, connects, and starts");
  fmcw::RawFrameBatchPtr batch;
  expect(session.waitForBatch(batch, std::chrono::milliseconds(20), error) ==
             fmcw::FrameWaitResult::FrameReady,
         "fake digitizer returns one complete DMA batch");
  expect(batch && batch->records.size() == 4U && batch->metadata.record_count == 4U &&
             batch->metadata.record_length == config.digitizer.sample_point,
         "DMA batch owns all configured records and record-length metadata");
  expect(batch && batch->metadata.acquisition_wakeup_timestamp_ns >=
                         batch->metadata.completion_timestamp_ns &&
             batch->metadata.ownership_ready_timestamp_ns >=
                         batch->metadata.acquisition_wakeup_timestamp_ns &&
             batch->metadata.session_ready_timestamp_ns >=
                         batch->metadata.ownership_ready_timestamp_ns,
         "DMA batch timestamps completion, wakeup, ownership, and session readiness in order");
  bool metadata_consistent = batch != nullptr;
  for (std::size_t index = 0; batch && index < batch->records.size(); ++index) {
    const auto frame = fmcw::rawFrameAt(batch, index);
    metadata_consistent = metadata_consistent && frame &&
        frame->metadata.dma_buffer_sequence == batch->metadata.sequence &&
        frame->metadata.record_index_in_buffer == index &&
        frame->metadata.records_in_buffer == batch->records.size() &&
        frame->metadata.config_revision == 18;
  }
  expect(metadata_consistent, "all records retain immutable batch and session metadata");
  expect(batch &&
             std::abs(batch->records.front().metadata.scan_position.y_angle_deg -
                      static_cast<float>(config.scan.y_end_deg)) < 1.0e-5F &&
             std::abs(batch->records.front().metadata.scan_position.y_command - 1.0F) < 1.0e-5F,
         "simulator starts each generated frame at the top elevation line");
  expect(session.stop(error), "batch session stops cleanly");
}

void testFakeDmaRingOverflow() {
  fmcw::FakeDigitizer digitizer;
  fmcw::SystemConfig config;
  config.digitizer.records_per_buffer = 2;
  config.digitizer.a_scan_count = 2;
  config.digitizer.dma_buffer_count = 2;
  config.scan.x_pixel_count = 2;
  config.laser.sweep_rate_hz = 1000.0;
  config.runtime.simulator_realtime_dma = true;
  std::string error;

  expect(digitizer.configure(config, error) && digitizer.connect(error) && digitizer.start(error),
         "bounded fake DMA ring starts");
  const auto overflow_deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(250);
  while (digitizer.telemetry().dma_buffer_drops == 0U &&
         std::chrono::steady_clock::now() < overflow_deadline) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  fmcw::MutableRawFrameBatchPtr batch;
  expect(digitizer.waitForBatch(batch, std::chrono::milliseconds(20), error) ==
             fmcw::FrameWaitResult::Error,
         "fake DMA ring reports overflow instead of slowing the producer");
  const auto telemetry = digitizer.telemetry();
  expect(telemetry.dma_buffer_drops == 1U &&
             telemetry.device.detail.find("overflow") != std::string::npos,
         "fake DMA overflow is latched in digitizer telemetry");
  expect(std::abs(telemetry.dma_buffer_period_ms - 2.0) < 0.01,
         "fake DMA cadence is derived from records per buffer and laser sweep rate");
  expect(digitizer.stop(error), "overflowed fake DMA ring stops cleanly");
}

void testAtsQualificationSimulatorLoad() {
  fmcw::FakeDigitizer digitizer;
  const auto config = fmcw::makeAts9371QualificationSimulatorConfig();
  std::string error;

  expect(config.runtime.simulator_realtime_dma &&
             config.digitizer.sample_point == 4992U &&
             config.digitizer.records_per_buffer == 998U &&
             config.chirp_segmentation.up_segment.length() == 2048U &&
             config.chirp_segmentation.down_segment.length() == 2048U,
         "ATS qualification simulator fixes the 4992 x 998 full-period workload");
  expect(digitizer.configure(config, error) && digitizer.connect(error) && digitizer.start(error),
         "ATS qualification simulator starts at strict DMA cadence");

  fmcw::MutableRawFrameBatchPtr batch;
  expect(digitizer.waitForBatch(batch, std::chrono::milliseconds(100), error) ==
             fmcw::FrameWaitResult::FrameReady,
         "ATS qualification simulator publishes one complete DMA batch");
  expect(batch && batch->records.size() == 998U &&
             batch->metadata.record_count == 998U &&
             batch->metadata.record_length == 4992U &&
             batch->records.front().samples.size() == 4992U &&
             batch->records.back().samples.size() == 4992U,
         "qualification DMA batch contains 998 complete 4992-sample records");
  const auto running_telemetry = digitizer.telemetry();
  expect(std::abs(running_telemetry.dma_buffer_period_ms - 4.99) < 0.01 &&
             std::abs(running_telemetry.dma_buffer_rate_hz - (1000.0 / 4.99)) < 0.5,
         "qualification DMA batch arrives at the 998 / 200 kHz interval");

  std::size_t positive_noise_samples = 0U;
  std::size_t negative_noise_samples = 0U;
  std::uint64_t noise_sum_squares = 0U;
  if (batch && !batch->records.empty()) {
    const auto& samples = batch->records.front().samples;
    for (std::uint32_t index = config.chirp_segmentation.up_segment.end_sample_exclusive;
         index < config.chirp_segmentation.down_segment.start_sample; ++index) {
      positive_noise_samples += samples[index] > 0 ? 1U : 0U;
      negative_noise_samples += samples[index] < 0 ? 1U : 0U;
      const auto sample = static_cast<std::int64_t>(samples[index]);
      noise_sum_squares += static_cast<std::uint64_t>(sample * sample);
    }
  }
  const auto quiet_sample_count =
      config.chirp_segmentation.down_segment.start_sample -
      config.chirp_segmentation.up_segment.end_sample_exclusive;
  expect(positive_noise_samples > quiet_sample_count / 3U &&
             negative_noise_samples > quiet_sample_count / 3U,
         "qualification simulator adds bipolar ADC noise outside the chirp segments");
  const double quiet_noise_rms = quiet_sample_count == 0U
      ? 0.0
      : std::sqrt(static_cast<double>(noise_sum_squares) /
                  static_cast<double>(quiet_sample_count));
  expect(quiet_noise_rms >= 80.0 && quiet_noise_rms <= 112.0,
         "qualification simulator keeps quiet-region noise near 96 ADC counts RMS");

  std::vector<std::int16_t> first_waveform;
  if (batch && !batch->records.empty()) {
    first_waveform.assign(batch->records.front().samples.begin(),
                          batch->records.front().samples.end());
  }
  batch.reset();
  expect(digitizer.waitForBatch(batch, std::chrono::milliseconds(20), error) ==
             fmcw::FrameWaitResult::FrameReady && batch && !batch->records.empty() &&
             !(batch->records.front().samples == first_waveform),
         "qualification simulator varies the displayed waveform between DMA slots");
  batch.reset();
  std::this_thread::sleep_for(std::chrono::milliseconds(55));
  expect(digitizer.waitForBatch(batch, std::chrono::milliseconds(20), error) ==
             fmcw::FrameWaitResult::Error &&
             digitizer.telemetry().dma_buffer_drops == 1U,
         "unserviced qualification workload overflows the eight-buffer DMA ring");
  expect(digitizer.stop(error), "qualification simulator stops after the overflow test");
}

void testGlobalStopDeviceOrder() {
  std::vector<std::string> events;
  OrderedDigitizer digitizer(events);
  OrderedEdfa edfa(events);
  OrderedMcu mcu(events);
  fmcw::AcquisitionSession session(digitizer, edfa, mcu);
  fmcw::SystemConfig config;
  config.edfa.mode = fmcw::EdfaMode::Controlled;
  config.edfa.port = "ORDERED_EDFA";
  config.edfa.warmup_delay_ms = 0;
  config.mcu.enabled = true;
  config.mcu.port = "ORDERED_MCU";
  std::string error;
  expect(session.configure(config, 20, error) && session.connect(error),
         "ordered hardware session configures and connects");
  const auto waveform = fmcw::McuProtocol::buildFullFrameWaveform(config, error);
  expect(!waveform.empty() && mcu.uploadWaveform(waveform, error),
         "ordered MCU loads the configured frame waveform before Start");
  expect(session.start(error), "ordered hardware session starts");
  events.clear();
  expect(session.stop(error), "ordered hardware session stops cleanly");
  const std::vector<std::string> expected{
      "mcu.stop", "digitizer.abort", "digitizer.stop", "edfa.off"};
  expect(events == expected,
         "global Stop removes the MCU trigger, aborts and stops DMA, then disables EDFA output");
}

void testRawFrameBatchPoolLifetime() {
  fmcw::RawFrameBatchPool pool(1);
  auto mutable_batch = pool.acquire();
  auto* original_address = mutable_batch.get();
  mutable_batch->records.resize(1);
  mutable_batch->records.front().samples.resize(4096);
  const auto original_capacity = mutable_batch->records.front().samples.capacity();
  fmcw::RawFrameBatchPtr batch = mutable_batch;
  auto frame = fmcw::rawFrameAt(batch, 0);
  mutable_batch.reset();
  batch.reset();
  expect(pool.cachedBatchCount() == 0U,
         "an aliased record keeps its pooled DMA batch alive");
  frame.reset();
  expect(pool.cachedBatchCount() == 1U,
         "DMA batch returns to the pool after the final record reference is released");
  auto reused = pool.acquire();
  expect(reused.get() == original_address && reused->records.front().samples.capacity() == original_capacity,
         "batch pool reuses the batch object and retained sample allocation");
  reused.reset();

  std::vector<std::int16_t> external_samples(16U, 7);
  auto lease_token = std::make_shared<int>(42);
  std::weak_ptr<int> lease_lifetime = lease_token;
  auto external_batch = pool.acquire();
  external_batch->metadata.record_count = 1U;
  external_batch->metadata.record_length = static_cast<std::uint32_t>(external_samples.size());
  external_batch->contiguous_samples.setView(external_samples.data(), external_samples.size());
  external_batch->records.resize(1U);
  external_batch->records.front().samples.setView(external_samples.data(), external_samples.size());
  external_batch->sample_owner = lease_token;
  lease_token.reset();
  expect(external_batch->hasExternalSampleStorage() && !lease_lifetime.expired(),
         "external DMA sample storage remains leased while the batch is alive");
  external_batch.reset();
  expect(lease_lifetime.expired(),
         "returning a batch to the pool releases its external DMA lease immediately");
  auto after_external = pool.acquire();
  expect(!after_external->hasExternalSampleStorage() &&
             after_external->records.front().samples.empty(),
         "pooled DMA batches never expose a stale external sample view");
}

void testContinuousAcquisitionWorker() {
  fmcw::FakeDigitizer digitizer;
  fmcw::FakeEdfaController edfa;
  fmcw::FakeMcuController mcu;
  fmcw::AcquisitionSession session(digitizer, edfa, mcu);
  fmcw::SystemConfig config;
  config.digitizer.acquisition_mode = fmcw::AcquisitionMode::Finite;
  config.digitizer.finite_frame_count = 5;
  config.digitizer.records_per_buffer = 4;
  config.digitizer.a_scan_count = 4;
  config.scan.x_pixel_count = 4;
  std::string error;
  expect(session.configure(config, 19, error) && session.connect(error) && session.arm(error),
         "finite session arms before its trigger source is enabled");

  fmcw::ContinuousAcquisitionWorker worker(session);
  std::mutex mutex;
  std::condition_variable condition;
  bool exited = false;
  bool failed = true;
  std::uint64_t records = 0;
  expect(worker.start(
      [&](fmcw::RawFrameBatchPtr batch, std::string&) {
        std::lock_guard<std::mutex> lock(mutex);
        records += batch->records.size();
        return true;
      },
      [&](bool worker_failed, std::string) {
        std::lock_guard<std::mutex> lock(mutex);
        failed = worker_failed;
        exited = true;
        condition.notify_all();
      },
      error), "continuous acquisition worker reaches its wait state while armed");
  expect(session.enableTrigger(error),
         "trigger source is enabled only after the acquisition worker is ready");
  {
    std::unique_lock<std::mutex> lock(mutex);
    expect(condition.wait_for(lock, std::chrono::seconds(2), [&] { return exited; }),
           "continuous worker reports finite source completion");
  }
  expect(worker.waitUntilStopped(error), "continuous worker joins without an acquisition failure");
  const auto status = worker.status();
  expect(!failed && records == 5U && status.batches_delivered == 2U &&
             status.records_delivered == 5U,
         "continuous worker delivers a full and partial final batch without polling");
  expect(session.stop(error), "finite worker session finalizes cleanly");
}

// Hold a completed DMA batch until the test has issued Stop. No timing guess is
// needed to reproduce a receiver completion racing cancellation.
class HeldCompletionDigitizer final : public fmcw::IDigitizer {
 public:
  std::string name() const override { return fake_.name(); }
  fmcw::DigitizerTelemetry telemetry() const override { return fake_.telemetry(); }
  bool configure(const fmcw::SystemConfig& config, std::string& error) override { return fake_.configure(config, error); }
  bool connect(std::string& error) override { return fake_.connect(error); }
  void disconnect() override { fake_.disconnect(); }
  bool start(std::string& error) override { return fake_.start(error); }
  bool abort(std::string& error) override { return fake_.abort(error); }
  bool stop(std::string& error) override { return fake_.stop(error); }
  fmcw::FrameWaitResult waitForFrame(fmcw::RawFrame& frame, std::chrono::milliseconds timeout,
                                   std::string& error) override { return fake_.waitForFrame(frame, timeout, error); }
  fmcw::FrameWaitResult waitForBatch(fmcw::MutableRawFrameBatchPtr& batch, std::chrono::milliseconds timeout,
                                   std::string& error) override {
    const auto result = fake_.waitForBatch(batch, timeout, error);
    if (result == fmcw::FrameWaitResult::FrameReady) {
      std::unique_lock<std::mutex> lock(mutex);
      completed = true; condition.notify_all();
      condition.wait_for(lock, std::chrono::seconds(2), [&] { return released; });
    }
    return result;
  }
  std::mutex mutex;
  std::condition_variable condition;
  bool completed = false, released = false;
 private:
  fmcw::FakeDigitizer fake_;
};

void testStopRacingCompletedBatch() {
  for (const bool stop_in_consumer : {false, true}) {
    HeldCompletionDigitizer digitizer;
    fmcw::FakeEdfaController edfa;
    fmcw::FakeMcuController mcu;
    fmcw::AcquisitionSession session(digitizer, edfa, mcu);
    fmcw::SystemConfig config;
    config.digitizer.records_per_buffer = config.digitizer.a_scan_count = config.scan.x_pixel_count = 4;
    std::string error;
    expect(session.configure(config, 20, error) && session.connect(error) && session.arm(error),
           "Stop race fixture arms without hardware");
    fmcw::ContinuousAcquisitionWorker worker(session);
    unsigned delivered = 0;
    expect(worker.start([&](fmcw::RawFrameBatchPtr, std::string& detail) {
      ++delivered;
      worker.requestStop();
      detail = "Runtime is no longer accepting DMA batches";
      return false;
    }, {}, error), "Stop race worker starts");
    {
      std::unique_lock<std::mutex> lock(digitizer.mutex);
      expect(digitizer.condition.wait_for(lock, std::chrono::seconds(2), [&] { return digitizer.completed; }),
             "A completed batch is held at the cancellation boundary");
    }
    if (!stop_in_consumer) worker.requestStop();
    {
      std::lock_guard<std::mutex> lock(digitizer.mutex);
      digitizer.released = true;
      digitizer.condition.notify_all();
    }
    expect(worker.waitUntilStopped(error) && !worker.status().failed,
           "Operator Stop racing a completion or consumer rejection is not an acquisition failure");
    expect(delivered == (stop_in_consumer ? 1U : 0U), "A batch completed after Stop is not forwarded");
    expect(session.stop(error), "Stop race fixture finalizes");
  }
}

void testRuntimeAdapterFactory() {
  const auto simulator = fmcw::createRuntimeAdapters(fmcw::AcquisitionSource::Simulator);
  const auto replay = fmcw::createRuntimeAdapters(fmcw::AcquisitionSource::Replay);
  const auto hardware = fmcw::createRuntimeAdapters(fmcw::AcquisitionSource::Alazar);
  expect(simulator && simulator.digitizer->name().find("Fake") != std::string::npos,
         "simulator source creates fake device adapters");
  expect(replay && replay.digitizer->name().find("replay") != std::string::npos,
         "replay source creates the raw replay adapter");
  expect(hardware && hardware.digitizer->name().find("AlazarTech") != std::string::npos,
         "hardware source creates the real Alazar adapter");
}

void testOptionalControlledDevicesAndChannelB() {
  fmcw::FakeDigitizer digitizer;
  fmcw::FakeEdfaController edfa;
  fmcw::FakeMcuController mcu;
  fmcw::AcquisitionSession session(digitizer, edfa, mcu);
  fmcw::SystemConfig config;
  config.digitizer.channel = fmcw::DigitizerChannel::B;
  config.edfa.mode = fmcw::EdfaMode::Controlled;
  config.edfa.port = "SIM_EDFA";
  config.edfa.warmup_delay_ms = 0;
  config.mcu.enabled = true;
  config.mcu.port = "SIM_MCU";
  std::string error;

  expect(session.configure(config, 22, error), "controlled fake session configures");
  expect(session.connect(error), "controlled fake session connects");
  const auto waveform = fmcw::McuProtocol::buildFullFrameWaveform(config, error);
  expect(!waveform.empty() && mcu.uploadWaveform(waveform, error),
         "fake MCU loads the configured frame waveform before Start");
  expect(session.start(error), "controlled EDFA starts, digitizer arms, and MCU scan starts last");
  fmcw::RawFrame frame;
  expect(session.waitForFrame(frame, std::chrono::milliseconds(10), error) == fmcw::FrameWaitResult::FrameReady,
         "controlled fake session returns a frame");
  expect(frame.metadata.channel == fmcw::DigitizerChannel::B, "single-channel B acquisition is supported");
  expect(frame.metadata.optical_state.edfa_used && frame.metadata.optical_state.edfa_output_enabled,
         "frame records controlled EDFA output state");
  expect(session.telemetry().mcu.scan_enabled, "core telemetry exposes active MCU scan state");
  expect(session.stop(error), "controlled session stops devices");
  expect(!edfa.status().output_enabled && !mcu.status().scan_enabled, "Stop disables EDFA output and MCU scan");
}

void testScannerStartFailureRollsBackArmedDevices() {
  fmcw::FakeDigitizer digitizer;
  fmcw::FakeEdfaController edfa;
  fmcw::FakeMcuController mcu;
  fmcw::AcquisitionSession session(digitizer, edfa, mcu);
  fmcw::SystemConfig config;
  config.edfa.mode = fmcw::EdfaMode::Controlled;
  config.edfa.port = "SIM_EDFA";
  config.edfa.warmup_delay_ms = 0;
  config.mcu.enabled = true;
  config.mcu.port = "SIM_MCU";
  std::string error;

  expect(session.configure(config, 23, error) && session.connect(error),
         "rollback test session configures and connects");
  expect(!session.start(error), "Start fails when the MCU waveform is not loaded");
  expect(!digitizer.telemetry().device.running && !edfa.status().output_enabled && !mcu.status().scan_enabled,
         "failed scanner Start rolls back the armed digitizer and EDFA output");
}

void testFiniteFakeAcquisition() {
  fmcw::FakeDigitizer digitizer;
  fmcw::SystemConfig config;
  config.digitizer.acquisition_mode = fmcw::AcquisitionMode::Finite;
  config.digitizer.finite_frame_count = 2;
  std::string error;
  expect(digitizer.configure(config, error) && digitizer.connect(error) && digitizer.start(error),
         "finite fake digitizer starts");
  fmcw::RawFrame frame;
  expect(digitizer.waitForFrame(frame, std::chrono::milliseconds(10), error) == fmcw::FrameWaitResult::FrameReady,
         "finite fake digitizer returns first frame");
  expect(digitizer.waitForFrame(frame, std::chrono::milliseconds(10), error) == fmcw::FrameWaitResult::FrameReady,
         "finite fake digitizer returns final frame");
  expect(digitizer.waitForFrame(frame, std::chrono::milliseconds(10), error) == fmcw::FrameWaitResult::Stopped,
         "finite fake digitizer stops at configured frame count");
}

void testAlazarBuildGate() {
  if (fmcw::AlazarDigitizer::sdkAvailable()) {
    return;
  }
  fmcw::AlazarDigitizer digitizer;
  fmcw::SystemConfig config;
  std::string error;
  expect(digitizer.configure(config, error), "no-SDK Alazar adapter still validates and caches configuration");
  expect(!digitizer.connect(error) && error.find("ALAZAR_SDK_ROOT") != std::string::npos,
         "no-SDK Alazar adapter reports an actionable connection error");
}

void testAlazarBoardDetection() {
  const auto detection = fmcw::AlazarDigitizer::detectConnectedBoard();
  std::cout << "Alazar detection: " << detection.detail << '\n';
  expect(detection.sdk_available == fmcw::AlazarDigitizer::sdkAvailable(),
         "Alazar board detection reports the build-time SDK state");
  if (!detection.sdk_available) {
    expect(!detection.board_present && !detection.supported &&
               detection.detail.find("ALAZAR_SDK_ROOT") != std::string::npos,
           "no-SDK board detection remains nonfatal and actionable");
    return;
  }
  if (!detection.board_present) {
    expect(!detection.supported && detection.profile_id.empty(),
           "SDK board detection tolerates a machine without hardware");
    return;
  }
  if (!detection.supported) {
    expect(detection.sdk_board_kind != 0U && detection.profile_id.empty(),
           "unsupported Alazar hardware is reported without selecting a profile");
    return;
  }
  const auto* capabilities =
      fmcw::findDigitizerBoardCapabilities(detection.profile_id);
  expect(capabilities != nullptr &&
             capabilities->sdk_board_kind == detection.sdk_board_kind &&
             capabilities->display_name == detection.display_name,
         "detected Alazar hardware resolves to its supported capability profile");
}

void testAlazarLeftAlignedSampleConversion() {
  expect(fmcw::alazarLeftAlignedSampleToSignedInt16(0x0000U, 12U) == -32768,
         "12-bit Alazar minimum code maps to signed full-scale minimum");
  expect(fmcw::alazarLeftAlignedSampleToSignedInt16(0x8000U, 12U) == 0,
         "12-bit Alazar midpoint maps to signed zero");
  expect(fmcw::alazarLeftAlignedSampleToSignedInt16(0xFFF0U, 12U) == 32752,
         "12-bit Alazar maximum code preserves its signed full-scale step");
  expect(fmcw::alazarLeftAlignedSampleToSignedInt16(0xFFFFU, 12U) == 32752 &&
             fmcw::alazarLeftAlignedSampleToSignedInt16(0x800FU, 12U) == 0,
         "12-bit conversion ignores the four DMA padding bits");
  expect(fmcw::alazarLeftAlignedSampleToSignedInt16(0x0000U, 16U) == -32768 &&
             fmcw::alazarLeftAlignedSampleToSignedInt16(0x8000U, 16U) == 0 &&
             fmcw::alazarLeftAlignedSampleToSignedInt16(0xFFFFU, 16U) == 32767,
         "16-bit conversion reaches both signed endpoints without overflow");
  expect(fmcw::alazarLeftAlignedSampleToSignedInt16(0x8000U, 0U) == 0 &&
             fmcw::alazarLeftAlignedSampleToSignedInt16(0x8000U, 17U) == 0,
         "unsupported sample widths fail closed");

  bool matches_legacy_full_scale = true;
  for (std::uint32_t code = 0; code < 4096U; ++code) {
    const auto raw = static_cast<std::uint16_t>(code << 4U);
    const auto legacy_value = static_cast<std::int32_t>(raw) - 32768;
    matches_legacy_full_scale = matches_legacy_full_scale &&
        fmcw::alazarLeftAlignedSampleToSignedInt16(raw, 12U) == legacy_value;
  }
  expect(matches_legacy_full_scale,
         "SDK 12-bit code conversion matches legacy raw-minus-32768 full-scale samples");

  bool native_format_matches_sdk = true;
  for (const auto raw : {std::uint16_t{0x0000U}, std::uint16_t{0x8000U},
                         std::uint16_t{0x800FU}, std::uint16_t{0xFFF0U},
                         std::uint16_t{0xFFFFU}}) {
    native_format_matches_sdk = native_format_matches_sdk &&
        fmcw::sampleAsSignedInt16(static_cast<std::int16_t>(raw),
                                 fmcw::SampleFormat::UnsignedOffsetBinary12LeftAligned) ==
            fmcw::alazarLeftAlignedSampleToSignedInt16(raw, 12U);
  }
  expect(native_format_matches_sdk,
         "native ATS DMA sample format decodes exactly like the SDK 12-bit conversion");
}

}  // namespace

int main() {
  testMcuProtocol();
  testVectorTrajectoryMapping();
  testEdfaProtocol();
  testSerialControllers();
  testOptionalHardwareAdapterSelection();
  testFakeFullPeriodSession();
  testFakeDmaBatchSession();
  testFakeDmaRingOverflow();
  testAtsQualificationSimulatorLoad();
  testGlobalStopDeviceOrder();
  testRawFrameBatchPoolLifetime();
  testContinuousAcquisitionWorker();
  testStopRacingCompletedBatch();
  testRuntimeAdapterFactory();
  testOptionalControlledDevicesAndChannelB();
  testScannerStartFailureRollsBackArmedDevices();
  testFiniteFakeAcquisition();
  testAlazarBuildGate();
  testAlazarBoardDetection();
  testAlazarLeftAlignedSampleConversion();

  if (failures == 0) {
    std::cout << "All acquisition and device driver tests passed.\n";
  }
  return failures == 0 ? 0 : 1;
}
