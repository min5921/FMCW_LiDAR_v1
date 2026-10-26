#include "drivers/mcu/polygon_mcu_serial_controller.h"
#include "drivers/mcu/mcu_protocol.h"

#include <algorithm>
#include <chrono>
#include <utility>

namespace fmcw {

PolygonMcuSerialController::PolygonMcuSerialController(std::shared_ptr<ISerialTransport> transport)
    : transport_(std::move(transport)) {}

std::string PolygonMcuSerialController::name() const { return "Gecko Polygon MCU (H750 / G474 / F411)"; }
McuStatus PolygonMcuSerialController::status() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return status_;
}

bool PolygonMcuSerialController::configure(const SystemConfig& config, std::string& error) {
  std::lock_guard<std::mutex> lock(mutex_);
  // A closed link leaves the last motion state unconfirmed, not locally owned.
  // Allow local setup recovery; connect() must verify fresh STATUS before use.
  if (status_.scan_enabled && transport_->isOpen()) {
    error = "Stop the Polygon scanner before configuring"; return false;
  }
  if (config.mcu.scanner_type != ScannerType::Polygon ||
      (config.mcu.enabled && (config.scan.y_line_count != 24 || config.scan.bidirectional ||
       config.mcu.polygon_delay_us < 1 || config.mcu.polygon_delay_us > 3739 ||
       config.mcu.baud_rate != 115200 || config.mcu.parity != SerialParity::None ||
       config.mcu.stop_bits != 1 || !config.mcu.require_ack))) {
    error = "Polygon setup must match the Gecko 24-line UART firmware"; return false;
  }
  transport_->close();
  config_ = config.mcu;
  status_ = {};
  state_ = {};
  connection_verified_ = false;
  delay_pending_ = false;
  status_.device.ready = !config_.enabled;
  status_.device.detail = config_.enabled ? "Polygon configured; connect to verify MCU" : "Scanner bypass active";
  configured_ = true;
  error.clear();
  return true;
}

bool PolygonMcuSerialController::connect(std::string& error) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!configured_) { error = "Configure the Polygon scanner before connecting"; return false; }
  if (!config_.enabled) { error.clear(); return true; }
  if (!transport_->open({config_.port, 115200, SerialParity::None, 1}, error) ||
      !transport_->purge(error)) { transport_->close(); return false; }
  status_.device.connected = true;
  connection_verified_ = false;
  if (!readStatus(error)) { transport_->close(); status_.device.connected = false; return false; }
  if (!state_.application_mode.empty()) {
    // Match the supplied H750 Python client: STATUS -> STOP -> MODE -> STATUS.
    // MODE/connection never starts the scanner and never overwrites DELAY/YAMP.
    std::string reply;
    if (!exchange("STOP", reply, error) || !exchange("MODE GECKO", reply, error) ||
        !readStatus(error) || state_.application_mode != "GECKO") {
      if (error.empty()) error = "H750 did not confirm APP_MODE=GECKO";
      const auto reason = error;
      return loseConnection(reason, error);
    }
  }
  if (state_.state != "IDLE" && state_.state != "FAULT") {
    error = state_.mode == "MEMS_ONLY" ?
        "MEMS-only operation is active; stop it in the existing controller before connecting Polygon" :
        "Polygon is already active; stop it in the existing controller before connecting";
    transport_->close(); status_.device.connected = false; status_.device.ready = false;
    return false;
  }
  // Original F411/G474 needs STATUS only. Adopt, rather than overwrite, the
  // baseline selected with either the original or H750 verification tool.
  adoptDelayReadback();
  connection_verified_ = true;
  error.clear();
  return true;
}

bool PolygonMcuSerialController::loseConnection(const std::string& reason, std::string& error) {
  // One best-effort STOP; a lost ACK must never cause START/DELAY to be retried.
  std::string ignored;
  if (transport_->isOpen()) transport_->write(bytesFromString("\nSTOP\n"), ignored);
  transport_->close();
  status_.device.connected = false;
  connection_verified_ = false;
  status_.device.ready = false;
  delay_pending_ = status_.trigger_delay_pending = false;
  status_.device.detail = reason + "; Polygon stop is unconfirmed";
  error = status_.device.detail;
  return false;
}

bool PolygonMcuSerialController::readResponseLine(std::string& reply,
    std::chrono::steady_clock::time_point deadline, std::string& error) {
  return McuProtocol::readResponseLine(*transport_, reply, deadline, error);
}

bool PolygonMcuSerialController::exchange(const std::string& command, std::string& reply, std::string& error) {
  if (!transport_->isOpen()) { error = "Polygon serial connection is unavailable; stop is unconfirmed"; return false; }
  if (!transport_->write(bytesFromString(command + "\n"), error)) {
    const auto reason = error; return loseConnection(reason, error);
  }
  const auto deadline = std::chrono::steady_clock::now() +
      std::chrono::milliseconds(std::max(1500U, config_.timeout_ms));
  while (std::chrono::steady_clock::now() < deadline) {
    if (!readResponseLine(reply, deadline, error)) {
      const auto reason = error; return loseConnection(reason, error);
    }
    if (reply.empty()) continue;
    if (reply.rfind("BOOT:", 0) == 0) {
      if (command == "STATUS" && !connection_verified_) continue;
      return loseConnection("Polygon MCU reset during " + command, error);
    }
    if (reply.rfind("ERR:", 0) == 0) {
      if (reply == "ERR:UART_RX" || reply == "ERR:RX_OVERFLOW") return loseConnection(reply, error);
      if (command == "STOP" && reply.rfind("ERR:PLAYBACK_", 0) == 0) continue;
      // Python Reply.ok=false is a synchronized command refusal, not evidence
      // that the last reported device state changed. STATUS remains authoritative.
      error = reply; status_.device.detail = reply; return false;
    }
    if (reply.rfind("STATUS ", 0) == 0) {
      PolygonMcuState parsed;
      if (!parsePolygonStatus(reply, parsed, error)) {
        const auto reason = error; return loseConnection(reason, error);
      }
      state_ = std::move(parsed);
      updateStatus();
      if (command == "STATUS") { error.clear(); return true; }
      continue; // A boot/status line is never an acknowledgement of START or STOP.
    }
    if (reply.rfind("ACK:", 0) == 0) {
      if (command == "STOP" && reply.rfind("ACK:STOP,", 0) == 0) {
        const auto ack = McuProtocol::parseResponse(reply);
        if (ack.acknowledged && ack.code == "STOP" && ack.has_count && ack.count <= 15000U) {
          status_.last_ack = reply; error.clear(); return true;
        }
        return loseConnection("Invalid H750 STOP point count: " + reply, error);
      }
      if (command.rfind("YAMP ", 0) == 0) {
        std::uint32_t requested = 0, applied = 0;
        if (parsePolygonYAmplitudeAck(reply, requested, applied) &&
            polygonYAmplitudeCommand(requested) == command) {
          status_.last_ack = reply; error.clear(); return true;
        }
        return loseConnection("Unexpected Polygon YAMP acknowledgement: " + reply, error);
      }
      // The Python tester also supports relative DELAY. This integration sends
      // absolute values, so its acknowledgement must identify that exact value.
      const auto expected = command.rfind("DELAY ", 0) == 0
          ? "ACK:DELAY REQUESTED_US=" + command.substr(6)
          : "ACK:" + command;
      if (reply == expected && command != "STATUS") {
        status_.last_ack = reply; error.clear(); return true;
      }
      return loseConnection("Unexpected Polygon acknowledgement: " + reply, error);
    }
    // Like UartClient.transact, diagnostic text cannot satisfy a command but
    // does not invalidate it. All lines share the original response deadline.
  }
  return loseConnection("Polygon response timeout", error);
}

void PolygonMcuSerialController::updateStatus() {
  const bool active = state_.state != "IDLE" && state_.state != "FAULT";
  status_.scan_enabled = active || state_.shutdown_pending != 0;
  status_.device.running = status_.scan_enabled;
  status_.device.ready = state_.ready == 1 && state_.error == "OK" &&
      state_.state != "FAULT" && state_.state != "STOPPING" && !state_.shutdown_pending &&
      (!active || state_.mode == "GECKO") &&
      (state_.application_mode.empty() || state_.application_mode == "GECKO") &&
      (state_.delay_us == config_.polygon_delay_us ||
       (delay_pending_ && state_.delay_us == previous_delay_us_)) &&
      state_.requested_delay_us == config_.polygon_delay_us;
  status_.marker_rising_edges = state_.y_lines;
  status_.trigger_delay_us = state_.delay_us;
  status_.requested_trigger_delay_us = state_.requested_delay_us;
  status_.trigger_delay_pending = delay_pending_ && state_.delay_us != state_.requested_delay_us;
  status_.y_amplitude_supported = state_.y_amplitude_supported;
  status_.y_amplitude_pm = state_.y_amplitude_pm;
  status_.requested_y_amplitude_pm = state_.requested_y_amplitude_pm;
  status_.y_amplitude_max_pm = state_.y_amplitude_max_pm;
  status_.y_amplitude_pending = state_.y_amplitude_supported &&
      state_.y_amplitude_pm != state_.requested_y_amplitude_pm;
  status_.sos_per_slot = state_.sos_per_slot;
  status_.frame_time_ms = static_cast<double>(state_.sos_period_us ? state_.sos_period_us : 4000U) *
      state_.frame_slots * state_.sos_per_slot / 1000.0;
  status_.device.detail = "Polygon " + state_.state + " | error=" + state_.error +
      " | mode=" + state_.mode +
      " | SOS=" + std::to_string(state_.sos_period_us) + " us | delay=" +
      std::to_string(state_.delay_us) + " us | At Speed=" + std::to_string(state_.at_speed) +
      " | power command=" + std::to_string(state_.power_command);
  if (status_.trigger_delay_pending)
    status_.device.detail += " | requested delay=" + std::to_string(state_.requested_delay_us) + " us (pending SOS)";
  status_.device.detail += " | SOS/slot=" + std::to_string(state_.sos_per_slot) +
      " | frame=" + std::to_string(status_.frame_time_ms) + " ms";
  status_.device.detail += " | lines=" + std::to_string(state_.lines) + " | frames=" + std::to_string(state_.frames);
  if (!state_.application_mode.empty()) status_.device.detail += " | H750 APP_MODE=" + state_.application_mode;
}

bool PolygonMcuSerialController::readStatus(std::string& error) {
  std::string reply;
  return exchange("STATUS", reply, error);
}

void PolygonMcuSerialController::adoptDelayReadback() {
  config_.polygon_delay_us = state_.requested_delay_us;
  previous_delay_us_ = state_.delay_us;
  delay_pending_ = state_.delay_us != state_.requested_delay_us;
  config_.polygon_y_amplitude_pm = state_.y_amplitude_supported
      ? std::optional<std::uint32_t>(state_.requested_y_amplitude_pm) : std::nullopt;
  updateStatus();
}

bool PolygonMcuSerialController::verifyDelay(std::string& error) {
  if (state_.requested_delay_us != config_.polygon_delay_us ||
      (state_.delay_us != config_.polygon_delay_us &&
       (!delay_pending_ || state_.delay_us != previous_delay_us_))) {
    status_.device.ready = false;
    error = "Polygon delay changed or MCU reset; Apply Setup and reconnect";
    return false;
  }
  if (state_.delay_us == config_.polygon_delay_us) delay_pending_ = false;
  updateStatus();
  error.clear();
  return true;
}

bool PolygonMcuSerialController::setTriggerDelay(std::uint32_t delay_us, std::string& error) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (delay_us < 1 || delay_us > 3739) {
    error = "Polygon trigger delay must be between 1 and 3739 us"; return false;
  }
  if (!configured_ || !config_.enabled || !status_.device.connected || !transport_->isOpen()) {
    error = "Connect the Polygon scanner before setting its trigger delay"; return false;
  }
  if (!readStatus(error)) return false;
  if (state_.state == "FAULT" || state_.state == "STOPPING" || state_.error != "OK" || state_.shutdown_pending) {
    error = "Wait for Polygon shutdown or clear its reported fault before setting trigger delay"; return false;
  }
  if (!verifyDelay(error)) return false;
  const auto previous = state_.delay_us;
  const auto previous_requested = config_.polygon_delay_us;
  std::string reply;
  if (!exchange("DELAY " + std::to_string(delay_us), reply, error) || !readStatus(error)) return false;
  // ACK confirms the request; the current physical delay may stay old until the next SOS.
  if (state_.requested_delay_us != delay_us ||
      (state_.delay_us != delay_us && state_.delay_us != previous && state_.delay_us != previous_requested) ||
      state_.state == "FAULT" || state_.error != "OK" || state_.shutdown_pending ||
      (state_.state == "IDLE" && state_.delay_us != delay_us))
    return loseConnection("Polygon did not confirm the requested trigger delay", error);
  config_.polygon_delay_us = delay_us;
  previous_delay_us_ = state_.delay_us;
  delay_pending_ = state_.delay_us != delay_us;
  updateStatus();
  error.clear();
  return true;
}

bool PolygonMcuSerialController::setYAmplitude(std::uint32_t amplitude_pm, std::string& error) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (amplitude_pm > 1000) { error = "Polygon Y range must be 0.000..1.000"; return false; }
  if (!configured_ || !config_.enabled || !status_.device.connected || !transport_->isOpen()) {
    error = "Connect Polygon before setting its Y range"; return false;
  }
  if (!readStatus(error)) return false;
  if (!state_.y_amplitude_supported) { error = "This MCU firmware does not report YAMP support"; return false; }
  if (amplitude_pm > state_.y_amplitude_max_pm) { error = "Y range exceeds the MCU's reported maximum"; return false; }
  if (state_.state == "FAULT" || state_.state == "STOPPING" || state_.error != "OK" || state_.shutdown_pending) {
    error = "Wait for Polygon shutdown or clear its fault before changing the Y range"; return false;
  }
  std::string reply;
  if (!exchange(polygonYAmplitudeCommand(amplitude_pm), reply, error) || !readStatus(error)) return false;
  // Match f411_uart.py: the request may await the firmware's next frame flyback.
  if (!state_.y_amplitude_supported || state_.requested_y_amplitude_pm != amplitude_pm ||
      state_.state == "FAULT" || state_.error != "OK" || state_.shutdown_pending ||
      (state_.state == "IDLE" && state_.y_amplitude_pm != amplitude_pm))
    return loseConnection("Polygon did not confirm the requested Y range", error);
  config_.polygon_y_amplitude_pm = amplitude_pm;
  updateStatus();
  error.clear();
  return true;
}

bool PolygonMcuSerialController::startScan(std::string& error) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!config_.enabled || !readStatus(error) || !verifyDelay(error)) return false;
  if (!status_.device.ready || state_.state != "IDLE" || delay_pending_ || status_.y_amplitude_pending) {
    error = "Polygon must be IDLE with its requested settings applied before START; clear a reported fault first";
    return false;
  }
  std::string reply;
  if (!exchange("START", reply, error)) return false;
  // ACK accepts the request. WAIT_POWER/WAIT_SPEED/WAIT_SYNC are shown by status polling.
  status_.scan_enabled = status_.device.running = true;
  status_.device.detail = "Polygon starting; waiting for power, At Speed, MEMS and SOS";
  return true;
}

bool PolygonMcuSerialController::stopLocked(std::string& error) {
  if (!config_.enabled) { error.clear(); return true; }
  std::string reply;
  if (!exchange("STOP", reply, error) || !readStatus(error)) return false;
  if ((state_.state != "IDLE" && state_.state != "FAULT") || state_.shutdown_pending || state_.power_command) {
    error = "Polygon STOP did not confirm completed relay-off sequencing";
    status_.device.ready = false; return false;
  }
  error.clear();
  return true;
}

bool PolygonMcuSerialController::stopScan(std::string& error) {
  std::lock_guard<std::mutex> lock(mutex_);
  return stopLocked(error);
}

void PolygonMcuSerialController::disconnect() {
  std::lock_guard<std::mutex> lock(mutex_);
  std::string ignored;
  if (config_.enabled && transport_->isOpen()) stopLocked(ignored);
  transport_->close();
  status_.device.connected = false;
  connection_verified_ = false;
  status_.device.ready = !config_.enabled;
  delay_pending_ = status_.trigger_delay_pending = false;
  if (!ignored.empty()) status_.device.detail = ignored;
}

bool PolygonMcuSerialController::pollStatus(std::string& error) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!config_.enabled) { error.clear(); return true; }
  if (!readStatus(error)) return false;
  if (!state_.application_mode.empty() && state_.application_mode != "GECKO")
    return loseConnection("H750 application mode changed; reconnect Polygon", error);
  if (state_.mode == "MEMS_ONLY" && state_.state != "IDLE" && state_.state != "FAULT") {
    status_.device.ready = false;
    error = "Polygon requires GECKO mode; MEMS-only operation is active"; return false;
  }
  if (state_.state == "FAULT" || state_.error != "OK") { error = status_.device.detail; return false; }
  return verifyDelay(error);
}

bool PolygonMcuSerialController::clearFault(std::string& error) {
  std::lock_guard<std::mutex> lock(mutex_);
  std::string reply;
  if (!config_.enabled || !readStatus(error)) return false;
  if (state_.shutdown_pending || (state_.state != "IDLE" && state_.state != "FAULT")) {
    error = "Wait for Polygon shutdown before clearing the fault"; return false;
  }
  if (!exchange("CLEAR", reply, error) || !readStatus(error)) return false;
  if (state_.state != "IDLE" || state_.error != "OK") { error = "Polygon fault did not clear"; return false; }
  adoptDelayReadback();
  error.clear();
  return true;
}

bool PolygonMcuSerialController::uploadWaveform(const std::vector<McuWaveformFrame>&,
    std::string& error, const McuUploadProgressCallback&, const CancellationCheck&) {
  error = "Polygon rows are fixed in Gecko firmware; MEMS waveform upload is unavailable";
  return false;
}

}  // namespace fmcw
