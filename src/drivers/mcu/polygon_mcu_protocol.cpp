#include "drivers/mcu/polygon_mcu_protocol.h"

#include <array>
#include <charconv>
#include <initializer_list>
#include <sstream>
#include <unordered_map>

namespace fmcw {

bool parsePolygonStatus(std::string_view line, PolygonMcuState& state, std::string& error) {
  const auto fail = [&] { error = "Malformed Gecko Polygon STATUS response"; return false; };
  std::istringstream input{std::string(line)};
  std::string token;
  if (!(input >> token) || token != "STATUS") return fail();
  std::unordered_map<std::string, std::string> fields;
  while (input >> token) {
    const auto separator = token.find('=');
    if (separator == std::string::npos || separator == 0 || separator + 1 >= token.size() ||
        !fields.emplace(token.substr(0, separator), token.substr(separator + 1)).second) return fail();
  }
  PolygonMcuState parsed;
  parsed.state = fields["STATE"];
  parsed.error = fields["ERROR"];
  const std::array<const char*, 8> states{"IDLE", "WAIT_POWER", "WAIT_SPEED", "WAIT_MEMS", "WAIT_SYNC",
                                         "RUNNING", "STOPPING", "FAULT"};
  bool known = false;
  for (const auto* value : states) known = known || parsed.state == value;
  if (!known || parsed.error.empty()) return fail();
  const std::pair<const char*, std::uint32_t*> numbers[] = {
      {"READY", &parsed.ready}, {"AT_SPEED", &parsed.at_speed}, {"REF_HZ", &parsed.reference_hz},
      {"Y_LINES", &parsed.y_lines}, {"FRAME_SLOTS", &parsed.frame_slots},
      {"DELAY_US", &parsed.delay_us}, {"REQUESTED_DELAY_US", &parsed.requested_delay_us},
      {"SOS_PERIOD_US", &parsed.sos_period_us}, {"SOS", &parsed.sos}, {"LINES", &parsed.lines},
      {"FRAMES", &parsed.frames}, {"POWER_CMD", &parsed.power_command},
      {"SHUTDOWN_PENDING", &parsed.shutdown_pending}};
  const auto read_number = [&](const char* key, std::uint32_t& value) {
    const auto found = fields.find(key);
    if (found == fields.end()) return false;
    const auto& text = found->second;
    if (text.size() > 10U) return false;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
  };
  for (const auto& number : numbers) {
    if (!read_number(number.first, *number.second)) return fail();
  }
  const auto has_any = [&](std::initializer_list<const char*> keys) {
    for (const auto* key : keys) if (fields.count(key)) return true;
    return false;
  };
  // Older Gecko firmware omitted these fields; its timing was one SOS per slot.
  if (const auto found = fields.find("MODE"); found != fields.end()) parsed.mode = found->second;
  if (has_any({"APP_MODE", "WAVE_POINTS"})) {
    const auto mode = fields.find("APP_MODE");
    if (mode == fields.end() || (mode->second != "WAVEFORM" && mode->second != "GECKO") ||
        !read_number("WAVE_POINTS", parsed.waveform_points) || parsed.waveform_points > 15000U)
      return fail();
    parsed.application_mode = mode->second;
    if ((parsed.application_mode == "WAVEFORM") != (parsed.mode == "WAVEFORM")) return fail();
  }
  if (fields.count("SOS_PER_SLOT") && !read_number("SOS_PER_SLOT", parsed.sos_per_slot)) return fail();
  if (parsed.ready > 1 || parsed.at_speed > 1 || parsed.power_command > 1 ||
      parsed.shutdown_pending > 1 || parsed.reference_hz != 1500 || parsed.y_lines != 24 ||
      parsed.frame_slots != 25 || parsed.delay_us < 1 || parsed.delay_us > 3739 ||
      parsed.requested_delay_us < 1 || parsed.requested_delay_us > 3739 ||
      (parsed.mode != "GECKO" && parsed.mode != "MEMS_ONLY" &&
       !(parsed.mode == "WAVEFORM" && parsed.application_mode == "WAVEFORM")) ||
      parsed.sos_per_slot < 1 || parsed.sos_per_slot > 65535) return fail();

  // Match the tester's parse_status groups: absent extension groups belong to
  // older firmware; a partially received or invalid group is not valid STATUS.
  if (has_any({"MEMS_EN", "MEMS_PHASE", "LINE_RAMP_US", "FLYBACK_RAMP_US"})) {
    std::uint32_t enabled = 0, ramp = 0, flyback = 0;
    const auto ramp_limit = 3800U * parsed.sos_per_slot;
    const std::array<const char*, 7> phases{"OFF", "BIAS_HOLD", "MOVE_START", "START_HOLD", "SCANNING",
                                           "MOVE_CENTER", "CENTER_HOLD"};
    bool known_phase = false;
    const auto phase = fields.find("MEMS_PHASE");
    if (phase != fields.end()) for (const auto* value : phases) known_phase = known_phase || phase->second == value;
    if (!read_number("MEMS_EN", enabled) || enabled > 1 || !known_phase ||
        !read_number("LINE_RAMP_US", ramp) || ramp >= ramp_limit ||
        (fields.count("FLYBACK_RAMP_US") && (!read_number("FLYBACK_RAMP_US", flyback) || flyback >= ramp_limit)))
      return fail();
  }
  if (has_any({"MODE", "MEMS_SLOTS", "MEMS_FRAMES", "INTERNAL_PERIOD_US"})) {
    std::uint32_t slots = 0, frames = 0, period = 0;
    if (!fields.count("MODE") || !read_number("MEMS_SLOTS", slots) || !read_number("MEMS_FRAMES", frames) ||
        !read_number("INTERNAL_PERIOD_US", period) ||
        (parsed.mode == "GECKO" && period != 0) || (parsed.mode == "MEMS_ONLY" && period == 0)) return fail();
  }
  if (has_any({"Y_AMP_PM", "REQUESTED_Y_AMP_PM", "Y_AMP_MAX_PM"})) {
    std::uint32_t applied = 0, requested = 0, maximum = 0;
    if (!read_number("Y_AMP_PM", applied) || !read_number("REQUESTED_Y_AMP_PM", requested) ||
        !read_number("Y_AMP_MAX_PM", maximum) || maximum == 0 || maximum > 1000 ||
        applied > maximum || requested > maximum) return fail();
    parsed.y_amplitude_supported = true;
    parsed.y_amplitude_pm = applied;
    parsed.requested_y_amplitude_pm = requested;
    parsed.y_amplitude_max_pm = maximum;
  }
  state = std::move(parsed);
  error.clear();
  return true;
}

std::string polygonYAmplitudeCommand(std::uint32_t amplitude_pm) {
  // Integer formatting preserves Python's thousandths without float rounding.
  const auto fraction = std::to_string(1000U + amplitude_pm % 1000U).substr(1);
  return "YAMP " + std::to_string(amplitude_pm / 1000U) + "." + fraction;
}

bool parsePolygonYAmplitudeAck(std::string_view line, std::uint32_t& requested_pm,
                              std::uint32_t& applied_pm) {
  constexpr std::string_view prefix = "ACK:YAMP REQUESTED_PM=";
  constexpr std::string_view separator = " APPLIED_PM=";
  if (line.substr(0, prefix.size()) != prefix) return false;
  const auto split = line.find(separator, prefix.size());
  if (split == std::string_view::npos) return false;
  const auto number = [](std::string_view text, std::uint32_t& output) {
    if (text.empty() || text.size() > 4) return false;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), output);
    return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() && output <= 1000;
  };
  std::uint32_t requested = 0, applied = 0;
  if (!number(line.substr(prefix.size(), split - prefix.size()), requested) ||
      !number(line.substr(split + separator.size()), applied)) return false;
  requested_pm = requested; applied_pm = applied;
  return true;
}

}  // namespace fmcw
