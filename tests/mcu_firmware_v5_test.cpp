#include "core/config/config_profile.h"
#include "drivers/mcu/mcu_protocol.h"
#include "drivers/mcu/mcu_serial_controller.h"
#include "drivers/mcu/polygon_mcu_serial_controller.h"

#include <algorithm>
#include <deque>
#include <iostream>
#include <stdexcept>

namespace {
void check(bool value, const char* message) {
  if (!value) throw std::runtime_error(message);
}

// Model the supplied v5 firmware's UART replies without opening a physical port.
class Firmware final : public fmcw::ISerialTransport {
 public:
  bool opened = false, combined = true, running = false, reject_mode = false;
  bool wrong_mode_ack = false, ignore_mode = false, drop_start_ack = false;
  bool wrong_load_count = false;
  unsigned points = 0, delay = 3300, y_amplitude = 500, read_line_calls = 0;
  std::string mode = "WAVEFORM", stop_override, on_start, on_load, after_stop;
  std::vector<std::string> commands;
  std::deque<std::uint8_t> incoming;
  void queue(const std::string& text) {
    const auto bytes = text + "\r\n";
    incoming.insert(incoming.end(), bytes.begin(), bytes.end());
  }
  std::string statusLine() const {
    const bool waveform = mode == "WAVEFORM";
    return "STATUS STATE=" + std::string(running ? "RUNNING" : "IDLE") +
      " ERROR=OK READY=" + (waveform && points == 0 ? "0" : "1") +
      " AT_SPEED=0 REF_HZ=1500 Y_LINES=24 FRAME_SLOTS=25 DELAY_US=" + std::to_string(delay) +
      " REQUESTED_DELAY_US=" + std::to_string(delay) +
      " SOS_PERIOD_US=4000 SOS=100 LINES=96 FRAMES=4 POWER_CMD=" +
      (!waveform && running ? "1" : "0") +
      " SHUTDOWN_PENDING=0 MEMS_EN=0 MEMS_PHASE=OFF LINE_RAMP_US=0 FLYBACK_RAMP_US=500"
      " SOS_PER_SLOT=1 MODE=" + mode +
      " MEMS_SLOTS=0 MEMS_FRAMES=0 INTERNAL_PERIOD_US=0 Y_AMP_PM=" + std::to_string(y_amplitude) +
      " REQUESTED_Y_AMP_PM=" + std::to_string(y_amplitude) + " Y_AMP_MAX_PM=1000" +
      (combined ? " APP_MODE=" + mode + " WAVE_POINTS=" + std::to_string(points) : "");
  }
  bool open(const fmcw::SerialSettings& settings, std::string&) override {
    check(settings.baud_rate == 115200 && settings.stop_bits == 1 &&
          settings.parity == fmcw::SerialParity::None, "UART must use 115200 8N1");
    opened = true; return true;
  }
  void close() override { opened = false; }
  bool isOpen() const override { return opened; }
  bool purge(std::string&) override { incoming.clear(); return true; }
  bool write(const std::vector<std::uint8_t>& bytes, std::string& error) override {
    if (!opened) { error = "closed"; return false; }
    std::string text(bytes.begin(), bytes.end());
    std::size_t begin = 0, end = 0;
    while ((end = text.find('\n', begin)) != std::string::npos) {
      const auto command = text.substr(begin, end - begin); begin = end + 1;
      if (command.empty()) continue;
      commands.push_back(command);
      if (command == "STOP") {
        running = false;
        queue(stop_override.empty() ? "ACK:STOP," + std::to_string(points) : stop_override);
        if (!after_stop.empty()) queue(after_stop);
      } else if (command.rfind("MODE ", 0) == 0) {
        if (!combined || reject_mode) queue("ERR:UNKNOWN_CMD:" + command);
        else {
          if (!ignore_mode) mode = command.substr(5);
          queue(wrong_mode_ack ? "ACK:MODE INVALID" : "ACK:" + command);
        }
      } else if (command == "STATUS") queue(statusLine());
      else if (command == "CLR") { points = 0; queue("ACK:CLR"); }
      else if (command.rfind("DATA,", 0) == 0) ++points;
      else if (command == "LOAD_DONE") {
        if (!on_load.empty()) queue(on_load);
        queue("ACK:LOAD_DONE," + std::to_string(points + (wrong_load_count ? 1 : 0)));
      } else if (command == "START") {
        running = true;
        if (!on_start.empty()) queue(on_start);
        if (!drop_start_ack) queue("ACK:START");
      } else if (command.rfind("DELAY ", 0) == 0) {
        delay = std::stoul(command.substr(6));
        queue("ACK:DELAY REQUESTED_US=" + std::to_string(delay));
      }
    }
    error.clear(); return true;
  }
  bool readExact(std::size_t count, std::vector<std::uint8_t>& data,
                 std::chrono::milliseconds, std::string& error) override {
    if (incoming.size() < count) { error = "UART response timeout"; return false; }
    data.clear();
    while (count--) { data.push_back(incoming.front()); incoming.pop_front(); }
    error.clear(); return true;
  }
  bool readLine(std::string&, std::chrono::milliseconds, std::string&) override {
    ++read_line_calls;
    throw std::runtime_error("Must use bounded byte reader for long v5 STATUS");
  }
  unsigned sent(const std::string& command) const {
    return static_cast<unsigned>(std::count(commands.begin(), commands.end(), command));
  }
};

fmcw::SystemConfig config(bool polygon = false) {
  auto value = fmcw::makeAts9371QualificationSimulatorConfig();
  value.mcu.enabled = value.mcu.require_ack = true;
  value.mcu.scanner_type = polygon ? fmcw::ScannerType::Polygon : fmcw::ScannerType::MemsMirror;
  value.mcu.port = "V5_FAKE_UART";
  value.mcu.polygon_delay_us = 3300;
  value.scan.bidirectional = false;
  value.scan.y_line_count = value.digitizer.b_scan_count = 24;
  value.digitizer.records_per_buffer = value.digitizer.a_scan_count = value.scan.x_pixel_count = 798;
  return value;
}
std::vector<fmcw::McuWaveformFrame> frames() {
  std::vector<fmcw::McuWaveformFrame> value(16);
  value[0].trigger = value[0].logical_trigger = true;
  value[8].trigger = value[8].logical_trigger = true;
  return value;
}
void connectedAndLoaded(fmcw::McuSerialController& controller) {
  std::string error;
  check(controller.configure(config(), error) && controller.connect(error), "v5 waveform must connect");
  check(!controller.status().device.ready, "Connection without owned waveform must require upload");
  check(controller.uploadWaveform(frames(), error), "v5 upload must verify LOAD_DONE and STATUS");
}
void checkParser() {
  Firmware firmware;
  fmcw::PolygonMcuState parsed;
  std::string error;
  const auto line = firmware.statusLine();
  check(line.size() > 255 && fmcw::parsePolygonStatus(line, parsed, error) &&
        parsed.application_mode == "WAVEFORM", "Long WAVEFORM STATUS must parse");
  check(!fmcw::parsePolygonStatus(line + " APP_MODE=GECKO", parsed, error), "Duplicate fields must fail");
  for (const auto count : {"", "-1", "15001", "4294967296", "12x"}) {
    const auto malformed = line.substr(0, line.rfind("WAVE_POINTS=")) + "WAVE_POINTS=" + count;
    check(!fmcw::parsePolygonStatus(malformed, parsed, error), "Invalid waveform count must fail");
  }
  auto mismatch = line;
  mismatch.replace(mismatch.find("APP_MODE=WAVEFORM"), 17, "APP_MODE=GECKO");
  check(!fmcw::parsePolygonStatus(mismatch, parsed, error), "Mode/readback mismatch must fail");
  firmware.mode = "GECKO"; firmware.combined = false;
  check(fmcw::parsePolygonStatus(firmware.statusLine(), parsed, error) && parsed.application_mode.empty(),
        "Original Gecko STATUS must remain compatible");
  for (const auto text : {"ACK:STOP,", "ACK:STOP,-1", "ACK:STOP,12x", "ACK:STOP,4294967296"})
    check(!fmcw::McuProtocol::parseResponse(text).acknowledged, "ACK count must be strictly decimal uint32");
}
void checkPolygon() {
  std::string error;
  auto firmware = std::make_shared<Firmware>();
  fmcw::PolygonMcuSerialController controller(firmware);
  const auto settings = config(true);
  check(controller.configure(settings, error) && controller.connect(error), "v5 Polygon must connect");
  check(firmware->commands == std::vector<std::string>{"STATUS", "STOP", "MODE GECKO", "STATUS"},
        "Polygon handshake must match supplied Python client without START or settings writes");
  check(controller.status().trigger_delay_us == 3300 && settings.digitizer.records_per_buffer == 798,
        "3300 us phase and 798 records must remain independent");
  check(controller.startScan(error) && controller.pollStatus(error) && controller.stopScan(error),
        "v5 count-bearing STOP must complete Polygon lifecycle");
  check(firmware->sent("START") == 1 && firmware->read_line_calls == 0, "START must be sent once");
  for (const auto reply : {"ACK:STOP,-1", "ACK:STOP,15001", "ACK:STOP,", "ACK:STOP,abc"}) {
    auto bad = std::make_shared<Firmware>(); bad->stop_override = reply;
    fmcw::PolygonMcuSerialController scanner(bad);
    check(scanner.configure(settings, error) && !scanner.connect(error) && bad->sent("START") == 0,
          "Invalid STOP count must prevent v5 mode selection");
  }
  for (const unsigned count : {0U, 15000U}) {
    auto boundary = std::make_shared<Firmware>(); boundary->points = count;
    fmcw::PolygonMcuSerialController scanner(boundary);
    check(scanner.configure(settings, error) && scanner.connect(error), "STOP count bounds must be accepted");
  }
  auto legacy = std::make_shared<Firmware>(); legacy->combined = false; legacy->mode = "GECKO";
  legacy->stop_override = "ACK:STOP";
  fmcw::PolygonMcuSerialController old(legacy);
  check(old.configure(settings, error) && old.connect(error) &&
        legacy->commands == std::vector<std::string>{"STATUS"} && old.stopScan(error),
        "F411/G474 must keep STATUS-only connection and bare STOP ACK compatibility");
  firmware->mode = "WAVEFORM";
  check(!controller.pollStatus(error) && !firmware->opened, "External application mode change must invalidate Polygon");
}
void checkWaveform() {
  std::string error;
  auto firmware = std::make_shared<Firmware>();
  fmcw::McuSerialController controller(firmware);
  connectedAndLoaded(controller);
  check(firmware->commands[0] == "STOP" && firmware->commands[1] == "MODE WAVEFORM" &&
        firmware->commands[2] == "STATUS", "Waveform handshake must match supplied Python client");
  check(controller.startScan(error) && controller.pollStatus(error) && controller.stopScan(error) &&
        controller.status().device.ready && controller.startScan(error) && controller.stopScan(error),
        "Verified waveform must survive confirmed STOP and restart");
  controller.disconnect();
  check(controller.connect(error) && controller.status().device.ready, "Unchanged readback may retain owned waveform");
  controller.disconnect(); firmware->points = 0;
  check(controller.connect(error) && !controller.status().device.ready && !controller.startScan(error),
        "Reset RAM must require fresh upload after reconnect");
  auto legacy = std::make_shared<Firmware>(); legacy->combined = false;
  fmcw::McuSerialController old(legacy);
  connectedAndLoaded(old);
  check(old.startScan(error) && old.stopScan(error), "Explicit UNKNOWN_CMD MODE must preserve original H750");
  for (const bool ignore : {false, true}) {
    auto bad = std::make_shared<Firmware>(); bad->mode = "GECKO";
    bad->ignore_mode = ignore; bad->wrong_mode_ack = !ignore;
    fmcw::McuSerialController scanner(bad);
    check(scanner.configure(config(), error) && !scanner.connect(error) && !bad->opened,
          "Wrong mode ACK or readback must fail without legacy fallback");
  }
  auto bad_count = std::make_shared<Firmware>(); bad_count->wrong_load_count = true;
  fmcw::McuSerialController scanner(bad_count);
  check(scanner.configure(config(), error) && scanner.connect(error) &&
        !scanner.uploadWaveform(frames(), error) && !scanner.status().device.ready,
        "LOAD_DONE count mismatch must invalidate waveform");
}
void checkRuntimeErrors() {
  std::string error;
  for (const auto fault : {"ERR:PLAYBACK_OVERRUN", "ERR:PLAYBACK_SPI", "BOOT:H750_V5"}) {
    auto firmware = std::make_shared<Firmware>();
    fmcw::McuSerialController controller(firmware); connectedAndLoaded(controller);
    check(controller.startScan(error), "Fault fixture must start");
    firmware->queue(fault);
    check(!controller.pollStatus(error) && !controller.status().device.ready && !controller.loadedWaveform(),
          "Asynchronous playback error/reset must invalidate owned waveform");
    if (firmware->opened) check(controller.stopScan(error), "Playback fault must still permit confirmed STOP");
  }
  for (const auto fault : {"ERR:PLAYBACK_SPI", "BOOT:H750_V5"}) {
    auto firmware = std::make_shared<Firmware>(); firmware->on_load = fault;
    fmcw::McuSerialController controller(firmware);
    check(controller.configure(config(), error) && controller.connect(error) &&
          !controller.uploadWaveform(frames(), error) && !controller.status().device.ready,
          "Playback error/reset during LOAD_DONE must require upload again");
  }
  auto firmware = std::make_shared<Firmware>();
  fmcw::McuSerialController controller(firmware); connectedAndLoaded(controller);
  firmware->queue("ERR:PLAYBACK_OVERRUN");
  check(controller.stopScan(error) && firmware->sent("STOP") >= 3,
        "Previously queued playback error must not prevent transmitting and confirming STOP");
  check(!controller.status().device.ready && controller.uploadWaveform(frames(), error),
        "Even a confirmed STOP must require re-upload after a playback error");
  firmware->after_stop = "ERR:PLAYBACK_SPI";
  check(controller.stopScan(error) && !controller.status().device.ready,
        "Playback error after STOP ACK must preserve confirmed idle and require upload again");
  firmware->after_stop.clear();
  check(controller.uploadWaveform(frames(), error), "Post-STOP error fixture must recover through upload");
  firmware->drop_start_ack = true;
  check(!controller.startScan(error) && firmware->sent("START") == 1 && !controller.status().device.ready,
        "START timeout must invalidate readiness and never retry motion");
}
} // namespace

int main() {
  try { checkParser(); checkPolygon(); checkWaveform(); checkRuntimeErrors(); }
  catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
  std::cout << "H750 v5 and original MCU protocol regressions passed\n";
}
