#include "core/acquisition/acquisition_session.h"
#include "core/config/config_profile.h"
#include "core/config/config_validation.h"
#include "drivers/mcu/polygon_mcu_serial_controller.h"
#include "drivers/runtime_adapter_factory.h"
#include "drivers/simulator/fake_digitizer.h"
#include "drivers/simulator/fake_edfa.h"

#include <algorithm>
#include <deque>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace {
void check(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

class FakeUart final : public fmcw::ISerialTransport {
 public:
  bool opened = false, bad_start_ack = false, incomplete_stop = false, timeout = false;
  bool defer_delay = false, bad_delay_ack = false, wrong_delay_readback = false, extended_status = false;
  bool large_counters = false, append_missing_newline = true, status_before_start_ack = false;
  bool blank_status_stream = false;
  bool apply_previous_on_delay = false;
  bool defer_y_amplitude = false, bad_y_ack = false, wrong_y_readback = false;
  unsigned y_amplitude = 500, requested_y_amplitude = 500, y_amplitude_max = 1000;
  unsigned opens = 0, delay = 500, requested_delay = 500, sos_per_slot = 1;
  unsigned read_line_calls = 0, read_exact_calls = 0;
  std::string mode = "GECKO";
  std::string state = "IDLE", fault = "OK";
  std::string extra_status_fields, before_status, before_start_ack, status_ending = "\r\n";
  std::string delay_error;
  std::vector<std::string> writes;
  std::deque<std::string> replies;
  std::deque<std::uint8_t> incoming;
  std::function<void()> on_start;
  std::string statusLine() const {
    return "STATUS STATE=" + state + " ERROR=" + fault +
        " READY=1 AT_SPEED=1 REF_HZ=1500 Y_LINES=24 FRAME_SLOTS=25 DELAY_US=" +
        std::to_string(delay) + " REQUESTED_DELAY_US=" + std::to_string(requested_delay) +
        " SOS_PERIOD_US=4000 SOS=" + (large_counters ? "4294967295" : "100") +
        " LINES=" + (large_counters ? "4294967295" : "96") +
        " FRAMES=" + (large_counters ? "4294967295" : "4") + " POWER_CMD=" +
        ((state == "IDLE" || state == "FAULT") ? "0" : "1") +
        " SHUTDOWN_PENDING=" + (state == "STOPPING" ? "1" : "0") +
        (extended_status ? " MEMS_EN=0 MEMS_PHASE=OFF LINE_RAMP_US=0 FLYBACK_RAMP_US=500 SOS_PER_SLOT=" +
            std::to_string(sos_per_slot) + " MODE=" + mode +
            " MEMS_SLOTS=4294967295 MEMS_FRAMES=4294967295 INTERNAL_PERIOD_US=" +
            std::to_string(mode == "MEMS_ONLY" ? 4000U * sos_per_slot : 0U) +
            " Y_AMP_PM=" + std::to_string(y_amplitude) +
            " REQUESTED_Y_AMP_PM=" + std::to_string(requested_y_amplitude) +
            " Y_AMP_MAX_PM=" + std::to_string(y_amplitude_max) : "") +
        extra_status_fields + status_ending;
  }
  bool open(const fmcw::SerialSettings& settings, std::string&) override {
    check(settings.baud_rate == 115200 && settings.parity == fmcw::SerialParity::None &&
          settings.stop_bits == 1, "Wrong Polygon UART settings");
    ++opens; opened = true; return true;
  }
  void close() override { opened = false; }
  bool isOpen() const override { return opened; }
  bool purge(std::string&) override { replies.clear(); incoming.clear(); return true; }
  bool write(const std::vector<std::uint8_t>& data, std::string&) override {
    const std::string command(data.begin(), data.end());
    writes.push_back(command);
    if (command == "STATUS\n") {
      if (!before_status.empty()) { replies.push_back(std::move(before_status)); before_status.clear(); }
      if (!blank_status_stream) replies.push_back(statusLine());
    }
    else if (command.rfind("DELAY ", 0) == 0) {
      if (!delay_error.empty()) { replies.push_back(delay_error); return true; }
      if (apply_previous_on_delay) { delay = requested_delay; apply_previous_on_delay = false; }
      requested_delay = static_cast<unsigned>(std::stoul(command.substr(6)));
      if (!defer_delay || state == "IDLE") delay = requested_delay;
      replies.push_back("ACK:DELAY REQUESTED_US=" + std::to_string(requested_delay + (bad_delay_ack ? 1U : 0U)));
      if (wrong_delay_readback) ++requested_delay;
    } else if (command.rfind("YAMP ", 0) == 0) {
      requested_y_amplitude = static_cast<unsigned>(std::stoul(command.substr(5, 1)) * 1000U +
                                                   std::stoul(command.substr(7, 3)));
      if (!defer_y_amplitude || state == "IDLE") y_amplitude = requested_y_amplitude;
      replies.push_back("ACK:YAMP REQUESTED_PM=" + std::to_string(requested_y_amplitude + (bad_y_ack ? 1U : 0U)) +
                        " APPLIED_PM=" + std::to_string(y_amplitude));
      if (wrong_y_readback) ++requested_y_amplitude;
    } else if (command == "START\n") {
      if (on_start) on_start();
      mode = "GECKO";
      state = "WAIT_POWER";
      if (!before_start_ack.empty()) replies.push_back(before_start_ack);
      if (status_before_start_ack) replies.push_back(statusLine());
      replies.push_back(bad_start_ack ? "ACK:STOP" : "ACK:START");
    } else if (command == "STOP\n") {
      state = incomplete_stop ? "STOPPING" : (fault == "OK" ? "IDLE" : "FAULT");
      if (state == "IDLE") delay = requested_delay;
      replies.push_back("ACK:STOP");
    } else if (command == "CLEAR\n") {
      state = "IDLE"; fault = "OK"; replies.push_back("ACK:CLEAR");
    }
    return true;
  }
  bool readExact(std::size_t count, std::vector<std::uint8_t>& data, std::chrono::milliseconds,
                 std::string& error) override {
    ++read_exact_calls;
    data.clear();
    while (data.size() < count) {
      if (timeout) { error = "UART response timeout"; return false; }
      if (incoming.empty()) {
        if (replies.empty()) {
          if (!blank_status_stream) { error = "UART response timeout"; return false; }
          incoming.push_back('\n');
        } else {
          auto reply = std::move(replies.front()); replies.pop_front();
          if (append_missing_newline && (reply.empty() || reply.back() != '\n')) reply.push_back('\n');
          incoming.insert(incoming.end(), reply.begin(), reply.end());
        }
        if (incoming.empty()) continue;
      }
      data.push_back(incoming.front()); incoming.pop_front();
    }
    error.clear(); return true;
  }
  bool readLine(std::string& line, std::chrono::milliseconds timeout, std::string& error) override {
    // Match the production transport's short ACK reader. Long STATUS fixtures
    // must exercise the Polygon driver's bounded byte framer instead.
    ++read_line_calls;
    line.clear();
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
      std::vector<std::uint8_t> byte;
      if (!readExact(1, byte, std::chrono::milliseconds(1), error)) return false;
      const auto ch = byte.front();
      if (ch == '\n') { error.clear(); return true; }
      if (ch == '\r') continue;
      if (line.size() >= 255U) { error = "Serial response line exceeds 255 bytes"; return false; }
      line.push_back(static_cast<char>(ch));
    }
    error = "UART response timeout"; return false;
  }
};

fmcw::SystemConfig polygonConfig() {
  auto config = fmcw::makeAts9371QualificationSimulatorConfig();
  config.mcu.enabled = true;
  config.mcu.scanner_type = fmcw::ScannerType::Polygon;
  config.mcu.port = "TEST_UART";
  config.mcu.polygon_delay_us = 700;
  config.digitizer.records_per_buffer = config.digitizer.a_scan_count = config.scan.x_pixel_count = 600;
  config.scan.y_line_count = config.digitizer.b_scan_count = 24;
  return config;
}

void checkYAmplitudeControl() {
  auto config = polygonConfig();
  config.digitizer.records_per_buffer = config.digitizer.a_scan_count = config.scan.x_pixel_count = 798;
  config.mcu.polygon_delay_us = 3300;
  auto uart = std::make_shared<FakeUart>();
  uart->extended_status = true;
  uart->delay = uart->requested_delay = 3300;
  uart->y_amplitude = uart->requested_y_amplitude = 300;
  fmcw::PolygonMcuSerialController scanner(uart);
  std::string error;
  check(scanner.configure(config, error) && scanner.connect(error) && scanner.status().y_amplitude_supported &&
        scanner.status().y_amplitude_pm == 300 && uart->writes == std::vector<std::string>{"STATUS\n"},
        "Connect must read the existing YAMP setting without changing MEMS travel");
  for (const auto amplitude : {0U, 10U, 300U, 1000U}) {
    check(scanner.setYAmplitude(amplitude, error) && scanner.status().y_amplitude_pm == amplitude &&
          scanner.status().requested_y_amplitude_pm == amplitude && !scanner.status().y_amplitude_pending,
          "Idle YAMP must apply exact integer thousandths, including center hold and full travel");
    check(std::count(uart->writes.begin(), uart->writes.end(), fmcw::polygonYAmplitudeCommand(amplitude) + "\n") == 1,
          "Each explicit YAMP request must be transmitted exactly once");
  }
  check(!scanner.setYAmplitude(1001, error), "YAMP must reject out-of-range input");
  check(scanner.startScan(error), "YAMP fixture must start without changing the measured delay");
  uart->state = "RUNNING"; uart->defer_y_amplitude = true;
  check(scanner.setYAmplitude(300, error) && scanner.status().y_amplitude_pending &&
        scanner.status().y_amplitude_pm == 1000 && scanner.status().requested_y_amplitude_pm == 300,
        "A running YAMP ACK accepts the request while preserving the current frame's applied range");
  check(scanner.setYAmplitude(700, error) && scanner.status().requested_y_amplitude_pm == 700,
        "A later YAMP request may replace one waiting for frame flyback");
  uart->y_amplitude = 700;
  check(scanner.pollStatus(error) && !scanner.status().y_amplitude_pending && scanner.status().y_amplitude_pm == 700,
        "STATUS must report when the firmware applies the new Y range");
  check(uart->delay == 3300 && config.digitizer.records_per_buffer == 798,
        "Y range changes must not change trigger delay or acquisition record count");
  check(scanner.stopScan(error), "YAMP fixture must preserve confirmed STOP");
  uart->y_amplitude_max = 700;
  const auto maximum_writes = uart->writes.size();
  check(!scanner.setYAmplitude(701, error) && uart->writes.size() == maximum_writes + 1,
        "YAMP must obey the MCU's reported maximum before sending a command");

  auto legacy_uart = std::make_shared<FakeUart>();
  fmcw::PolygonMcuSerialController legacy(legacy_uart);
  check(legacy.configure(config, error) && legacy.connect(error) && !legacy.status().y_amplitude_supported,
        "Older firmware must remain usable without YAMP support");
  const auto legacy_writes = legacy_uart->writes.size();
  check(!legacy.setYAmplitude(300, error) && legacy_uart->writes.size() == legacy_writes + 1 && legacy_uart->isOpen(),
        "Unsupported firmware must not receive a YAMP command or lose its connection");

  for (const bool wrong_readback : {false, true}) {
    auto bad_uart = std::make_shared<FakeUart>(); bad_uart->extended_status = true;
    fmcw::PolygonMcuSerialController bad(bad_uart);
    check(bad.configure(config, error) && bad.connect(error), "Bad YAMP reply fixture must connect");
    bad_uart->bad_y_ack = !wrong_readback; bad_uart->wrong_y_readback = wrong_readback;
    check(!bad.setYAmplitude(300, error) && !bad_uart->isOpen() &&
          std::count(bad_uart->writes.begin(), bad_uart->writes.end(), "YAMP 0.300\n") == 1 &&
          error.find("unconfirmed") != std::string::npos,
          "Wrong YAMP ACK or readback must invalidate the stream without retrying the movement request");
  }
  std::uint32_t requested = 0, applied = 0;
  check(fmcw::parsePolygonYAmplitudeAck("ACK:YAMP REQUESTED_PM=300 APPLIED_PM=500", requested, applied) &&
        requested == 300 && applied == 500 &&
        !fmcw::parsePolygonYAmplitudeAck("ACK:YAMP REQUESTED_PM=1001 APPLIED_PM=500", requested, applied) &&
        !fmcw::parsePolygonYAmplitudeAck("ACK:YAMP REQUESTED_PM=300 APPLIED_PM=500 EXTRA=1", requested, applied),
        "YAMP ACK parsing must match the Python tester's exact fields and bounds");
}

void checkResponseFraming(const fmcw::SystemConfig& config) {
  std::string error;
  auto firmware_uart = std::make_shared<FakeUart>();
  firmware_uart->extended_status = firmware_uart->large_counters = true;
  firmware_uart->before_status = "\r\n\nMCU diagnostic: USART1 ready\r\nBOOT:FMCW_F411_GECKO_V3_FAST_YAMP_SOS_COMMIT_MODE0\r\n";
  firmware_uart->status_before_start_ack = true;
  firmware_uart->before_start_ack = "MCU diagnostic: START accepted for processing\r\n";
  check(firmware_uart->statusLine().size() > 255U && firmware_uart->statusLine().size() < 896U,
        "The regression fixture must contain a real extended firmware STATUS longer than the shared ACK limit");
  fmcw::PolygonMcuSerialController firmware(firmware_uart);
  check(firmware.configure(config, error) && firmware.connect(error) && firmware.startScan(error),
        "Extended F411 STATUS and startup CR/LF fragments must not fail Connect or START");
  firmware_uart->state = "RUNNING";
  check(firmware.pollStatus(error) && firmware.setTriggerDelay(3300U, error) &&
        firmware.status().trigger_delay_us == 3300U && firmware.stopScan(error),
        "Long STATUS must support polling, UART delay readback and confirmed STOP");
  check(firmware_uart->read_line_calls == 0U && firmware_uart->read_exact_calls > 255U &&
        std::count(firmware_uart->writes.begin(), firmware_uart->writes.end(), "START\n") == 1,
        "Polygon must frame bounded raw bytes without the 255-byte reader or a START retry");

  auto boundary_uart = std::make_shared<FakeUart>();
  boundary_uart->extended_status = true;
  boundary_uart->extra_status_fields = " PAD=" + std::string(1025U - boundary_uart->statusLine().size() - 5U, 'A');
  check(boundary_uart->statusLine().size() == 1025U, "Python's 1024-byte line bound excludes LF and includes CR");
  fmcw::PolygonMcuSerialController boundary(boundary_uart);
  check(boundary.configure(config, error) && boundary.connect(error) && boundary.pollStatus(error),
        "A complete response at the declared wire-byte bound must be accepted");

  auto oversized_uart = std::make_shared<FakeUart>();
  fmcw::PolygonMcuSerialController oversized(oversized_uart);
  check(oversized.configure(config, error) && oversized.connect(error), "Oversize fixture could not connect");
  oversized_uart->extra_status_fields = " PAD=" + std::string(1026U - oversized_uart->statusLine().size() - 5U, 'A');
  const auto before_oversize = oversized_uart->writes.size();
  check(!oversized.pollStatus(error) && !oversized_uart->isOpen() && !oversized.status().device.ready &&
        error.find("1024") != std::string::npos && error.find("unconfirmed") != std::string::npos &&
        oversized_uart->writes.size() == before_oversize + 2U && oversized_uart->writes.back() == "\nSTOP\n",
        "An oversized line must close the stream with one best-effort STOP, without accepting its prefix");

  auto truncated_uart = std::make_shared<FakeUart>();
  fmcw::PolygonMcuSerialController truncated(truncated_uart);
  check(truncated.configure(config, error) && truncated.connect(error), "Truncation fixture could not connect");
  truncated_uart->append_missing_newline = false;
  truncated_uart->status_ending.clear();
  check(!truncated.pollStatus(error) && !truncated_uart->isOpen() && !truncated.status().device.ready &&
        error.find("unconfirmed") != std::string::npos && truncated_uart->writes.back() == "\nSTOP\n",
        "A syntactically valid STATUS prefix without LF must not be accepted as a complete response");

  auto partial_ack_uart = std::make_shared<FakeUart>();
  fmcw::PolygonMcuSerialController partial_ack(partial_ack_uart);
  check(partial_ack.configure(config, error) && partial_ack.connect(error), "Partial-ACK fixture could not connect");
  partial_ack_uart->append_missing_newline = false;
  check(!partial_ack.startScan(error) && !partial_ack_uart->isOpen() &&
        std::count(partial_ack_uart->writes.begin(), partial_ack_uart->writes.end(), "START\n") == 1 &&
        partial_ack_uart->writes.back() == "\nSTOP\n", "A truncated ACK must not authorize or retry START");

  auto reset_uart = std::make_shared<FakeUart>();
  fmcw::PolygonMcuSerialController reset(reset_uart);
  check(reset.configure(config, error) && reset.connect(error), "BOOT fixture could not connect");
  reset_uart->before_start_ack = "BOOT:FMCW_F411_GECKO_V3_FAST_YAMP_SOS_COMMIT_MODE0\r\n";
  check(!reset.startScan(error) && !reset_uart->isOpen() && error.find("reset during START") != std::string::npos &&
        error.find("unconfirmed") != std::string::npos && reset_uart->writes.back() == "\nSTOP\n",
        "BOOT during START must revoke the stream even when a matching ACK follows");

  for (const auto* receive_error : {"ERR:UART_RX", "ERR:RX_OVERFLOW"}) {
    auto lost_uart = std::make_shared<FakeUart>();
    fmcw::PolygonMcuSerialController lost(lost_uart);
    check(lost.configure(config, error) && lost.connect(error), "Receive-error fixture could not connect");
    lost_uart->before_start_ack = std::string(receive_error) + "\r\n";
    check(!lost.startScan(error) && !lost_uart->isOpen() && error.find(receive_error) != std::string::npos &&
          error.find("unconfirmed") != std::string::npos && lost_uart->writes.back() == "\nSTOP\n" &&
          std::count(lost_uart->writes.begin(), lost_uart->writes.end(), "START\n") == 1,
          "The Python client's fatal UART receive errors must close the link without retrying START");
  }

  for (const auto& malformed : {std::string("BROKEN\rX\n"), std::string("STATUS \0\n", 9)}) {
    auto malformed_uart = std::make_shared<FakeUart>();
    malformed_uart->before_status = malformed;
    fmcw::PolygonMcuSerialController invalid(malformed_uart);
    check(invalid.configure(config, error) && !invalid.connect(error) && !malformed_uart->isOpen() &&
          error.find("unconfirmed") != std::string::npos && malformed_uart->writes.back() == "\nSTOP\n",
          "Malformed framing must fail instead of resynchronizing to a later STATUS and hiding stream corruption");
  }

  auto chatter_uart = std::make_shared<FakeUart>();
  fmcw::PolygonMcuSerialController chatter(chatter_uart);
  check(chatter.configure(config, error) && chatter.connect(error), "Chatter fixture could not connect");
  chatter_uart->blank_status_stream = true;
  const auto started = std::chrono::steady_clock::now();
  check(!chatter.pollStatus(error) && !chatter_uart->isOpen() && error.find("unconfirmed") != std::string::npos,
        "Endless empty lines must exhaust the original command deadline and close the stream");
  check(std::chrono::steady_clock::now() - started < std::chrono::milliseconds(2500),
        "Reading empty lines must not restart the response timeout");
  check(std::chrono::steady_clock::now() - started >= std::chrono::milliseconds(1400),
        "The response budget must match the Python client's 1.5-second default");
}

void checkMeasuredSetup() {
  auto config = polygonConfig();
  config.digitizer.records_per_buffer = config.digitizer.a_scan_count = config.scan.x_pixel_count = 798;
  config.mcu.polygon_delay_us = 3300;
  check(!fmcw::ConfigValidator::validate(config).hasErrors(),
        "The measured 798-record / 3300-us setup must not be rejected by an invented DAQ timing limit");
  auto uart = std::make_shared<FakeUart>();
  uart->extended_status = true;
  uart->delay = uart->requested_delay = 3300;
  fmcw::PolygonMcuSerialController scanner(uart);
  fmcw::FakeDigitizer digitizer;
  fmcw::FakeEdfaController edfa;
  fmcw::AcquisitionSession session(digitizer, edfa, scanner);
  std::string error;
  check(session.configure(config, 1, error) && session.connect(error) && session.start(error),
        "The measured 798-record / 3300-us setup must configure, connect and start");
  check(std::none_of(uart->writes.begin(), uart->writes.end(), [](const std::string& command) {
          return command.rfind("DELAY ", 0) == 0;
        }), "Connecting and starting must not overwrite the MCU verification tool's existing delay");
  fmcw::RawFrameBatchPtr batch;
  check(session.waitForBatch(batch, std::chrono::milliseconds(200), error) == fmcw::FrameWaitResult::FrameReady &&
        batch && batch->records.size() == 798 && uart->requested_delay == 3300 &&
        config.digitizer.records_per_buffer == 798 && config.scan.x_pixel_count == 798,
        "Starting the measured setup must preserve all 798 records and the 3300-us MCU setting");
  check(session.stop(error), "The measured setup fixture must still confirm STOP");
}

std::string changedField(std::string line, const std::string& key, const std::string& replacement) {
  const auto begin = line.find(" " + key + "=");
  check(begin != std::string::npos, "STATUS mutation fixture is missing its field");
  const auto end = line.find_first_of(" \r\n", begin + 1U);
  line.replace(begin, end - begin, replacement.empty() ? "" : " " + key + "=" + replacement);
  return line;
}

void checkPythonStatusExtensions() {
  FakeUart uart;
  uart.extended_status = true;
  const auto valid = uart.statusLine();
  fmcw::PolygonMcuState state;
  std::string error;
  check(fmcw::parsePolygonStatus(valid, state, error), "Current F411 Python-compatible STATUS must parse");
  auto g474 = changedField(valid, "Y_AMP_PM", "");
  g474 = changedField(g474, "REQUESTED_Y_AMP_PM", "");
  g474 = changedField(g474, "Y_AMP_MAX_PM", "");
  check(fmcw::parsePolygonStatus(g474, state, error), "The G474 Python STATUS without optional YAMP fields must remain supported");
  const std::pair<const char*, const char*> invalid[] = {
      {"MEMS_EN", "2"}, {"MEMS_PHASE", "UNKNOWN"}, {"LINE_RAMP_US", "3800"},
      {"MEMS_FRAMES", ""}, {"INTERNAL_PERIOD_US", "4000"},
      {"Y_AMP_PM", "1001"}, {"REQUESTED_Y_AMP_PM", ""}, {"Y_AMP_MAX_PM", "0"},
      {"READY", "00000000000"}, {"SOS_PER_SLOT", "65536"}};
  for (const auto& field : invalid)
    check(!fmcw::parsePolygonStatus(changedField(valid, field.first, field.second), state, error),
          "Incomplete or invalid optional STATUS groups must fail as in the Python tester");
  uart.sos_per_slot = 3;
  check(fmcw::parsePolygonStatus(uart.statusLine(), state, error) && state.sos_per_slot == 3,
        "The Python protocol permits SOS dividers other than the currently built fast/slow profiles");
  uart.sos_per_slot = 25;
  check(fmcw::parsePolygonStatus(changedField(uart.statusLine(), "LINE_RAMP_US", "80000"), state, error),
        "Slow-profile MEMS ramp validation must use the firmware-reported divider");
}

void checkConnectBaseline(const fmcw::SystemConfig& profile) {
  auto uart = std::make_shared<FakeUart>();
  uart->extended_status = true;
  uart->delay = 3100; uart->requested_delay = 3300;
  fmcw::PolygonMcuSerialController scanner(uart);
  std::string error;
  check(scanner.configure(profile, error) && scanner.connect(error) &&
        uart->writes == std::vector<std::string>{"STATUS\n"} &&
        scanner.status().trigger_delay_us == 3100 && scanner.status().requested_trigger_delay_us == 3300 &&
        scanner.status().trigger_delay_pending && scanner.pollStatus(error),
        "Connect must preserve and expose the MCU's different applied/requested baseline without sending DELAY");
  check(!scanner.startScan(error), "Acquisition must not treat a pending MCU setting as already applied");
  check(scanner.setTriggerDelay(3300, error) && scanner.status().trigger_delay_us == 3300 &&
        !scanner.status().trigger_delay_pending,
        "Resending the same requested absolute value in IDLE must apply it, as in the verification tool");
  uart->state = "FAULT"; uart->fault = "SOS_TIMEOUT";
  uart->delay = 2200; uart->requested_delay = 2300;
  const auto before_clear = uart->writes.size();
  check(scanner.clearFault(error) && uart->writes.size() == before_clear + 3U &&
        scanner.status().trigger_delay_us == 2200 && scanner.status().requested_trigger_delay_us == 2300 &&
        scanner.status().trigger_delay_pending &&
        std::none_of(uart->writes.begin() + before_clear, uart->writes.end(), [](const std::string& command) {
          return command.rfind("DELAY ", 0) == 0;
        }), "CLEAR must adopt the returned MCU baseline and must not overwrite it with an automatic DELAY");
  check(scanner.setTriggerDelay(2300, error) && scanner.status().trigger_delay_us == 2300,
        "A pending setting after CLEAR must remain an explicit UART operation");
}

void checkClosedLinkReconfiguration() {
  auto config = polygonConfig();
  config.digitizer.records_per_buffer = config.digitizer.a_scan_count = config.scan.x_pixel_count = 798;
  config.mcu.polygon_delay_us = 3300;
  std::string error;

  auto active_uart = std::make_shared<FakeUart>();
  active_uart->extended_status = true;
  active_uart->delay = active_uart->requested_delay = 3300;
  active_uart->state = "RUNNING";
  fmcw::PolygonMcuSerialController active(active_uart);
  check(active.configure(config, error) && !active.connect(error) && !active_uart->isOpen() &&
        active.status().scan_enabled && !active.status().device.connected,
        "Refusing an already active MCU must keep its last motion state unconfirmed while closing the link");
  const auto rejected_writes = active_uart->writes.size();
  check(active.configure(config, error) && active_uart->writes.size() == rejected_writes &&
        active_uart->state == "RUNNING" && !active.status().device.ready && !active.status().device.connected,
        "A closed active-status cache must not prevent local configuration or pretend to stop the MCU");
  check(!active.startScan(error) && active_uart->writes.size() == rejected_writes,
        "Reconfiguration must not authorize START before a new serial connection");
  check(!active.connect(error) && active_uart->writes.size() == rejected_writes + 1U &&
        active_uart->writes.back() == "STATUS\n" && !active_uart->isOpen(),
        "A retry must read fresh STATUS and must still refuse an active MCU without sending STOP");
  active_uart->state = "IDLE";  // External controller/operator has now stopped it.
  check(active.configure(config, error) && active.connect(error) && active.status().device.ready &&
        active.status().trigger_delay_us == 3300 && config.digitizer.records_per_buffer == 798 &&
        active_uart->writes == std::vector<std::string>{"STATUS\n", "STATUS\n", "STATUS\n"},
        "After an external stop, the same 798/3300 setup must reconnect using STATUS only");

  check(active.startScan(error), "Owned-active fixture could not start");
  auto bypass = config;
  bypass.mcu.enabled = false;
  bypass.mcu.port = "DIFFERENT_UART";
  const auto owned_writes = active_uart->writes.size();
  check(!active.configure(bypass, error) && active_uart->isOpen() && active.status().device.connected &&
        active.status().scan_enabled && active_uart->writes.size() == owned_writes,
        "A live owned scan must still reject reconfiguration without closing or writing the connection");
  check(active.stopScan(error) && active_uart->writes.size() == owned_writes + 2U &&
        active_uart->writes[owned_writes] == "STOP\n" && active_uart->writes.back() == "STATUS\n",
        "Rejected reconfiguration must not change the enabled configuration or bypass the subsequent explicit STOP");
  const auto confirmed_stop_writes = active_uart->writes.size();
  check(!active.status().scan_enabled && active.configure(config, error) && !active_uart->isOpen() &&
        active_uart->writes.size() == confirmed_stop_writes && active.connect(error) &&
        active_uart->writes.size() == confirmed_stop_writes + 1U && active_uart->writes.back() == "STATUS\n" &&
        active.status().device.ready && active.status().trigger_delay_us == 3300,
        "After confirmed STOP, Apply/configure and Connect must work without any extra motion command");

  auto lost_uart = std::make_shared<FakeUart>();
  lost_uart->delay = lost_uart->requested_delay = 3300;
  fmcw::PolygonMcuSerialController lost(lost_uart);
  check(lost.configure(config, error) && lost.connect(error) && lost.startScan(error),
        "Lost-link fixture could not start");
  lost_uart->state = "RUNNING";
  check(lost.pollStatus(error), "Lost-link fixture must first observe a running MCU");
  lost_uart->timeout = true;
  check(!lost.pollStatus(error) && !lost_uart->isOpen() && lost.status().scan_enabled &&
        !lost.status().device.connected && error.find("unconfirmed") != std::string::npos,
        "A UART failure during motion must retain an unconfirmed motion state and close the stream");
  const auto lost_writes = lost_uart->writes.size();
  check(lost.configure(config, error) && !lost.startScan(error) && lost_uart->writes.size() == lost_writes &&
        lost_uart->state == "RUNNING" && !lost.status().device.ready,
        "A failed active link must permit local setup but must not send another command or allow START");
  lost_uart->timeout = false;
  check(!lost.connect(error) && lost_uart->writes.size() == lost_writes + 1U &&
        lost_uart->writes.back() == "STATUS\n", "A UART-loss recovery must recheck current MCU ownership");
  lost_uart->state = "IDLE";
  check(lost.configure(config, error) && lost.connect(error) && lost.status().device.ready &&
        lost.status().trigger_delay_us == 3300 &&
        std::count(lost_uart->writes.begin(), lost_uart->writes.end(), "START\n") == 1 &&
        std::count(lost_uart->writes.begin(), lost_uart->writes.end(), "\nSTOP\n") == 1,
        "Reconnection must preserve the measured delay and must not add automatic START or STOP commands");

  check(lost.startScan(error), "STOP-timeout fixture could not start");
  lost_uart->timeout = true;
  check(!lost.stopScan(error) && !lost_uart->isOpen() && lost.status().scan_enabled &&
        error.find("unconfirmed") != std::string::npos,
        "A lost STOP acknowledgement must close the link without claiming that motion stopped");
  lost.disconnect();
  const auto stop_timeout_writes = lost_uart->writes.size();
  check(lost.configure(config, error) && !lost.startScan(error) &&
        lost_uart->writes.size() == stop_timeout_writes && !lost.status().device.ready,
        "STOP timeout followed by disconnect must not leave Apply/configure permanently blocked");
  lost_uart->timeout = false;
  check(lost.connect(error) && lost.status().device.ready && lost.status().trigger_delay_us == 3300 &&
        lost_uart->writes.size() == stop_timeout_writes + 1U && lost_uart->writes.back() == "STATUS\n",
        "After a lost STOP ACK, only fresh STATUS may establish that the MCU is now idle and reusable");

  auto stopping_uart = std::make_shared<FakeUart>();
  stopping_uart->delay = stopping_uart->requested_delay = 3300;
  fmcw::PolygonMcuSerialController stopping(stopping_uart);
  check(stopping.configure(config, error) && stopping.connect(error) && stopping.startScan(error),
        "Unconfirmed-disconnect fixture could not start");
  stopping_uart->incomplete_stop = true;
  stopping.disconnect();
  check(!stopping_uart->isOpen() && stopping.status().scan_enabled && !stopping.status().device.ready,
        "A disconnect whose STOP sequencing is unfinished must keep the unconfirmed last motion state");
  const auto stopping_writes = stopping_uart->writes.size();
  check(stopping.configure(config, error) && stopping_uart->writes.size() == stopping_writes &&
        !stopping.startScan(error), "An unfinished disconnected STOP must not permanently lock local setup");
  stopping_uart->state = "IDLE";
  stopping_uart->incomplete_stop = false;
  check(stopping.connect(error) && stopping.status().device.ready &&
        stopping_uart->writes.size() == stopping_writes + 1U && stopping_uart->writes.back() == "STATUS\n",
        "After shutdown completes externally, disconnected STOP recovery must require only fresh STATUS");
}
}

int main() {
  try {
    auto config = polygonConfig();
    checkYAmplitudeControl();
    checkResponseFraming(config);
    checkMeasuredSetup();
    checkPythonStatusExtensions();
    checkConnectBaseline(config);
    checkClosedLinkReconfiguration();
    check(!fmcw::ConfigValidator::validate(config).hasErrors(), "Valid Polygon setup was rejected");
    const auto loaded = fmcw::ConfigProfileCodec::decodeYaml(fmcw::ConfigProfileCodec::toYaml(config));
    check(loaded.ok() && loaded.config.mcu.scanner_type == fmcw::ScannerType::Polygon &&
          loaded.config.mcu.polygon_delay_us == 700, "Polygon profile roundtrip lost scanner/delay");
    const auto old = fmcw::ConfigProfileCodec::decodeYaml("mcu:\n  enabled: true\n  port: TEST_UART\n");
    check(old.ok() && old.config.mcu.scanner_type == fmcw::ScannerType::MemsMirror,
          "Old MCU profiles must retain MEMS Mirror behavior");
    auto invalid = config;
    invalid.scan.y_line_count = invalid.digitizer.b_scan_count = 25;
    check(fmcw::ConfigValidator::validate(invalid).hasErrors(), "Polygon must reject incorrect Y line count");
    invalid = config; invalid.scan.bidirectional = true;
    check(fmcw::ConfigValidator::validate(invalid).hasErrors(), "Polygon cannot alternate X direction");
    invalid = config; invalid.mcu.polygon_delay_us = 0;
    check(fmcw::ConfigValidator::validate(invalid).hasErrors(), "Polygon must reject zero delay");
    invalid = config; invalid.mcu.waveform_file.clear(); invalid.scan.scanner_sample_rate_hz = 1234;
    check(!fmcw::ConfigValidator::validate(invalid).hasErrors(), "Polygon must not require MEMS waveform settings");

    auto uart = std::make_shared<FakeUart>();
    fmcw::PolygonMcuSerialController scanner(uart);
    fmcw::FakeDigitizer digitizer;
    fmcw::FakeEdfaController edfa;
    fmcw::AcquisitionSession session(digitizer, edfa, scanner);
    std::string error;
    check(session.configure(config, 1, error) && session.connect(error), "Polygon session could not connect");
    check(uart->delay == 500 && scanner.status().device.ready && !scanner.loadedWaveform(),
          "Polygon readiness requires confirmed delay, not an uploaded waveform");
    check(uart->writes == std::vector<std::string>{"STATUS\n"} &&
          scanner.status().trigger_delay_us == 500 && scanner.status().requested_trigger_delay_us == 500,
          "Connect must only read STATUS and adopt the MCU delay instead of writing the profile delay");
    check(std::find(uart->writes.begin(), uart->writes.end(), "START\n") == uart->writes.end(),
          "Connect must not start the scanner");
    check(std::find(uart->writes.begin(), uart->writes.end(), "CLR\n") == uart->writes.end(),
          "Polygon must not use the H750 waveform commands");
    uart->on_start = [&] { check(digitizer.telemetry().device.running, "Digitizer must arm before Polygon START"); };
    check(session.start(error), "Polygon session must start without a waveform upload");
    uart->state = "WAIT_MEMS";
    check(scanner.pollStatus(error) && scanner.status().scan_enabled,
          "The G474 MEMS preparation phase must remain a valid active scanner state");
    uart->state = "RUNNING";
    check(scanner.pollStatus(error) && scanner.status().scan_enabled, "Polygon running state was lost");
    fmcw::RawFrameBatchPtr batch;
    check(session.waitForBatch(batch, std::chrono::milliseconds(200), error) == fmcw::FrameWaitResult::FrameReady &&
          batch->records.front().metadata.scan_position.y_index == 0 &&
          batch->records.front().metadata.scan_position.y_angle_deg == config.scan.y_end_deg &&
          batch->records.front().metadata.scan_position.x_index == 0 &&
          batch->records.back().metadata.scan_position.x_index == 599,
          "Polygon first B-scan must map to the first raster row");
    check(session.waitForBatch(batch, std::chrono::milliseconds(200), error) == fmcw::FrameWaitResult::FrameReady &&
          batch->records.front().metadata.scan_position.y_index == 1 &&
          batch->records.front().metadata.scan_position.y_angle_deg < config.scan.y_end_deg &&
          batch->records.front().metadata.scan_position.x_index == 0,
          "Polygon next line must move down in Y without reversing X");
    check(session.stop(error) && !scanner.status().scan_enabled, "Polygon STOP must confirm relay-off state");

    uart->state = "FAULT"; uart->fault = "SOS_TIMEOUT";
    check(!scanner.pollStatus(error) && !scanner.status().device.ready, "Polygon fault must revoke readiness");
    const auto before_clear = uart->writes.size();
    check(scanner.clearFault(error) && scanner.status().device.ready && uart->delay == 500 &&
          uart->writes.size() == before_clear + 3U && uart->writes[before_clear] == "STATUS\n" &&
          uart->writes[before_clear + 1U] == "CLEAR\n" && uart->writes[before_clear + 2U] == "STATUS\n",
          "Clear fault must confirm returned STATUS without writing a profile DELAY or starting");
    uart->incomplete_stop = true;
    check(!scanner.stopScan(error), "ACK alone must not confirm an incomplete shutdown");
    uart->incomplete_stop = false; uart->state = "IDLE";
    scanner.disconnect();

    auto tuning_uart = std::make_shared<FakeUart>();
    tuning_uart->extended_status = true;
    fmcw::PolygonMcuSerialController tuning(tuning_uart);
    check(tuning.configure(config, error) && tuning.connect(error), "F411 fast-mode fixture could not connect");
    check(tuning.status().sos_per_slot == 1 && tuning.status().frame_time_ms == 100.0,
          "Fast Gecko firmware frame timing is incorrect");
    const auto invalid_delay_writes = tuning_uart->writes.size();
    check(!tuning.setTriggerDelay(0, error) && !tuning.setTriggerDelay(3740, error) &&
          tuning_uart->writes.size() == invalid_delay_writes,
          "Out-of-range delay must be rejected without writing UART commands");
    check(tuning.setTriggerDelay(800, error) && tuning.status().trigger_delay_us == 800 &&
          tuning.status().requested_trigger_delay_us == 800 && !tuning.status().trigger_delay_pending &&
          tuning.status().device.ready, "IDLE delay must use the new ACK value and confirm the applied delay");
    tuning_uart->state = "WAIT_SPEED"; tuning_uart->defer_delay = true;
    check(tuning.setTriggerDelay(900, error) && tuning.status().trigger_delay_us == 800 &&
          tuning.status().requested_trigger_delay_us == 900 && tuning.status().trigger_delay_pending &&
          tuning.status().device.ready && tuning.pollStatus(error),
          "Like the Python tester, startup delay changes must distinguish requested from applied values");
    std::this_thread::sleep_for(std::chrono::milliseconds(2050));
    check(tuning.pollStatus(error) && tuning.status().trigger_delay_pending && tuning.status().device.ready,
          "A valid MCU startup request must not be failed by an invented two-second application deadline");
    check(tuning.setTriggerDelay(950, error) && tuning.status().requested_trigger_delay_us == 950 &&
          tuning.status().trigger_delay_us == 800 &&
          std::count(tuning_uart->writes.begin(), tuning_uart->writes.end(), "DELAY 950\n") == 1,
          "A new absolute request may replace an unapplied request as in the MCU verification tool");
    tuning_uart->state = "RUNNING"; tuning_uart->delay = 950;
    check(tuning.pollStatus(error) && !tuning.status().trigger_delay_pending &&
          tuning.status().trigger_delay_us == 950, "MCU readback must complete the delay change");
    check(tuning.setTriggerDelay(1000, error), "Pending replacement fixture could not request a delay");
    tuning_uart->apply_previous_on_delay = true;
    check(tuning.setTriggerDelay(1100, error) && tuning.status().trigger_delay_us == 1000 &&
          tuning.status().requested_trigger_delay_us == 1100 && tuning.pollStatus(error),
          "The prior request may become applied while its replacement is being acknowledged");
    tuning_uart->delay = 1100;
    check(tuning.pollStatus(error) && !tuning.status().trigger_delay_pending, "The replacement request must be tracked to application");
    const auto delay_count = std::count(tuning_uart->writes.begin(), tuning_uart->writes.end(), "DELAY 1200\n");
    tuning_uart->state = "STOPPING";
    check(!tuning.setTriggerDelay(1200, error) &&
          std::count(tuning_uart->writes.begin(), tuning_uart->writes.end(), "DELAY 1200\n") == delay_count,
          "A real STOPPING state must still reject trigger delay commands");
    tuning_uart->state = "FAULT"; tuning_uart->fault = "SOS_TIMEOUT";
    check(!tuning.setTriggerDelay(1200, error) &&
          std::count(tuning_uart->writes.begin(), tuning_uart->writes.end(), "DELAY 1200\n") == delay_count,
          "A real FAULT must still reject trigger delay commands");
    tuning_uart->state = "RUNNING"; tuning_uart->fault = "OK";
    tuning_uart->delay_error = "ERR:BAD_CONFIG";
    check(!tuning.setTriggerDelay(1200, error) && tuning_uart->isOpen() && tuning.status().device.ready &&
          error == "ERR:BAD_CONFIG" && tuning.pollStatus(error),
          "A synchronized MCU command rejection must keep the serial link usable like Python Reply.ok=false");
    tuning_uart->delay_error.clear();
    check(tuning.stopScan(error), "STOP must still confirm shutdown after live delay changes");

    auto slow_uart = std::make_shared<FakeUart>();
    slow_uart->extended_status = true; slow_uart->sos_per_slot = 25;
    fmcw::PolygonMcuSerialController slow(slow_uart);
    check(slow.configure(config, error) && slow.connect(error) && slow.status().sos_per_slot == 25 &&
          slow.status().frame_time_ms == 2500.0, "F411 slow profile must report 25 SOS periods per slot");
    auto mode_uart = std::make_shared<FakeUart>();
    mode_uart->extended_status = true; mode_uart->mode = "MEMS_ONLY";
    fmcw::PolygonMcuSerialController wrong_mode(mode_uart);
    check(wrong_mode.configure(config, error) && wrong_mode.connect(error) && wrong_mode.startScan(error) &&
          mode_uart->mode == "GECKO" && wrong_mode.pollStatus(error),
          "A stopped MEMS-only session must allow START to select GECKO mode without resetting the MCU");
    mode_uart->mode = "MEMS_ONLY"; mode_uart->state = "RUNNING";
    check(!wrong_mode.pollStatus(error) && !wrong_mode.status().device.ready &&
          error.find("GECKO mode") != std::string::npos,
          "Active MEMS-only operation must not be mistaken for a Polygon scan");
    auto active_mode_uart = std::make_shared<FakeUart>();
    active_mode_uart->extended_status = true; active_mode_uart->mode = "MEMS_ONLY";
    active_mode_uart->state = "RUNNING";
    fmcw::PolygonMcuSerialController active_mode(active_mode_uart);
    check(active_mode.configure(config, error) && !active_mode.connect(error) &&
          !active_mode.status().device.connected && !active_mode.status().device.ready &&
          active_mode_uart->writes == std::vector<std::string>{"STATUS\n"},
          "Connecting to active MEMS-only operation must reject it without changing the running device");

    auto bad_delay_uart = std::make_shared<FakeUart>();
    fmcw::PolygonMcuSerialController bad_delay(bad_delay_uart);
    check(bad_delay.configure(config, error) && bad_delay.connect(error), "Bad-delay-ACK fixture could not connect");
    bad_delay_uart->bad_delay_ack = true;
    check(!bad_delay.setTriggerDelay(850, error) && !bad_delay_uart->isOpen() &&
          std::count(bad_delay_uart->writes.begin(), bad_delay_uart->writes.end(), "DELAY 850\n") == 1,
          "A mismatched delay ACK must invalidate the stream without retrying the command");
    auto stale_delay_uart = std::make_shared<FakeUart>();
    fmcw::PolygonMcuSerialController stale_delay(stale_delay_uart);
    check(stale_delay.configure(config, error) && stale_delay.connect(error), "Delay-readback fixture could not connect");
    stale_delay_uart->wrong_delay_readback = true;
    check(!stale_delay.setTriggerDelay(850, error) && !stale_delay_uart->isOpen() &&
          std::count(stale_delay_uart->writes.begin(), stale_delay_uart->writes.end(), "DELAY 850\n") == 1,
          "An ACK without the matching requested-delay readback must not report success or retry");

    auto bad_uart = std::make_shared<FakeUart>();
    fmcw::PolygonMcuSerialController bad(bad_uart);
    check(bad.configure(config, error) && bad.connect(error), "Bad-ACK fixture could not connect");
    bad_uart->bad_start_ack = true;
    check(!bad.startScan(error) && !bad_uart->isOpen(), "Mismatched ACK must invalidate the serial stream");
    check(std::count(bad_uart->writes.begin(), bad_uart->writes.end(), "START\n") == 1,
          "START must never be automatically retried");

    auto reset_uart = std::make_shared<FakeUart>();
    fmcw::PolygonMcuSerialController reset(reset_uart);
    check(reset.configure(config, error) && reset.connect(error), "Reset fixture could not connect");
    check(reset.setTriggerDelay(700, error), "Reset fixture must establish a nondefault acknowledged delay");
    reset_uart->delay = reset_uart->requested_delay = 500;
    check(!reset.pollStatus(error) && !reset.status().device.ready && !reset.startScan(error),
          "A reset to the firmware's default delay must not be accepted as ready");
    reset_uart->timeout = true;
    const auto previous_writes = reset_uart->writes.size();
    check(!reset.pollStatus(error) && !reset_uart->isOpen() &&
          reset_uart->writes.size() == previous_writes + 2 && error.find("unconfirmed") != std::string::npos,
          "Timeout must invalidate the stream with one best-effort STOP, without retries");

    auto bypass_uart = std::make_shared<FakeUart>();
    fmcw::PolygonMcuSerialController bypass(bypass_uart);
    config.mcu.enabled = false;
    check(bypass.configure(config, error) && bypass.connect(error) && bypass_uart->opens == 0,
          "Bypass must never open the scanner serial port");
    check(!bypass.setTriggerDelay(500, error) && bypass_uart->writes.empty(),
          "Bypass must not send a trigger-delay command");
    check(fmcw::createRuntimeAdapters(fmcw::AcquisitionSource::Simulator, fmcw::ScannerType::Polygon)
              .mcu->name() == "Gecko Polygon MCU (H750 / G474 / F411)", "Scanner selection must switch the runtime adapter");
    fmcw::PolygonMcuState parsed;
    check(fmcw::parsePolygonStatus(uart->statusLine(), parsed, error) && parsed.mode == "GECKO" &&
          parsed.sos_per_slot == 1, "Legacy STATUS must default to GECKO fast timing");
    check(fmcw::parsePolygonStatus(slow_uart->statusLine(), parsed, error) && parsed.sos_per_slot == 25,
          "Extended F411 STATUS must retain the slow timing multiplier");
    slow_uart->sos_per_slot = 0;
    check(!fmcw::parsePolygonStatus(slow_uart->statusLine(), parsed, error),
          "Invalid SOS_PER_SLOT must not imply valid frame timing");
    check(!fmcw::parsePolygonStatus(uart->statusLine() + " READY=1", parsed, error),
          "Duplicate STATUS fields must not be accepted");
    check(!fmcw::parsePolygonStatus("STATUS STATE=IDLE READY=1", parsed, error),
          "Incomplete STATUS must not imply ready hardware");
    std::cout << "Polygon selection, profiles, UART, arm/start/stop order, faults and raster mapping passed\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n'; return 1;
  }
}
