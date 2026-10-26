#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace fmcw {

// Shared STATUS for G474/F411 Gecko and H750 dual WAVEFORM/GECKO firmware.
struct PolygonMcuState {
  std::string state;
  std::string error;
  std::string mode = "GECKO";
  std::string application_mode; // Empty on the original G474/F411 firmware.
  std::uint32_t waveform_points = 0;
  std::uint32_t ready = 0, at_speed = 0, reference_hz = 0;
  std::uint32_t y_lines = 0, frame_slots = 0;
  std::uint32_t delay_us = 0, requested_delay_us = 0, sos_period_us = 0;
  std::uint32_t sos = 0, lines = 0, frames = 0;
  std::uint32_t power_command = 0, shutdown_pending = 0;
  std::uint32_t sos_per_slot = 1;
  bool y_amplitude_supported = false;
  std::uint32_t y_amplitude_pm = 0, requested_y_amplitude_pm = 0, y_amplitude_max_pm = 0;
};

bool parsePolygonStatus(std::string_view line, PolygonMcuState& state, std::string& error);
std::string polygonYAmplitudeCommand(std::uint32_t amplitude_pm);
bool parsePolygonYAmplitudeAck(std::string_view line, std::uint32_t& requested_pm,
                              std::uint32_t& applied_pm);

}  // namespace fmcw
