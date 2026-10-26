#pragma once

#include "core/devices/device_interfaces.h"
#include "drivers/mcu/polygon_mcu_protocol.h"
#include "drivers/serial/serial_transport.h"

#include <chrono>
#include <mutex>

namespace fmcw {

// Polygon uses the built-in GECKO rows; H750 v5 selects that application mode.
class PolygonMcuSerialController final : public IMcuController {
 public:
  explicit PolygonMcuSerialController(std::shared_ptr<ISerialTransport> transport =
                                         std::make_shared<PlatformSerialTransport>());
  ~PolygonMcuSerialController() override { disconnect(); }
  std::string name() const override;
  McuStatus status() const override;
  bool configure(const SystemConfig& config, std::string& error) override;
  bool connect(std::string& error) override;
  void disconnect() override;
  bool uploadWaveform(const std::vector<McuWaveformFrame>&, std::string& error,
                      const McuUploadProgressCallback& = {}, const CancellationCheck& = {}) override;
  McuWaveformSnapshotPtr loadedWaveform() const override { return {}; }
  bool startScan(std::string& error) override;
  bool stopScan(std::string& error) override;
  bool emergencyStop(std::string& error) override { return stopScan(error); }
  bool pollStatus(std::string& error) override;
  bool clearFault(std::string& error) override;
  bool setTriggerDelay(std::uint32_t delay_us, std::string& error) override;
  bool setYAmplitude(std::uint32_t amplitude_pm, std::string& error) override;

 private:
  bool exchange(const std::string& command, std::string& reply, std::string& error);
  bool readResponseLine(std::string& reply, std::chrono::steady_clock::time_point deadline,
                        std::string& error);
  bool readStatus(std::string& error);
  void adoptDelayReadback();
  bool verifyDelay(std::string& error);
  bool stopLocked(std::string& error);
  bool loseConnection(const std::string& reason, std::string& error);
  void updateStatus();
  std::shared_ptr<ISerialTransport> transport_;
  mutable std::mutex mutex_;
  McuConfig config_;
  McuStatus status_;
  PolygonMcuState state_;
  bool configured_ = false;
  bool connection_verified_ = false;
  bool delay_pending_ = false;
  std::uint32_t previous_delay_us_ = 0;
};

}  // namespace fmcw
