#include "drivers/mcu/mcu_serial_controller.h"

#include "drivers/mcu/mcu_protocol.h"
#include "drivers/mcu/polygon_mcu_protocol.h"

#include <algorithm>
#include <thread>
#include <utility>

namespace fmcw {

McuSerialController::McuSerialController(std::shared_ptr<ISerialTransport> transport)
    : transport_(std::move(transport)) {}

std::string McuSerialController::name() const { return "H750 MEMS waveform MCU (legacy / v5)"; }

McuStatus McuSerialController::status() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return status_;
}

bool McuSerialController::configure(const SystemConfig& config, std::string& error) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (status_.device.running && transport_->isOpen()) {
    error = "Cannot configure MCU while scan output is active";
    return false;
  }
  const bool retain_waveform = configured_ && loaded_waveform_ &&
      mcuWaveformContractEquivalent(system_config_, config);
  config_ = config.mcu;
  system_config_ = config;
  waveform_sample_rate_hz_ = config.scan.scanner_sample_rate_hz;
  const auto retained_waveform = retain_waveform ? loaded_waveform_ : McuWaveformSnapshotPtr{};
  const auto retained_points = retain_waveform ? status_.waveform_points : 0U;
  const auto retained_edges = retain_waveform ? status_.marker_rising_edges : 0U;
  const auto retained_rate = retain_waveform ? status_.waveform_sample_rate_hz : 0.0;
  loaded_waveform_ = retained_waveform;
  status_ = {};
  status_.waveform_points = retained_points;
  status_.marker_rising_edges = retained_edges;
  status_.waveform_sample_rate_hz = retained_rate;
  status_.device.ready = !config_.enabled;
  status_.device.detail = !config_.enabled
      ? "MCU disabled by profile"
      : retain_waveform ? "MCU serial configured; waveform retained" : "MCU serial configured";
  configured_ = true;
  application_mode_supported_ = false;
  connecting_ = false;
  error.clear();
  return true;
}

bool McuSerialController::connect(std::string& error) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!configured_) {
    error = "Configure the MCU before connecting";
    return false;
  }
  if (!config_.enabled) {
    status_.device.ready = true;
    status_.device.detail = "MCU bypass active";
    error.clear();
    return true;
  }
  if (!config_.require_ack) {
    error = "Enable MCU acknowledgements to verify STOP and H750 application mode";
    return false;
  }
  const SerialSettings settings{config_.port, config_.baud_rate, config_.parity, config_.stop_bits};
  if (!transport_->open(settings, error) || !transport_->purge(error)) {
    transport_->close();
    return false;
  }
  status_.device.connected = true;
  application_mode_supported_ = false;
  connecting_ = true;
  const auto timeout = std::chrono::milliseconds(std::max(1500U, config_.timeout_ms));
  // H750 waveform tester: STOP -> MODE WAVEFORM. The original H750 replies
  // UNKNOWN_CMD to MODE; no other refusal/timeout is treated as legacy support.
  bool connected = sendAndExpect(McuProtocol::stopCommand(), "STOP", timeout, error);
  if (connected && !sendAndExpect("MODE WAVEFORM\n", "MODE WAVEFORM", timeout, error)) {
    connected = error == "ERR:UNKNOWN_CMD:MODE WAVEFORM" || error == "ERR:UNKNOWN_COMMAND";
    if (connected) error.clear();
  } else if (connected) {
    application_mode_supported_ = true;
    connected = readFirmwareStatus(error);
  }
  connecting_ = false;
  if (!connected) {
    transport_->close();
    status_.device.connected = status_.device.ready = false;
    status_.device.detail = error;
    return false;
  }
  status_.device.ready = loaded_waveform_ && loaded_waveform_->valid() && status_.waveform_points > 0U &&
      (!application_mode_supported_ || status_.device.ready);
  status_.device.detail = status_.device.ready
      ? "H750 WAVEFORM connected; verified waveform retained"
      : "H750 WAVEFORM connected; waveform upload required";
  error.clear();
  return true;
}

void McuSerialController::disconnect() {
  std::lock_guard<std::mutex> lock(mutex_);
  transport_->close();
  status_.device.connected = false;
  status_.device.running = false;
  status_.device.ready = !config_.enabled;
  status_.scan_enabled = false;
  status_.last_ack.clear();
  application_mode_supported_ = false;
  status_.device.detail = !config_.enabled
      ? "MCU bypass active"
      : loaded_waveform_ ? "MCU disconnected; retained waveform requires readback on reconnect"
                         : "MCU disconnected";
}

bool McuSerialController::uploadWaveform(const std::vector<McuWaveformFrame>& frames, std::string& error,
                                         const McuUploadProgressCallback& progress,
                                         const CancellationCheck& cancelled) {
  std::lock_guard<std::mutex> lock(mutex_);
  const auto total_points = static_cast<std::uint32_t>(frames.size());
  const auto report = [&progress, total_points](McuUploadStage stage, std::uint32_t completed,
                                                std::string detail = {}) {
    if (progress) {
      progress(McuUploadProgress{stage, completed, total_points, std::move(detail)});
    }
  };
  const auto fail_upload = [this, &report](std::uint32_t completed, const std::string& detail) {
    status_.device.ready = false;
    status_.waveform_points = 0;
    status_.marker_rising_edges = 0;
    status_.waveform_sample_rate_hz = 0.0;
    loaded_waveform_.reset();
    status_.device.detail = detail;
    report(McuUploadStage::Failed, completed, detail);
  };
  if (!config_.enabled || !transport_->isOpen() || status_.scan_enabled || frames.empty() || frames.size() > 15000U) {
    error = "MCU waveform upload requires a connected idle device and 1..15000 points";
    fail_upload(0, error);
    return false;
  }
  const auto pending_waveform = McuProtocol::snapshotForUploadedWaveform(
      frames, waveform_sample_rate_hz_);
  if (!pending_waveform) {
    error = "MCU waveform requires finite X/Y commands and at least one B-trigger marker";
    fail_upload(0, error);
    return false;
  }
  status_.device.ready = false;
  status_.waveform_points = 0;
  status_.last_ack.clear();
  status_.device.detail = "Clearing MCU waveform memory";
  report(McuUploadStage::Clearing, 0, status_.device.detail);
  if (!sendAndExpect(McuProtocol::stopCommand(), "STOP",
                     std::chrono::milliseconds(std::max(1500U, config_.timeout_ms)), error, cancelled) ||
      (application_mode_supported_ && !readFirmwareStatus(error))) {
    fail_upload(0, error);
    return false;
  }
  if (!sendAndExpect(McuProtocol::clearCommand(), "CLR", std::chrono::milliseconds(config_.timeout_ms), error, cancelled)) {
    fail_upload(0, error);
    return false;
  }
  status_.device.detail = "Sending MCU waveform points";
  report(McuUploadStage::Sending, 0, status_.device.detail);
  const auto report_stride = std::max<std::size_t>(1U, frames.size() / 100U);
  for (std::size_t index = 0; index < frames.size(); ++index) {
    if (isCancelled(cancelled)) {
      error = "MCU waveform upload cancelled; partial waveform is not ready";
      fail_upload(static_cast<std::uint32_t>(index), error);
      return false;
    }
    if (!transport_->write(bytesFromString(McuProtocol::dataCommand(frames[index])), error)) {
      fail_upload(static_cast<std::uint32_t>(index), error);
      return false;
    }
    const auto completed = index + 1U;
    if (completed == frames.size() || completed % report_stride == 0U) {
      report(McuUploadStage::Sending, static_cast<std::uint32_t>(completed), status_.device.detail);
    }
    // Match the supplied tester's eight-point upload pacing. Frame/DAC values
    // and the firmware's 100 kS/s playback timing are unchanged.
    if (completed % 8U == 0U) std::this_thread::sleep_for(std::chrono::milliseconds(3));
  }
  status_.device.detail = "Waiting for MCU LOAD_DONE verification";
  report(McuUploadStage::Verifying, total_points, status_.device.detail);
  if (!sendAndExpect(McuProtocol::loadDoneCommand(), "LOAD_DONE",
                     std::chrono::milliseconds(config_.timeout_ms), error, cancelled)) {
    fail_upload(total_points, error);
    return false;
  }
  if (status_.waveform_points != frames.size()) {
    error = "MCU loaded point count does not match uploaded waveform";
    fail_upload(total_points, error);
    return false;
  }
  status_.device.ready = true;
  status_.marker_rising_edges = static_cast<std::uint32_t>(pending_waveform->logical_marker_indices.size());
  status_.waveform_sample_rate_hz = pending_waveform->sample_rate_hz;
  loaded_waveform_ = pending_waveform;
  if (application_mode_supported_ && !readFirmwareStatus(error)) {
    fail_upload(total_points, error);
    return false;
  }
  status_.device.detail = "MCU waveform loaded";
  report(McuUploadStage::Complete, total_points, status_.last_ack);
  error.clear();
  return true;
}

McuWaveformSnapshotPtr McuSerialController::loadedWaveform() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return loaded_waveform_;
}

bool McuSerialController::startScan(std::string& error) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (application_mode_supported_ && !readFirmwareStatus(error)) return false;
  if (!config_.enabled || !status_.device.connected || !status_.device.ready || status_.waveform_points == 0) {
    error = "MCU scan requires a connected device with a loaded waveform";
    return false;
  }
  if (status_.scan_enabled || status_.device.running) {
    error = "MCU scan is already active";
    return false;
  }
  if (!sendAndExpect(McuProtocol::startCommand(), "START", std::chrono::milliseconds(config_.timeout_ms), error)) {
    invalidateWaveform(error);
    return false;
  }
  status_.scan_enabled = true;
  status_.device.running = true;
  status_.device.detail = "MCU scan active";
  if (application_mode_supported_ && !readFirmwareStatus(error)) return false;
  return true;
}

bool McuSerialController::stopScan(std::string& error) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!config_.enabled) {
    error.clear();
    return true;
  }
  if (!transport_->isOpen()) {
    error = "MCU serial port is not open";
    return false;
  }
  const bool acknowledged = sendAndExpect(McuProtocol::stopCommand(), "STOP",
                                          std::chrono::milliseconds(config_.timeout_ms), error);
  if (!acknowledged) {
    status_.device.ready = false;
    status_.device.detail = "MCU stop unconfirmed; scan output may still be active";
    return false;
  }

  status_.scan_enabled = false;
  status_.device.running = false;
  if (application_mode_supported_ && !readFirmwareStatus(error, true)) return false;
  status_.device.ready = loaded_waveform_ && loaded_waveform_->valid() &&
      status_.waveform_points == loaded_waveform_->frames.size() &&
      (!application_mode_supported_ || status_.device.ready);
  status_.device.detail = status_.device.ready
      ? "MCU stopped; waveform retained"
      : "MCU stopped; waveform upload required";
  error.clear();
  return acknowledged;
}

bool McuSerialController::emergencyStop(std::string& error) {
  const bool stopped = stopScan(error);
  if (!stopped) {
    transport_->close();
    std::lock_guard<std::mutex> lock(mutex_);
    status_.device.connected = false;
    status_.device.running = false;
    status_.device.ready = false;
    status_.waveform_points = 0U;
    status_.marker_rising_edges = 0U;
    status_.waveform_sample_rate_hz = 0.0;
    loaded_waveform_.reset();
    status_.scan_enabled = false;
    status_.device.detail = "MCU serial closed after emergency stop failure";
  }
  return stopped;
}

bool McuSerialController::sendAndExpect(const std::string& command, std::string_view expected_code,
                                        std::chrono::milliseconds timeout, std::string& error,
                                        const CancellationCheck& cancelled, bool confirming_stop) {
  if (isCancelled(cancelled)) { error = "MCU command cancelled"; return false; }
  if (!transport_->isOpen()) { error = "MCU serial connection is unavailable"; return false; }
  if (!transport_->write(bytesFromString(command), error)) {
    const auto reason = error;
    return loseConnection(reason, error);
  }
  const auto deadline = std::chrono::steady_clock::now() +
      std::max(timeout, std::chrono::milliseconds(1500));
  while (std::chrono::steady_clock::now() < deadline) {
    std::string line;
    if (!McuProtocol::readResponseLine(*transport_, line, deadline, error)) {
      const auto reason = error;
      return loseConnection(reason, error);
    }
    if (isCancelled(cancelled)) { error = "MCU command cancelled"; return false; }
    if (line.empty()) continue;
    if (line.rfind("BOOT:", 0) == 0) {
      invalidateWaveform("MCU rebooted; upload the waveform again");
      if (connecting_ || expected_code == "STOP") continue;
      return loseConnection("MCU rebooted; reconnect and upload the waveform again", error);
    }
    if (line.rfind("ERR:", 0) == 0) {
      if (line == "ERR:UART_RX" || line == "ERR:RX_OVERFLOW") return loseConnection(line, error);
      if (line.rfind("ERR:PLAYBACK_", 0) == 0) invalidateWaveform(line);
      // An earlier playback error must not prevent a confirmed STOP.
      if (expected_code == "STOP") continue;
      // Firmware_Service may emit the playback error immediately AFTER STOP's
      // ACK. Still require a fresh idle STATUS, but discard waveform ownership.
      if (confirming_stop && line.rfind("ERR:PLAYBACK_", 0) == 0) continue;
      status_.device.detail = error = line;
      return false;
    }
    if (line.rfind("STATUS ", 0) == 0) {
      PolygonMcuState parsed;
      if (!parsePolygonStatus(line, parsed, error)) {
        const auto reason = error;
        return loseConnection(reason, error);
      }
      if (expected_code != "STATUS") continue;
      status_.last_ack = line;
      return true;
    }
    const auto response = McuProtocol::parseResponse(line);
    if (response.acknowledged && response.code == expected_code) {
      const bool count_reply = expected_code == "STOP" || expected_code == "LOAD_DONE";
      if ((count_reply && (!response.has_count || response.count > 15000U)) ||
          (!count_reply && response.has_count))
        return loseConnection("Invalid MCU acknowledgement count: " + line, error);
      status_.last_ack = line;
      if (response.has_count) {
        if (expected_code == "STOP" && loaded_waveform_ &&
            loaded_waveform_->frames.size() != response.count)
          invalidateWaveform("MCU waveform changed; upload the waveform again");
        status_.waveform_points = response.count;
      }
      error.clear();
      return true;
    }
    if (line.rfind("ACK:", 0) == 0)
      return loseConnection("Unexpected MCU response: " + line, error);
    // Diagnostics cannot acknowledge a command. Every line shares one deadline.
  }
  return loseConnection("MCU response timeout; command was not retried", error);
}

void McuSerialController::invalidateWaveform(const std::string& reason) {
  loaded_waveform_.reset();
  status_.device.ready = false;
  status_.waveform_points = status_.marker_rising_edges = 0;
  status_.waveform_sample_rate_hz = 0.0;
  status_.device.detail = reason;
}

bool McuSerialController::loseConnection(const std::string& reason, std::string& error) {
  std::string ignored;
  if (transport_->isOpen()) transport_->write(bytesFromString("\nSTOP\n"), ignored);
  transport_->close();
  invalidateWaveform(reason + "; MCU stop is unconfirmed");
  status_.device.connected = false;
  error = status_.device.detail;
  return false;
}

bool McuSerialController::readFirmwareStatus(std::string& error, bool confirming_stop) {
  if (!sendAndExpect("STATUS\n", "STATUS", std::chrono::milliseconds(config_.timeout_ms),
                     error, {}, confirming_stop)) return false;
  PolygonMcuState firmware;
  if (!parsePolygonStatus(status_.last_ack, firmware, error)) return false;
  if (firmware.application_mode != "WAVEFORM" || firmware.mode != "WAVEFORM" ||
      firmware.power_command != 0U || firmware.shutdown_pending != 0U)
    return loseConnection("H750 did not confirm an isolated WAVEFORM application mode", error);
  const bool was_running = status_.scan_enabled;
  status_.scan_enabled = status_.device.running = firmware.state == "RUNNING";
  if (firmware.error != "OK" || (firmware.state != "IDLE" && firmware.state != "RUNNING")) {
    invalidateWaveform("H750 waveform fault: " + firmware.error);
    error = status_.device.detail;
    return false;
  }
  if (loaded_waveform_ && firmware.waveform_points != loaded_waveform_->frames.size()) {
    invalidateWaveform("H750 waveform count changed; upload the waveform again");
    error = status_.device.detail;
    return false;
  }
  if (was_running && !status_.scan_enabled) {
    invalidateWaveform("H750 waveform playback stopped unexpectedly; upload again");
    error = status_.device.detail;
    return false;
  }
  if (!was_running && status_.scan_enabled)
    return loseConnection("H750 waveform playback is active without START confirmation", error);
  status_.device.ready = loaded_waveform_ && loaded_waveform_->valid() && firmware.ready == 1U;
  status_.device.detail = status_.scan_enabled ? "H750 WAVEFORM playback active (PA9 trigger)" :
      status_.device.ready ? "H750 WAVEFORM idle; waveform verified" : "H750 WAVEFORM idle; upload required";
  error.clear();
  return true;
}

bool McuSerialController::pollStatus(std::string& error) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!config_.enabled || !application_mode_supported_) { error.clear(); return true; }
  return readFirmwareStatus(error);
}

}  // namespace fmcw
