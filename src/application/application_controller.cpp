#include "application/application_controller.h"

#include "core/acquisition/acquisition_session.h"
#include "core/diagnostics/app_version.h"
#include "core/config/config_profile.h"
#include "core/config/config_validation.h"
#include "core/acquisition/continuous_acquisition_worker.h"
#include "core/runtime/stop_result.h"
#include "drivers/mcu/mcu_protocol.h"
#include "drivers/runtime_adapter_factory.h"
#include "network/udp_sender_service.h"
#include "processing/fft_backends.h"
#include "processing/processing_service.h"
#include "storage/async_storage_service.h"
#include "storage/binary_storage.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QMetaObject>
#include <QTimer>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <thread>
#include <utility>
#include <vector>

namespace fmcw {
namespace {

constexpr qint64 kStatusUpdateIntervalMs = 100;

std::uint64_t utcNowNs() {
  return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::system_clock::now().time_since_epoch()).count());
}

QString qString(const std::string& value) {
  return QString::fromStdString(value);
}

}  // namespace

class RuntimeWorker final : public QObject {
 Q_OBJECT

 public:
  RuntimeWorker(QString platform_name, RuntimeDependencies dependencies,
                std::shared_ptr<std::atomic_uint64_t> cancellation_epoch)
      : platform_name_(std::move(platform_name)), dependencies_(std::move(dependencies)),
        cancellation_epoch_(std::move(cancellation_epoch)) {}
  ~RuntimeWorker() override { stopEdfaMonitor(); }

 public slots:
  void initialize() {
    ui_timer_ = new QTimer(this);
    ui_timer_->setTimerType(Qt::PreciseTimer);
    // Health checks keep their cadence even when the user slows graph updates.
    ui_timer_->setInterval(16);
    connect(ui_timer_, &QTimer::timeout, this, &RuntimeWorker::publishPeriodic);
    scanner_timer_ = new QTimer(this);
    scanner_timer_->setInterval(500);
    connect(scanner_timer_, &QTimer::timeout, this, [this] {
      if (!connected_ || !config_.mcu.enabled || config_.mcu.scanner_type != ScannerType::Polygon) return;
      std::string error;
      if (!adapters_.mcu->pollStatus(error)) {
        scanner_timer_->stop();
        if (running_) stopRuntime(false, qString(error), true);
        fail("Polygon status", qString(error));
      } else if (running_ && !adapters_.mcu->status().scan_enabled) {
        stopRuntime(false, "Polygon scanner stopped unexpectedly", true);
      } else {
        publishStatus(qString(adapters_.mcu->status().device.detail));
      }
    });
    QString error;
    if (!selectRuntimeAdapters(AcquisitionSource::Simulator, error)) {
      fail("Runtime initialization", error);
      return;
    }
    emitLog("INFO", "Runtime", "Runtime adapter factory ready");
    publishStatus("Disconnected. Apply a profile or connect a source.");
  }

  void configure(SystemConfig config) {
    QString error;
    if (!configureRuntime(config, error)) {
      fail("Apply configuration", error);
      return;
    }
    emit commandCompleted("Apply configuration", "Configuration is valid and ready");
  }

  void connectRuntime(SystemConfig config) {
    QString error;
    if (!configureRuntime(config, error)) {
      fail("Connect", error);
      return;
    }
    std::string core_error;
    if (session_ == nullptr || !session_->connect(core_error)) {
      fail("Connect", qString(core_error));
      return;
    }
    connected_ = true;
    adoptPolygonSettingsReadback();
    state_ = OperationState::Ready;
    startEdfaMonitor();
    emitLog("INFO", "Device", qString(adapters_.display_name) + " adapters connected");
    publishStatus(qString(adapters_.display_name) + " connected and ready");
    emit commandCompleted("Connect", qString(adapters_.display_name) + " is ready");
  }

  void disconnectRuntime() {
    if (running_) {
      stopRuntime(false, "Disconnected by operator");
    }
    stopEdfaMonitor();
    if (session_ != nullptr) {
      session_->disconnect();
    }
    connected_ = false;
    mcu_waveform_revision_ = 0;
    uploaded_legacy_waveform_bytes_.clear();
    uploaded_legacy_waveform_extension_.clear();
    state_ = configured_ ? OperationState::Configured : OperationState::Disconnected;
    emitLog("INFO", "Device", "Runtime devices disconnected");
    publishStatus("Disconnected");
    emit commandCompleted("Disconnect", "Runtime devices disconnected");
  }

  void startRuntime(std::uint64_t epoch) {
    const auto cancelled = cancellationCheck(epoch);
    if (cancelled()) { reject("Start", "Start request cancelled"); return; }
    if (running_) {
      reject("Start", "Acquisition is already running");
      return;
    }
    if (!configured_ || session_ == nullptr || processing_ == nullptr) {
      reject("Start", "Apply Setup before starting acquisition");
      return;
    }
    // Validate the applied setup before connecting, enabling outputs or arming.
    // Polygon DELAY is an MCU phase setting, independent of the ADC record count.
    for (const auto& issue : ConfigValidator::validate(config_).issues) {
      if (issue.severity == ValidationSeverity::Error) {
        reject("Start", qString(issue.path + ": " + issue.message));
        return;
      }
    }
    if (!connected_) {
      std::string core_error;
      if (session_ == nullptr || !session_->connect(core_error)) {
        fail("Start", qString(core_error));
        return;
      }
      connected_ = true;
      adoptPolygonSettingsReadback();
      startEdfaMonitor();
    }


    adoptPolygonSettingsReadback();
    const auto preflight = session_->telemetry();
    if (config_.mcu.enabled && config_.mcu.scanner_type == ScannerType::Polygon &&
        (preflight.mcu.trigger_delay_pending || preflight.mcu.y_amplitude_pending)) {
      reject("Start", "Wait for the MCU to apply its requested delay and Y range"); return;
    }
    if (config_.mcu.enabled &&
        (!preflight.mcu.device.connected || !preflight.mcu.device.ready ||
         (config_.mcu.scanner_type == ScannerType::MemsMirror &&
          (preflight.mcu.waveform_points == 0U || mcu_waveform_revision_ != config_revision_)))) {
      reject("Start", config_.mcu.scanner_type == ScannerType::Polygon
          ? "Polygon MCU is not ready; connect it and clear any fault"
          : "Upload the MCU waveform after the latest Apply Setup before starting");
      return;
    }

    storage_.reset();
    udp_.reset();
    if (config_.storage.raw_enabled || config_.storage.processed_enabled) {
      storage_ = dependencies_.storage ? dependencies_.storage() : std::make_unique<AsyncStorageService>();
      WriterOpenOptions options;
      const auto session_id = QDateTime::currentDateTimeUtc().toString("yyyyMMdd_HHmmss_zzz");
      options.session_directory = std::filesystem::path(config_.storage.output_directory) /
                                  session_id.toStdString();
      options.file_stem = "fmcw_lidar";
      options.session.session_id = session_id.toStdString();
      options.session.profile_id = config_.profile.id;
      options.session.platform = platform_name_.toStdString();
      options.session.application_version = versionString();
      options.session.start_timestamp_utc_ns = utcNowNs();
      auto recorded_config = config_;
      if (recorded_config.mcu.enabled &&
          recorded_config.mcu.scanner_type == ScannerType::MemsMirror &&
          recorded_config.mcu.waveform_source == McuWaveformSource::LegacyXymFile &&
          !recorded_config.mcu.waveform_file.empty()) {
        std::error_code directory_error;
        std::filesystem::create_directories(options.session_directory, directory_error);
        if (directory_error) {
          storage_.reset();
          fail("Start", QString("Unable to create recording directory: %1")
                            .arg(qString(directory_error.message())));
          return;
        }
        if (uploaded_legacy_waveform_bytes_.empty() ||
            mcu_waveform_revision_ != config_revision_) {
          storage_.reset();
          fail("Start", "The uploaded scanner waveform snapshot is unavailable; upload it again");
          return;
        }
        const auto extension = uploaded_legacy_waveform_extension_.empty()
            ? std::filesystem::path(".txt")
            : std::filesystem::path(uploaded_legacy_waveform_extension_);
        const auto archived_name = std::filesystem::path(
            std::string("fmcw_lidar.waveform") + extension.string());
        const auto archived_path = options.session_directory / archived_name;
        std::ofstream archive(archived_path, std::ios::binary | std::ios::trunc);
        archive.write(uploaded_legacy_waveform_bytes_.data(),
                      static_cast<std::streamsize>(uploaded_legacy_waveform_bytes_.size()));
        archive.close();
        if (!archive) {
          storage_.reset();
          fail("Start", "Unable to archive the exact scanner waveform uploaded to the MCU");
          return;
        }
        recorded_config.mcu.waveform_file = archived_name.generic_string();
      }
      options.session.config_snapshot_json = ConfigProfileCodec::toJsonSnapshot(recorded_config);
      options.session.config_snapshot_yaml = ConfigProfileCodec::toYaml(recorded_config);
      options.raw_stream.channel = config_.digitizer.channel;
      options.raw_stream.sample_format = SampleFormat::SignedInt16;
      if (active_source_ == AcquisitionSource::Alazar) {
        options.raw_stream.sample_format = SampleFormat::UnsignedOffsetBinary12LeftAligned;
      } else if (active_source_ == AcquisitionSource::Replay) {
        RawReplayReader descriptor_reader;
        std::string descriptor_error;
        if (!descriptor_reader.open(std::filesystem::path(config_.runtime.replay_file),
                                    descriptor_error)) {
          storage_.reset();
          fail("Start", qString(descriptor_error));
          return;
        }
        options.raw_stream.sample_format = descriptor_reader.streamDescriptor().sample_format;
      }
      options.raw_stream.sample_rate_hz = config_.digitizer.sample_rate_hz;
      options.raw_stream.record_length = config_.digitizer.sample_point;
      options.raw_stream.records_per_buffer = config_.digitizer.records_per_buffer;
      options.raw_enabled = config_.storage.raw_enabled;
      options.processed_enabled = config_.storage.processed_enabled;
      options.queue_capacity = config_.storage.queue_capacity;
      options.overflow_policy = config_.storage.overflow_policy;
      options.split_file_size_gb = config_.storage.split_file_size_gb;
      options.flush_interval_ms = config_.storage.flush_interval_ms;
      std::string core_error;
      if (!storage_->start(options, core_error)) {
        storage_.reset();
        fail("Start", qString(core_error));
        return;
      }
    }

    if (config_.udp.enabled) {
      udp_ = std::make_unique<UdpSenderService>();
      std::string udp_error;
      if (!udp_->start(config_.udp, config_.scan.x_pixel_count, config_.scan.y_line_count, udp_error)) {
        udp_.reset();
        const auto cleanup = stopRuntime(false, qString(udp_error), true);
        fail("Start", qString(udp_error + "; " + cleanup.errorSummary()));
        return;
      }
    }

    processing_->setProcessedFrameCallback({});
    processing_->setProcessingConfigCallback([this](ProcessingConfigEvent event) {
      if (storage_ != nullptr && config_.storage.raw_enabled) {
        std::string error;
        if (storage_->enqueueProcessingEvent(std::move(event), error) != EnqueueResult::Accepted) {
          storage_failure_pending_ = true;
        }
      }
    });
    processing_->setPointCloudFrameCallback(
        [this](std::shared_ptr<const PointCloudSnapshot> frame) {
      if (udp_ != nullptr) { udp_->enqueue(frame); }
      if (storage_ != nullptr && config_.storage.processed_enabled) {
        std::string error_message;
        const auto result = storage_->enqueuePointCloud(std::move(frame), error_message);
        if (result != EnqueueResult::Accepted) {
          storage_failure_pending_ = true;
        }
      }
    });

    std::string core_error;
    if (!processing_->start(core_error)) {
      const auto cleanup = stopRuntime(false, qString(core_error), true);
      fail("Start", qString(core_error + "; " + cleanup.errorSummary()));
      return;
    }

    state_ = OperationState::Preview;
    publishStatus("Arming EDFA and digitizer before enabling the MCU trigger...");
    if (session_ == nullptr || !session_->arm(core_error, cancelled)) {
      const auto start_error = core_error;
      const auto cleanup = stopRuntime(false, qString(start_error), true);
      fail("Start", qString(start_error + "; " + cleanup.errorSummary()));
      return;
    }

    storage_failure_pending_ = false;
    acquisition_accepting_.store(true);
    acquisition_worker_ = std::make_unique<ContinuousAcquisitionWorker>(*session_);
    if (!acquisition_worker_->start(
            [this](RawFrameBatchPtr batch, std::string& batch_error) {
              return consumeBatch(std::move(batch), batch_error);
            },
             [this](bool failed, std::string reason) {
               QMetaObject::invokeMethod(this,
                   [this, failed, reason = std::move(reason)] {
                     if (running_ || (session_ != nullptr && session_->armed())) {
                       stopRuntime(false, qString(reason), failed,
                           failed ? ProcessingStopMode::DiscardPending : ProcessingStopMode::DrainPending);
                     }
                  },
                  Qt::QueuedConnection);
            },
            core_error)) {
      const auto worker_error = core_error;
      const auto cleanup = stopRuntime(false, qString(worker_error), true);
      fail("Start", qString(worker_error + "; " + cleanup.errorSummary()));
      return;
    }
    publishStatus("DMA worker ready; enabling the MCU trigger source...");
    if (!session_->enableTrigger(core_error, cancelled)) {
      const auto trigger_error = core_error;
      const auto cleanup = stopRuntime(false, qString(trigger_error), true);
      fail("Start", qString(trigger_error + "; " + cleanup.errorSummary()));
      return;
    }

    running_ = true;
    recording_ = config_.storage.raw_enabled || config_.storage.processed_enabled;
    state_ = recording_ ? OperationState::Recording : OperationState::Acquiring;
    next_plot_snapshot_ = {};
    next_cloud_snapshot_ = {};
    ui_timer_->start();
    status_publish_timer_.restart();
    emitLog("INFO", "Acquisition",
            "Global START completed; continuous full-period DMA batches are active");
    if (udp_ != nullptr) {
      emitLog("INFO", "UDP", QString("Sending point frames to %1:%2")
                                 .arg(qString(config_.udp.target_ip))
                                 .arg(config_.udp.target_port));
    }
    publishStatus(recording_ ? "Acquiring and recording" : "Acquiring");
    emit commandCompleted("Start", "Acquisition started");
  }

  void stopRuntimeCommand() {
    if (!running_ && (session_ == nullptr || !session_->armed())) {
      publishStatus("Already stopped");
      emit commandCompleted("Stop", "Acquisition is not running");
      return;
    }
    const auto result = stopRuntime(false, "Stopped by operator");
    if (result.succeeded()) {
      emit commandCompleted("Stop", "Acquisition stopped cleanly");
    } else {
      emit commandFailed("Stop", qString(result.errorSummary()));
    }
  }

  void emergencyStopRuntime() {
    const auto result = stopRuntime(true, "Emergency stop", true);
    if (result.succeeded()) {
      emitLog("CRITICAL", "Safety", "Emergency stop sequence completed with device acknowledgements");
      emit commandCompleted("Emergency stop", "Emergency stop sequence completed");
    } else {
      emitLog("CRITICAL", "Safety", "Emergency stop/session errors: " + qString(result.errorSummary()));
      emit commandFailed("Emergency stop", qString(result.errorSummary()));
    }
  }

  void updateProcessingRuntime(ProcessingConfig config) {
    if (running_ && config_.runtime.acquisition_source == AcquisitionSource::Replay &&
        config_.runtime.replay_processing_history) {
      reject("Processing update", "Stop replay and disable Recorded processing to override recorded settings");
      return;
    }
    if (!configured_ || processing_ == nullptr) {
      reject("Processing update", "Apply Setup before updating processing settings");
      return;
    }
    std::string error;
    const auto next_revision = processing_revision_ + 1U;
    if (running_) {
      if (!processing_->updateRuntimeConfig(config, next_revision, error)) {
        reject("Processing update", qString(error));
        return;
      }
      processing_revision_ = next_revision;
      config_.processing = config;
      emitLog("INFO", "Processing", "Peak and preprocessing settings queued for the next frame boundary");
      publishStatus("Runtime processing settings updated");
      emit commandCompleted("Processing update", "Settings apply on the next processed frame");
      return;
    }

    auto candidate = config_;
    candidate.processing = config;
    auto replacement = std::make_unique<ProcessingService>(createFftBackend(config.fft_backend));
    if (!replacement->configure(candidate, next_revision, error)) {
      reject("Processing update", qString(error));
      return;
    }
    replacement->setSelectedRecordIndex(selected_record_index_);
    processing_ = std::move(replacement);
    processing_revision_ = next_revision;
    config_.processing = config;
    emitLog("INFO", "Processing", "Processing settings updated without reconnecting devices");
    publishStatus("Processing settings updated; device state preserved");
    emit commandCompleted("Processing update", "Settings updated without device reconnect");
  }

  void setSelectedAScanRuntime(std::uint32_t record_index) {
    selected_record_index_ = config_.digitizer.records_per_buffer == 0U
        ? 0U
        : std::min(record_index, config_.digitizer.records_per_buffer - 1U);
    if (processing_ != nullptr) {
      processing_->setSelectedRecordIndex(selected_record_index_);
    }
    emitLog("INFO", "Live View", QString("Selected A-scan %1 for Time Domain and FFT display")
                                     .arg(selected_record_index_));
  }

  void setLivePlotIndexRuntime(int plot_index) {
    const int next_index = std::clamp(plot_index, -1, 5);
    if (next_index == active_live_plot_index_) {
      return;
    }
    active_live_plot_index_ = next_index;
    if (next_index == 5) next_cloud_snapshot_ = {};
    else next_plot_snapshot_ = {};
    switch (active_live_plot_index_) {
      case 0: last_waveform_snapshot_.reset(); break;
      case 1: last_fft_snapshot_.reset(); break;
      case 2:
      case 3: last_scan_line_snapshot_.reset(); break;
      case 4: last_bscan_snapshot_.reset(); break;
      case 5: last_point_cloud_snapshot_.reset(); break;
      default: break;
    }
    publishSnapshots(true);
  }

  void setEdfaOutputRuntime(bool enabled) {
    std::string error;
    if (adapters_.edfa == nullptr) {
      reject("EDFA output", "EDFA controller is unavailable");
      return;
    }
    if (enabled &&
        (!adapters_.edfa->setControlMode(config_.edfa.control_mode, error) ||
         !adapters_.edfa->setOutputSetpoint(config_.edfa.output_setpoint, error) ||
         !adapters_.edfa->setOutputEnabled(true, error))) {
      std::string ignored;
      adapters_.edfa->emergencyOff(ignored);
      reject("EDFA output", qString(error));
      publishStatus("EDFA output enable failed");
      return;
    }
    if (!enabled && !adapters_.edfa->setOutputEnabled(false, error)) {
      reject("EDFA output", qString(error));
      publishStatus("EDFA output disable failed");
      return;
    }
    emitLog(enabled ? "WARNING" : "INFO", "EDFA",
            enabled
                ? QString("EDFA APC output enabled at %1 dBm")
                      .arg(config_.edfa.output_setpoint.value, 0, 'f', 1)
                : "EDFA output disabled");
    publishStatus(enabled ? "EDFA output enabled" : "EDFA output disabled");
    emit commandCompleted("EDFA output", enabled ? "Output enabled" : "Output disabled");
  }

  void uploadMcuWaveformRuntime(std::uint64_t epoch) {
    if (config_.mcu.scanner_type == ScannerType::Polygon) {
      emit mcuUploadProgress(McuUploadProgress{McuUploadStage::Failed, 0, 0,
          "Polygon scan rows are stored in Gecko firmware; no waveform upload is required"});
      reject("MCU waveform", "Select MEMS Mirror to upload a waveform");
      return;
    }
    const auto cancelled = cancellationCheck(epoch);
    if (cancelled()) { reject("MCU waveform", "Upload request cancelled"); return; }
    const auto report = [this](McuUploadStage stage, std::uint32_t completed,
                               std::uint32_t total, const QString& detail) {
      emit mcuUploadProgress(McuUploadProgress{
          stage, completed, total, detail.toStdString()});
    };
    report(McuUploadStage::Preparing, 0, 0, "Preparing configured waveform");
    if (!connected_) {
      report(McuUploadStage::Failed, 0, 0, "Connect the runtime before uploading a waveform");
      reject("MCU waveform", "Connect the runtime before uploading a waveform");
      return;
    }
    if (!config_.mcu.enabled) {
      report(McuUploadStage::Complete, 0, 0, "MCU bypass active");
      emit commandCompleted("MCU waveform", "MCU is disabled; bypass remains ready");
      return;
    }
    std::string error;
    McuWaveformInfo waveform_info;
    std::string legacy_waveform_bytes;
    std::vector<McuWaveformFrame> frames;
    mcu_waveform_revision_ = 0;
    uploaded_legacy_waveform_bytes_.clear();
    uploaded_legacy_waveform_extension_.clear();
    if (config_.mcu.waveform_source == McuWaveformSource::LegacyXymFile) {
      const auto source_path = std::filesystem::path(config_.mcu.waveform_file);
      std::ifstream source(source_path, std::ios::binary);
      if (!source.is_open()) {
        error = "Unable to open legacy X/Y/M waveform file: " + source_path.string();
      } else {
        legacy_waveform_bytes.assign(std::istreambuf_iterator<char>(source),
                                     std::istreambuf_iterator<char>());
        if (source.bad()) {
          error = "Unable to read the complete legacy X/Y/M waveform file";
        } else {
          frames = McuProtocol::buildConfiguredLegacyXymWaveform(
              config_, legacy_waveform_bytes, waveform_info, error);
        }
      }
    } else {
      frames = McuProtocol::buildConfiguredWaveform(config_, waveform_info, error);
    }
    if (frames.empty()) {
      report(McuUploadStage::Failed, 0, 0, qString(error));
      reject("MCU waveform", qString(error));
      return;
    }
    if (waveform_info.marker_rising_edges != config_.scan.y_line_count) {
      const auto message = QString("Waveform contains %1 B-trigger rising edges, but B-scans / frame is %2")
                               .arg(waveform_info.marker_rising_edges)
                               .arg(config_.scan.y_line_count);
      report(McuUploadStage::Failed, 0, waveform_info.output_point_count, message);
      reject("MCU waveform", message);
      return;
    }
    if (adapters_.mcu == nullptr) {
      report(McuUploadStage::Failed, 0, waveform_info.output_point_count,
             "MCU controller is not available");
      reject("MCU waveform", "MCU controller is not available");
      return;
    }
    const auto trigger_shift_us = static_cast<double>(waveform_info.trigger_shift_samples) *
        1.0e6 / waveform_info.output_sample_rate_hz;
    const auto trigger_shift_summary =
        QString("B-trigger offset %1 samples (%2 us)")
            .arg(waveform_info.trigger_shift_samples)
            .arg(trigger_shift_us, 0, 'f', 1);
    emitLog("INFO", "MCU",
            QString("Uploading %1 points to %2 | %3")
                .arg(waveform_info.output_point_count)
                .arg(qString(adapters_.mcu->name()))
                .arg(trigger_shift_summary));
    bool failure_reported = false;
    const auto progress = [this, &failure_reported](const McuUploadProgress& update) {
      failure_reported = failure_reported || update.stage == McuUploadStage::Failed;
      emit mcuUploadProgress(update);
    };
    if (!adapters_.mcu->uploadWaveform(frames, error, progress, cancelled)) {
      if (!failure_reported) {
        report(McuUploadStage::Failed, 0, waveform_info.output_point_count, qString(error));
      }
      reject("MCU waveform", qString(error));
      return;
    }
    mcu_waveform_revision_ = config_revision_;
    if (waveform_info.source == McuWaveformSource::LegacyXymFile) {
      uploaded_legacy_waveform_bytes_ = std::move(legacy_waveform_bytes);
      const auto extension = std::filesystem::path(config_.mcu.waveform_file).extension();
      uploaded_legacy_waveform_extension_ = extension.empty() ? ".txt" : extension.string();
    }
    const auto loaded_status = adapters_.mcu->status();
    if (waveform_info.source == McuWaveformSource::LegacyXymFile) {
      auto message = QString("Uploaded legacy X/Y/M waveform: %1 source points @ %2 Hz -> %3 points @ %4 Hz | "
                             "%5 B-trigger edges")
                         .arg(waveform_info.source_point_count)
                         .arg(waveform_info.source_sample_rate_hz, 0, 'g', 10)
                         .arg(waveform_info.output_point_count)
                         .arg(waveform_info.output_sample_rate_hz, 0, 'g', 10)
                         .arg(waveform_info.marker_rising_edges);
      if (waveform_info.resampled) {
        message += " | resampled";
      }
      message += QString(" | command range X [%1, %2], Y [%3, %4] | B-scan parity %5 | %6 | %7")
                     .arg(waveform_info.minimum_x_command, 0, 'g', 6)
                     .arg(waveform_info.maximum_x_command, 0, 'g', 6)
                     .arg(waveform_info.minimum_y_command, 0, 'g', 6)
                     .arg(waveform_info.maximum_y_command, 0, 'g', 6)
                     .arg(config_.scan.bidirectional
                              ? "ON (odd lines reversed)"
                              : "BYPASS (acquisition order)")
                     .arg(trigger_shift_summary)
                     .arg(qString(loaded_status.last_ack));
      emitLog("INFO", "MCU", message);
    } else {
      emitLog("INFO", "MCU",
              QString("Uploaded generated raster: %1 points | %2 B-trigger edges | %3")
                  .arg(waveform_info.output_point_count)
                  .arg(waveform_info.marker_rising_edges)
                  .arg(trigger_shift_summary));
    }
    publishStatus("MCU waveform loaded");
    emit commandCompleted("MCU waveform",
                          QString("%1-point waveform uploaded | %2 B-triggers | %3 | %4")
                              .arg(waveform_info.output_point_count)
                              .arg(waveform_info.marker_rising_edges)
                              .arg(trigger_shift_summary)
                              .arg(qString(loaded_status.last_ack)));
  }

  void clearScannerFaultRuntime() {
    if (!connected_ || running_ || !config_.mcu.enabled || config_.mcu.scanner_type != ScannerType::Polygon) {
      reject("Clear scanner fault", "Connect an idle Polygon controller first"); return;
    }
    std::string error;
    if (!adapters_.mcu->clearFault(error)) { reject("Clear scanner fault", qString(error)); return; }
    adoptPolygonSettingsReadback();
    scanner_timer_->start();
    publishStatus("Polygon fault cleared; MCU delay read back");
    emit commandCompleted("Clear scanner fault", "Polygon ready");
  }

  void setScannerTriggerDelayRuntime(std::uint32_t delay_us) {
    if (!connected_ || !config_.mcu.enabled || config_.mcu.scanner_type != ScannerType::Polygon) {
      reject("Scanner delay", "Connect a Polygon controller first"); return;
    }
    // Recordings keep one scanner timing snapshot for the complete session.
    if (recording_) {
      reject("Scanner delay", "Stop recording before changing the scanner trigger delay"); return;
    }
    if (delay_us < 1 || delay_us > 3739) {
      reject("Scanner delay", "Polygon delay must be 1..3739 us"); return;
    }
    // Match the Python MCU tester: DELAY validates the firmware's integer range
    // and UART reply, without deriving a record-count limit from the SOS phase.
    std::string error;
    if (!adapters_.mcu->setTriggerDelay(delay_us, error)) {
      const auto mcu = adapters_.mcu->status();
      if (running_ && (!mcu.device.connected || !mcu.device.ready)) stopRuntime(false, qString(error), true);
      publishStatus(qString(error));
      reject("Scanner delay", qString(error)); return;
    }
    config_.mcu.polygon_delay_us = delay_us;
    emitLog("INFO", "MCU", QString("UART trigger delay requested: %1 us").arg(delay_us));
    publishStatus(qString(adapters_.mcu->status().device.detail));
    emit commandCompleted("Scanner delay", QString("%1 us accepted; see MCU applied/requested readback").arg(delay_us));
  }

  void setScannerYAmplitudeRuntime(std::uint32_t amplitude_pm) {
    if (!connected_ || !config_.mcu.enabled || config_.mcu.scanner_type != ScannerType::Polygon) {
      reject("Scanner Y range", "Connect a Polygon controller first"); return;
    }
    if (recording_) {
      reject("Scanner Y range", "Stop recording before changing the scanner Y range"); return;
    }
    if (amplitude_pm > 1000) { reject("Scanner Y range", "Use a normalized range from 0.000 to 1.000"); return; }
    std::string error;
    if (!adapters_.mcu->setYAmplitude(amplitude_pm, error)) {
      const auto mcu = adapters_.mcu->status();
      if (running_ && (!mcu.device.connected || !mcu.device.ready)) stopRuntime(false, qString(error), true);
      publishStatus(qString(error));
      reject("Scanner Y range", qString(error)); return;
    }
    config_.mcu.polygon_y_amplitude_pm = amplitude_pm;
    emitLog("INFO", "MCU", QString("UART Y range requested: +/- %1 (normalized)").arg(amplitude_pm / 1000.0, 0, 'f', 3));
    publishStatus(qString(adapters_.mcu->status().device.detail));
    emit commandCompleted("Scanner Y range", "YAMP accepted; see MCU applied/requested readback");
  }

  void setDisplayUpdateRatesRuntime(double plot_hz, double cloud_hz) {
    if (!std::isfinite(plot_hz) || plot_hz < 1.0 || plot_hz > 60.0 ||
        !std::isfinite(cloud_hz) || cloud_hz < 1.0 || cloud_hz > 30.0) {
      reject("Display update", "Use plot refresh 1..60 Hz and point-cloud refresh 1..30 Hz");
      return;
    }
    // Presentation rates do not configure acquisition, processing, or storage.
    config_.ui.plot_update_hz = plot_hz;
    config_.ui.point_cloud_update_hz = cloud_hz;
    next_plot_snapshot_ = {};
    next_cloud_snapshot_ = {};
    publishStatus("Display refresh rates updated without restarting acquisition");
    emit commandCompleted("Display update", QString("Plots %1 Hz | 3D %2 Hz").arg(plot_hz).arg(cloud_hz));
  }

  void captureSegmentationSnapshotRuntime() {
    if (processing_ == nullptr) {
      reject("Capture snapshot", "No processing service is configured");
      return;
    }
    const auto snapshot = processing_->snapshots().latestWaveform();
    if (snapshot == nullptr) {
      reject("Capture snapshot", "No frame is available yet");
      return;
    }
    emit segmentationSnapshotReady(snapshot);
    emit commandCompleted("Capture snapshot", QString("Frame %1 frozen").arg(snapshot->frame_id));
  }

  void shutdown() {
    if (running_) {
      stopRuntime(true, "Application shutdown");
    }
    stopEdfaMonitor();
    if (session_ != nullptr) {
      session_->disconnect();
    }
    connected_ = false;
  }

 signals:
  void statusChanged(fmcw::RuntimeStatus status);
  void waveformReady(fmcw::WaveformSnapshotPtr snapshot);
  void fftReady(fmcw::FftSnapshotPtr snapshot);
  void scanLineReady(fmcw::ScanLineSnapshotPtr snapshot);
  void bscanReady(fmcw::BScanSnapshotPtr snapshot);
  void pointCloudReady(fmcw::PointCloudSnapshotPtr snapshot);
  void segmentationSnapshotReady(fmcw::WaveformSnapshotPtr snapshot);
  void mcuUploadProgress(fmcw::McuUploadProgress progress);
  void logMessage(QString level, QString source, QString message);
  void commandFailed(QString command, QString message);
  void commandCompleted(QString command, QString message);

 private:
  void adoptPolygonSettingsReadback() {
    if (!connected_ || !config_.mcu.enabled || config_.mcu.scanner_type != ScannerType::Polygon) return;
    // Like the Python tester, connection reads the MCU setting; it does not
    // overwrite a measured phase with the profile's default delay.
    const auto mcu = adapters_.mcu->status();
    if (mcu.device.connected && mcu.requested_trigger_delay_us >= 1 && mcu.requested_trigger_delay_us <= 3739)
      config_.mcu.polygon_delay_us = mcu.requested_trigger_delay_us;
    if (mcu.device.connected) {
      config_.mcu.polygon_y_amplitude_pm = mcu.y_amplitude_supported
          ? std::optional<std::uint32_t>(mcu.requested_y_amplitude_pm) : std::nullopt;
    }
  }

  CancellationCheck cancellationCheck(std::uint64_t epoch) const {
    return [state = cancellation_epoch_, epoch] { return state->load() != epoch; };
  }
  bool selectRuntimeAdapters(AcquisitionSource source, QString& error,
                             ScannerType scanner = ScannerType::MemsMirror) {
    if (session_ != nullptr && active_source_ == source && active_scanner_ == scanner) {
      return true;
    }
    if (acquisition_worker_ != nullptr) {
      error = "Stop the acquisition worker before changing runtime source";
      return false;
    }
    session_.reset();
    adapters_ = dependencies_.adapters ? dependencies_.adapters(source) : createRuntimeAdapters(source, scanner);
    if (!adapters_) {
      error = "Runtime adapter factory could not create the selected source";
      return false;
    }
    session_ = std::make_unique<AcquisitionSession>(
        *adapters_.digitizer, *adapters_.edfa, *adapters_.mcu);
    active_source_ = source;
    active_scanner_ = scanner;
    error.clear();
    return true;
  }

  bool configureRuntime(const SystemConfig& config, QString& error) {
    if (running_) {
      error = "Stop acquisition before applying hardware or FFT backend changes";
      return false;
    }

    // Validate a candidate before tearing down the working session.
    if (ConfigValidator::validate(config).hasErrors()) {
      error = "Configuration validation failed; existing setup is unchanged";
      return false;
    }
    auto candidate = std::make_unique<ProcessingService>(createFftBackend(config.processing.fft_backend));
    std::string core_error;
    const auto next_revision = config_revision_ + 1U;
    if (!candidate->configure(config, next_revision, core_error)) {
      error = qString(core_error);
      return false;
    }


    const bool reconnect = connected_;
    const bool retain_mcu_waveform = configured_ &&
        mcu_waveform_revision_ == config_revision_ &&
        active_source_ == config.runtime.acquisition_source &&
        mcuWaveformContractEquivalent(config_, config);
    if (reconnect) {
      stopEdfaMonitor();
      if (session_ != nullptr) {
        session_->disconnect();
      }
      connected_ = false;
    }
    if (!selectRuntimeAdapters(config.runtime.acquisition_source, error, config.mcu.scanner_type)) {
      return false;
    }
    processing_.reset();
    storage_.reset();

    processing_ = std::move(candidate);
    selected_record_index_ = std::min(selected_record_index_, config.digitizer.records_per_buffer - 1U);
    processing_->setSelectedRecordIndex(selected_record_index_);
    if (session_ == nullptr || !session_->configure(config, next_revision, core_error)) {
      processing_.reset();
      error = qString(core_error);
      return false;
    }

    config_ = config;
    next_plot_snapshot_ = {};
    next_cloud_snapshot_ = {};
    config_revision_ = next_revision;
    processing_revision_ = next_revision;
    if (retain_mcu_waveform) {
      mcu_waveform_revision_ = next_revision;
    } else {
      mcu_waveform_revision_ = 0;
      uploaded_legacy_waveform_bytes_.clear();
      uploaded_legacy_waveform_extension_.clear();
    }
    configured_ = true;
    state_ = OperationState::Configured;

    if (reconnect) {
      if (!session_->connect(core_error)) {
        error = qString(core_error);
        return false;
      }
      connected_ = true;
      adoptPolygonSettingsReadback();
      state_ = OperationState::Ready;
      startEdfaMonitor();
    }
    publishStatus(reconnect ? "Configuration applied and devices reconnected" : "Configuration applied");
    emitLog("INFO", "Configuration",
            QString("Applied profile '%1' as revision %2")
                .arg(qString(config_.profile.name))
                .arg(config_revision_));
    if (retain_mcu_waveform) {
      emitLog("INFO", "MCU", "Existing waveform retained; scanner upload contract is unchanged");
    }
    error.clear();
    return true;
  }

  bool consumeBatch(RawFrameBatchPtr batch, std::string& error) {
    if (!acquisition_accepting_.load() || processing_ == nullptr || !batch) {
      error = "Runtime is no longer accepting DMA batches";
      return false;
    }
    if (storage_ != nullptr && config_.storage.raw_enabled) {
      const auto storage_result = storage_->enqueueRawBatch(batch, error);
      if (storage_result != EnqueueResult::Accepted) {
        if (error.empty()) {
          error = "Raw storage queue stopped";
        }
        return false;
      }
    }
    const auto processing_result = processing_->enqueueBatch(std::move(batch), error);
    if (processing_result != ProcessingEnqueueResult::Accepted) {
      if (error.empty()) {
        error = "Processing batch queue stopped";
      }
      return false;
    }
    if (storage_failure_pending_.load()) {
      error = "Processed storage queue stopped";
      return false;
    }
    error.clear();
    return true;
  }

  void startEdfaMonitor() {
    stopEdfaMonitor();
    if (connected_ && config_.mcu.enabled && config_.mcu.scanner_type == ScannerType::Polygon) {
      scanner_timer_->start();
    }
    if (!connected_ || adapters_.edfa == nullptr ||
        config_.edfa.mode != EdfaMode::Controlled) {
      return;
    }

    edfa_monitor_stop_.store(false);
    const auto generation = ++edfa_monitor_generation_;
    auto* controller = adapters_.edfa.get();
    const bool stop_on_disconnect = config_.edfa.stop_acquisition_on_disconnect;
    edfa_monitor_thread_ = std::thread([this, controller, stop_on_disconnect, generation] {
      std::uint32_t consecutive_failures = 0U;
      bool failure_reported = false;
      while (!edfa_monitor_stop_.load()) {
        {
          std::unique_lock<std::mutex> lock(edfa_monitor_mutex_);
          if (edfa_monitor_cv_.wait_for(lock, std::chrono::seconds(1),
                                        [this] { return edfa_monitor_stop_.load(); })) {
            break;
          }
        }

        std::string poll_error;
        if (controller->pollStatus(poll_error)) {
          consecutive_failures = 0U;
          if (failure_reported) {
            failure_reported = false;
            QMetaObject::invokeMethod(this, [this, generation] {
              if (generation != edfa_monitor_generation_.load()) {
                return;
              }
              emitLog("INFO", "EDFA", "Periodic status communication recovered");
              publishStatus(running_ ? "Acquiring DMA batches" : "EDFA status restored");
            }, Qt::QueuedConnection);
          } else {
            QMetaObject::invokeMethod(this, [this, generation] {
              if (generation != edfa_monitor_generation_.load()) {
                return;
              }
              if (connected_) {
                publishStatus(running_ ? "Acquiring DMA batches" : "EDFA status updated");
              }
            }, Qt::QueuedConnection);
          }
          continue;
        }

        ++consecutive_failures;
        if (consecutive_failures < 3U || failure_reported) {
          continue;
        }
        failure_reported = true;
        const auto message = QString("EDFA status poll failed 3 consecutive times: %1")
                                 .arg(qString(poll_error));
        if (stop_on_disconnect) {
          edfa_monitor_stop_.store(true);
        }
        QMetaObject::invokeMethod(this, [this, message, stop_on_disconnect, generation] {
          if (generation != edfa_monitor_generation_.load()) {
            return;
          }
          emitLog("ERROR", "EDFA", message);
          if (stop_on_disconnect && running_) {
            stopEdfaMonitor();
            stopRuntime(false, message, true);
          } else {
            publishStatus(message);
          }
        }, Qt::QueuedConnection);
      }
    });
  }

  void stopEdfaMonitor() {
    if (scanner_timer_ != nullptr) scanner_timer_->stop();
    edfa_monitor_stop_.store(true);
    ++edfa_monitor_generation_;
    edfa_monitor_cv_.notify_all();
    if (edfa_monitor_thread_.joinable()) {
      edfa_monitor_thread_.join();
    }
  }

  void publishPeriodic() {
    if (!running_ || processing_ == nullptr) {
      return;
    }
    if (storage_failure_pending_.load()) {
      stopRuntime(false, "Processed storage queue stopped", true);
      return;
    }
    std::string processing_stop_reason;
    if (processing_->stopRequested(processing_stop_reason)) {
      stopRuntime(false, qString(processing_stop_reason), true);
      return;
    }
    if (storage_ != nullptr && storage_->status().stop_requested) {
      stopRuntime(false, qString(storage_->status().stop_reason), true);
      return;
    }
    publishSnapshots();
    if (!status_publish_timer_.isValid() ||
        status_publish_timer_.elapsed() >= kStatusUpdateIntervalMs) {
      status_publish_timer_.restart();
      publishStatus(recording_ ? "Acquiring DMA batches and recording" : "Acquiring DMA batches");
    }
  }

  void publishSnapshots(bool force = false) {
    if (processing_ == nullptr || active_live_plot_index_ < 0) {
      return;
    }
    const bool cloud = active_live_plot_index_ == 5;
    auto& next_snapshot = cloud ? next_cloud_snapshot_ : next_plot_snapshot_;
    const auto now = std::chrono::steady_clock::now();
    if (!force && now < next_snapshot) return;
    bool published = false;
    switch (active_live_plot_index_) {
      case 0: {
        const auto snapshot = processing_->snapshots().latestWaveform();
        if (snapshot != nullptr && snapshot != last_waveform_snapshot_) {
          last_waveform_snapshot_ = snapshot;
          emit waveformReady(snapshot);
          published = true;
        }
        break;
      }
      case 1: {
        const auto snapshot = processing_->snapshots().latestFft();
        if (snapshot != nullptr && snapshot != last_fft_snapshot_) {
          last_fft_snapshot_ = snapshot;
          emit fftReady(snapshot);
          published = true;
        }
        break;
      }
      case 2:
      case 3: {
        const auto snapshot = processing_->snapshots().latestScanLine();
        if (snapshot != nullptr && snapshot != last_scan_line_snapshot_) {
          last_scan_line_snapshot_ = snapshot;
          emit scanLineReady(snapshot);
          published = true;
        }
        break;
      }
      case 4: {
        const auto snapshot = processing_->snapshots().latestBScan();
        if (snapshot != nullptr && snapshot != last_bscan_snapshot_) {
          last_bscan_snapshot_ = snapshot;
          emit bscanReady(snapshot);
          published = true;
        }
        break;
      }
      case 5: {
        const auto snapshot = processing_->snapshots().latestPointCloud();
        if (snapshot != nullptr && snapshot != last_point_cloud_snapshot_) {
          last_point_cloud_snapshot_ = snapshot;
          emit pointCloudReady(snapshot);
          published = true;
        }
        break;
      }
      default:
        break;
    }
    if (!published) return;
    const double rate = cloud ? std::clamp(config_.ui.point_cloud_update_hz, 1.0, 30.0)
                              : std::clamp(config_.ui.plot_update_hz, 1.0, 60.0);
    const auto period = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
        std::chrono::duration<double>(1.0 / rate));
    if (force || next_snapshot == std::chrono::steady_clock::time_point{}) {
      next_snapshot = now + period;
    } else {
      // Keep the original phase after a late tick; publish once and skip missed slots.
      next_snapshot += period * ((now - next_snapshot) / period + 1);
    }
  }

  StopResult stopRuntime(bool emergency, const QString& reason, bool error_state = false,
                        ProcessingStopMode processing_mode = ProcessingStopMode::DiscardPending) {
    StopResult result;
    QElapsedTimer total_stop_timer;
    total_stop_timer.start();
    if (ui_timer_ != nullptr) {
      ui_timer_->stop();
    }
    if (acquisition_worker_ != nullptr) {
      acquisition_worker_->requestStop();
    }
    acquisition_accepting_.store(false);
    state_ = OperationState::Stopping;
    active_operation_ = "HARDWARE";
    publishStatus("Stopping MCU trigger, digitizer, processing, storage, and EDFA...");
    std::string error;
    QElapsedTimer stage_timer;
    stage_timer.start();
    if (session_ != nullptr) {
      bool stopped = false;
      if (emergency) {
        stopped = session_->emergencyStop(error);
      } else {
        stopped = session_->stop(error);
      }
      if (!stopped && error.empty()) { error = "Device stop was not confirmed"; }
    }
    result.add("Hardware", error);
    emitLog(error.empty() ? "INFO" : "ERROR", "Stop",
            QString("Hardware stop %1 in %2 ms")
                .arg(error.empty() ? "acknowledged" : "unconfirmed").arg(stage_timer.elapsed()));
    active_operation_ = "ACQUISITION WORKER";
    publishStatus(error.empty() ? "Hardware stop acknowledged; releasing acquisition worker..."
                                : "Hardware stop unconfirmed; releasing remaining workers...");

    stage_timer.restart();
    auto stage_error = waitForAcquisitionWorker();
    result.add("Acquisition", stage_error);
    emitLog(stage_error.empty() ? "INFO" : "ERROR", "Stop",
            QString("Acquisition worker stopped in %1 ms").arg(stage_timer.elapsed()));
    active_operation_ = "PROCESSING";
    publishStatus(processing_mode == ProcessingStopMode::DiscardPending
        ? "Discarding pending signal-processing batches..." : "Draining final signal-processing batches...");

    stage_timer.restart();
    stage_error = stopProcessing(reason, processing_mode);
    result.add("Processing", stage_error);
    emitLog(stage_error.empty() ? "INFO" : "ERROR", "Stop",
            QString("Processing stopped in %1 ms").arg(stage_timer.elapsed()));
    active_operation_ = "UDP";
    publishStatus("Stopping UDP sender...");

    stage_timer.restart();
    stage_error = stopUdp();
    result.add("UDP", stage_error);
    emitLog(stage_error.empty() ? "INFO" : "ERROR", "Stop",
            QString("UDP sender stopped in %1 ms").arg(stage_timer.elapsed()));
    active_operation_ = "STORAGE";
    publishStatus("Finalizing queued storage data...");

    stage_timer.restart();
    stage_error = stopStorage(result.succeeded() ? reason : qString(result.errorSummary()),
                              error_state || emergency || !result.succeeded());
    result.add("Storage", stage_error);
    emitLog(stage_error.empty() ? "INFO" : "ERROR", "Stop",
            QString("Storage finalization %1 in %2 ms")
                .arg(stage_error.empty() ? "completed" : "failed").arg(stage_timer.elapsed()));
    error = result.errorSummary();
    running_ = false;
    recording_ = false;
    state_ = error_state || !error.empty()
        ? OperationState::Error
        : connected_ ? OperationState::Ready : OperationState::Configured;
    active_operation_.clear();
    emitLog(error.empty() ? "INFO" : "ERROR", "Acquisition",
            error.empty() ? QString("Stopped in %1 ms: %2").arg(total_stop_timer.elapsed()).arg(reason)
                          : QString("Stopped in %1 ms with error: %2")
                                .arg(total_stop_timer.elapsed())
                                .arg(qString(error)));
    publishSnapshots(true);
    publishStatus(error.empty() ? reason : qString(error));
    return result;
  }

  std::string waitForAcquisitionWorker() {
    if (acquisition_worker_ == nullptr) {
      return {};
    }
    std::string worker_error;
    if (!acquisition_worker_->waitUntilStopped(worker_error) && worker_error.empty()) {
      worker_error = "Acquisition worker failed to stop";
    }
    acquisition_status_ = acquisition_worker_->status();
    if (!worker_error.empty()) {
      emitLog("ERROR", "Acquisition worker", qString(worker_error));
    }
    acquisition_worker_.reset();
    return worker_error;
  }

  std::string stopProcessing(const QString& reason,
                      ProcessingStopMode mode = ProcessingStopMode::DrainPending) {
    if (processing_ == nullptr) {
      return {};
    }
    const auto queued_before_stop = processing_->status().queue_size;
    processing_->requestStop(reason.toStdString(), mode);
    std::string error;
    if (!processing_->waitUntilStopped(error) && error.empty()) {
      error = "Processing worker failed to stop";
    }
    if (mode == ProcessingStopMode::DiscardPending) {
      const auto discarded = processing_->status().batches_discarded_on_stop;
      emitLog("INFO", "Stop",
              QString("Discarded %1 of %2 queued processing batches")
                  .arg(discarded)
                  .arg(queued_before_stop));
    }
    return error;
  }

  std::string stopUdp() {
    if (udp_ == nullptr) {
      return {};
    }
    udp_->stop();
    const auto status = udp_->status();
    emitLog(status.send_errors == 0U ? "INFO" : "ERROR", "UDP",
            QString("UDP stopped: %1 frames, %2 packets, %3 dropped")
                .arg(status.frames_sent)
                .arg(status.packets_sent)
                .arg(status.dropped_frames));
    udp_.reset();
    return status.send_errors == 0U ? std::string{} : "UDP send errors occurred during the session";
  }

  std::string stopStorage(const QString& reason, bool failed = false) {
    if (storage_ == nullptr) {
      return {};
    }
    storage_->requestStop(reason.toStdString(), failed);
    std::string error;
    if (!storage_->waitUntilStopped(error) && error.empty()) {
      error = "Storage finalization failed";
    }
    return error;
  }

  void publishStatus(const QString& detail) {
    RuntimeStatus status;
    status.state = state_;
    status.configured = configured_;
    status.connected = connected_;
    status.running = running_;
    status.recording = recording_;
    status.cuda_fft_active = configured_ && processing_ != nullptr &&
        config_.processing.fft_backend == FftBackendKind::Cuda;
    status.plot_update_hz = config_.ui.plot_update_hz;
    status.point_cloud_update_hz = config_.ui.point_cloud_update_hz;
    status.config_revision = config_revision_;
    status.processing_revision = processing_revision_;
    status.detail = detail;
    status.source_name = qString(toString(active_source_));
    status.edfa_port = qString(config_.edfa.port);
    status.active_operation = active_operation_;
    AcquisitionTelemetrySnapshot telemetry;
    if (session_ != nullptr) {
      telemetry = session_->telemetry();
    }
    const auto acquisition_status = acquisition_worker_ != nullptr
        ? acquisition_worker_->status()
        : acquisition_status_;
    status.acquisition_batches_delivered = acquisition_status.batches_delivered;
    status.digitizer_ready = telemetry.digitizer.device.ready;
    status.edfa_ready = telemetry.edfa.device.ready;
    status.edfa_bypassed = telemetry.edfa.bypassed;
    status.edfa_connected = telemetry.edfa.device.connected;
    status.edfa_output_enabled = telemetry.edfa.output_enabled;
    status.edfa_telemetry_valid = telemetry.edfa.telemetry_valid;
    status.edfa_target_dbm = telemetry.edfa.setpoint.value;
    status.edfa_current_ma = telemetry.edfa.measured_current_ma;
    status.edfa_input_dbm = telemetry.edfa.measured_input_dbm;
    status.edfa_output_dbm = telemetry.edfa.measured_output_dbm;
    status.edfa_device_name = adapters_.edfa == nullptr ? QString() : qString(adapters_.edfa->name());
    status.edfa_control_mode = qString(toString(telemetry.edfa.control_mode)).toUpper();
    status.edfa_detail = qString(telemetry.edfa.device.detail);
    status.mcu_ready = telemetry.mcu.device.ready;
    status.mcu_bypassed = !config_.mcu.enabled;
    status.mcu_scan_active = telemetry.mcu.scan_enabled;
    status.mcu_trigger_delay_us = telemetry.mcu.trigger_delay_us;
    status.mcu_requested_trigger_delay_us = telemetry.mcu.requested_trigger_delay_us;
    status.mcu_trigger_delay_pending = telemetry.mcu.trigger_delay_pending;
    status.mcu_y_amplitude_supported = telemetry.mcu.y_amplitude_supported;
    status.mcu_y_amplitude_pm = telemetry.mcu.y_amplitude_pm;
    status.mcu_requested_y_amplitude_pm = telemetry.mcu.requested_y_amplitude_pm;
    status.mcu_y_amplitude_max_pm = telemetry.mcu.y_amplitude_max_pm;
    status.mcu_y_amplitude_pending = telemetry.mcu.y_amplitude_pending;
    status.mcu_sos_per_slot = telemetry.mcu.sos_per_slot;
    status.mcu_waveform_loaded = telemetry.mcu.device.ready && telemetry.mcu.waveform_points > 0U &&
        mcu_waveform_revision_ == config_revision_;
    status.mcu_waveform_points = telemetry.mcu.waveform_points;
    status.mcu_last_ack = qString(telemetry.mcu.last_ack);
    status.mcu_detail = qString(telemetry.mcu.device.detail);
    status.mcu_frame_time_ms = telemetry.mcu.waveform_points == 0U || !(config_.scan.scanner_sample_rate_hz > 0.0)
        ? 0.0
        : static_cast<double>(telemetry.mcu.waveform_points) * 1000.0 / config_.scan.scanner_sample_rate_hz;
    if (config_.mcu.scanner_type == ScannerType::Polygon) {
      status.mcu_frame_time_ms = telemetry.mcu.frame_time_ms > 0.0
          ? telemetry.mcu.frame_time_ms : derivedMcuFrameTimeMs(config_);
    }
    status.frames_received = telemetry.digitizer.frames_received;
    status.dma_buffers_received = telemetry.digitizer.dma_buffers_received;
    status.dma_buffer_drops = telemetry.digitizer.dma_buffer_drops;
    status.trigger_misses = telemetry.digitizer.trigger_misses;
    status.dma_bscan_rate_hz = telemetry.digitizer.dma_buffer_rate_hz;
    status.dma_bscan_period_ms = telemetry.digitizer.dma_buffer_period_ms;
    status.dma_buffers_configured = telemetry.digitizer.dma_buffers_configured;
    status.dma_buffers_posted = telemetry.digitizer.dma_buffers_posted;
    status.dma_buffers_in_use = telemetry.digitizer.dma_buffers_in_use;
    status.oldest_dma_lease_ms = telemetry.digitizer.oldest_dma_lease_ms;
    if (processing_ != nullptr) {
      const auto processing_status = processing_->status();
      status.frames_processed = processing_status.frames_processed;
      status.processing_queue_size = processing_status.queue_size;
      status.processing_queue_capacity = processing_status.queue_capacity;
      status.processing_latency_ms = processing_status.average_latency_ms;
      status.processing_batch_latency_ms = processing_status.last_batch_latency_ms;
      status.processing_batch_average_ms = processing_status.average_batch_latency_ms;
      status.processing_copy_latency_ms = processing_status.last_ownership_copy_latency_ms;
      status.processing_signal_latency_ms = processing_status.last_signal_processing_latency_ms;
      status.processing_batch_p50_ms = processing_status.batch_latency_p50_ms;
      status.processing_batch_p95_ms = processing_status.batch_latency_p95_ms;
      status.processing_batch_p99_ms = processing_status.batch_latency_p99_ms;
      status.processing_batch_max_ms = processing_status.maximum_batch_latency_ms;
      status.processing_deadline_ms = processing_status.batch_deadline_ms;
      status.processing_deadline_misses = processing_status.batch_deadline_misses;
      status.backend_name = qString(processing_status.backend_name);
      status.processing_revision = processing_status.processing_config_revision;
    }
    if (storage_ != nullptr) {
      const auto storage_status = storage_->status();
      status.frames_written = storage_status.raw_writer.frames_written +
                              storage_status.processed_writer.frames_written;
      status.storage_queue_size = storage_status.queue_size;
      status.storage_queue_capacity = storage_status.queue_capacity;
      status.raw_storage_queue_size = storage_status.raw_queue_size;
      status.raw_storage_queue_capacity = storage_status.raw_queue_capacity;
      status.raw_storage_queue_high_water = storage_status.raw_queue_high_water_mark;
      status.processed_storage_queue_size = storage_status.processed_queue_size;
      status.processed_storage_queue_capacity = storage_status.processed_queue_capacity;
      status.processed_storage_queue_high_water = storage_status.processed_queue_high_water_mark;
      status.raw_blocks_written = storage_status.raw_writer.blocks_written;
      status.raw_bytes_written = storage_status.raw_writer.bytes_written;
      status.storage_failed = storage_status.failed;
      status.storage_throughput_mbps = storage_status.raw_writer.throughput_mbps +
                                       storage_status.processed_writer.throughput_mbps;
      status.raw_storage_throughput_mbps = storage_status.raw_writer.throughput_mbps;
      status.processed_storage_throughput_mbps = storage_status.processed_writer.throughput_mbps;
      status.storage_stop_reason = storage_status.failed ? qString(storage_status.stop_reason) : QString{};
    }
    if (udp_ != nullptr) {
      const auto udp_status = udp_->status();
      status.udp_running = udp_status.running;
      status.udp_frames_sent = udp_status.frames_sent;
      status.udp_packets_sent = udp_status.packets_sent;
      status.udp_dropped_frames = udp_status.dropped_frames;
      status.udp_queue_size = udp_status.queue_size;
      status.udp_queue_capacity = udp_status.queue_capacity;
      status.udp_send_fps = udp_status.send_fps;
    }
    emit statusChanged(status);
  }

  void fail(const QString& command, const QString& message) {
    state_ = OperationState::Error;
    emitLog("ERROR", command, message);
    publishStatus(message);
    emit commandFailed(command, message);
  }

  void reject(const QString& command, const QString& message) {
    emitLog("WARNING", command, message);
    publishStatus(message);
    emit commandFailed(command, message);
  }

  void emitLog(const QString& level, const QString& source, const QString& message) {
    emit logMessage(level, source, message);
  }

  QString platform_name_;
  RuntimeDependencies dependencies_;
  std::shared_ptr<std::atomic_uint64_t> cancellation_epoch_;
  QTimer* ui_timer_ = nullptr;
  QTimer* scanner_timer_ = nullptr;
  QElapsedTimer status_publish_timer_;
  std::chrono::steady_clock::time_point next_plot_snapshot_{};
  std::chrono::steady_clock::time_point next_cloud_snapshot_{};
  RuntimeAdapters adapters_;
  std::unique_ptr<AcquisitionSession> session_;
  std::unique_ptr<ContinuousAcquisitionWorker> acquisition_worker_;
  std::unique_ptr<ProcessingService> processing_;
  std::unique_ptr<IStorageService> storage_;
  std::unique_ptr<UdpSenderService> udp_;
  SystemConfig config_;
  OperationState state_ = OperationState::Disconnected;
  std::uint64_t config_revision_ = 0;
  std::uint64_t processing_revision_ = 0;
  std::uint64_t mcu_waveform_revision_ = 0;
  std::string uploaded_legacy_waveform_bytes_;
  std::string uploaded_legacy_waveform_extension_;
  std::uint32_t selected_record_index_ = 0;
  int active_live_plot_index_ = -1;
  WaveformSnapshotPtr last_waveform_snapshot_;
  FftSnapshotPtr last_fft_snapshot_;
  ScanLineSnapshotPtr last_scan_line_snapshot_;
  BScanSnapshotPtr last_bscan_snapshot_;
  PointCloudSnapshotPtr last_point_cloud_snapshot_;
  AcquisitionSource active_source_ = AcquisitionSource::Simulator;
  ScannerType active_scanner_ = ScannerType::MemsMirror;
  ContinuousAcquisitionStatus acquisition_status_;
  bool configured_ = false;
  bool connected_ = false;
  bool running_ = false;
  bool recording_ = false;
  QString active_operation_;
  std::atomic_bool acquisition_accepting_{false};
  std::atomic_bool storage_failure_pending_{false};
  std::atomic_bool edfa_monitor_stop_{true};
  std::atomic_uint64_t edfa_monitor_generation_{0U};
  std::mutex edfa_monitor_mutex_;
  std::condition_variable edfa_monitor_cv_;
  std::thread edfa_monitor_thread_;
};

ApplicationController::ApplicationController(QString platform_name, QObject* parent)
    : ApplicationController(std::move(platform_name), RuntimeDependencies{}, parent) {}

ApplicationController::ApplicationController(QString platform_name, RuntimeDependencies dependencies,
                                             QObject* parent) : QObject(parent) {
  qRegisterMetaType<RuntimeStatus>();
  qRegisterMetaType<McuUploadProgress>();
  qRegisterMetaType<WaveformSnapshotPtr>();
  qRegisterMetaType<FftSnapshotPtr>();
  qRegisterMetaType<ScanLineSnapshotPtr>();
  qRegisterMetaType<BScanSnapshotPtr>();
  qRegisterMetaType<PointCloudSnapshotPtr>();

  worker_ = new RuntimeWorker(std::move(platform_name), std::move(dependencies), cancellation_epoch_);
  worker_->moveToThread(&runtime_thread_);
  connect(&runtime_thread_, &QThread::started, worker_, &RuntimeWorker::initialize);
  connect(&runtime_thread_, &QThread::finished, worker_, &QObject::deleteLater);
  connect(worker_, &RuntimeWorker::statusChanged, this,
          [this](RuntimeStatus status) { enqueueStatus(std::move(status)); }, Qt::DirectConnection);
  connect(worker_, &RuntimeWorker::waveformReady, this,
          [this](WaveformSnapshotPtr snapshot) { enqueueWaveform(std::move(snapshot)); },
          Qt::DirectConnection);
  connect(worker_, &RuntimeWorker::fftReady, this,
          [this](FftSnapshotPtr snapshot) { enqueueFft(std::move(snapshot)); },
          Qt::DirectConnection);
  connect(worker_, &RuntimeWorker::scanLineReady, this,
          [this](ScanLineSnapshotPtr snapshot) { enqueueScanLine(std::move(snapshot)); },
          Qt::DirectConnection);
  connect(worker_, &RuntimeWorker::bscanReady, this,
          [this](BScanSnapshotPtr snapshot) { enqueueBScan(std::move(snapshot)); },
          Qt::DirectConnection);
  connect(worker_, &RuntimeWorker::pointCloudReady, this,
          [this](PointCloudSnapshotPtr snapshot) { enqueuePointCloud(std::move(snapshot)); },
          Qt::DirectConnection);
  connect(worker_, &RuntimeWorker::segmentationSnapshotReady, this,
          &ApplicationController::segmentationSnapshotReady);
  connect(worker_, &RuntimeWorker::mcuUploadProgress, this,
          &ApplicationController::mcuUploadProgressChanged);
  connect(worker_, &RuntimeWorker::logMessage, this, &ApplicationController::logMessage);
  connect(worker_, &RuntimeWorker::commandFailed, this, &ApplicationController::commandFailed);
  connect(worker_, &RuntimeWorker::commandCompleted, this, &ApplicationController::commandCompleted);
  runtime_thread_.setObjectName("FMCW runtime");
  runtime_thread_.start();
}

void ApplicationController::schedulePendingUiDispatchLocked() {
  if (ui_dispatch_scheduled_) {
    return;
  }
  ui_dispatch_scheduled_ = true;
  QMetaObject::invokeMethod(this, [this] { drainPendingUiUpdates(); }, Qt::QueuedConnection);
}

void ApplicationController::enqueueStatus(RuntimeStatus status) {
  std::lock_guard lock(pending_ui_mutex_);
  pending_status_ = std::move(status);
  schedulePendingUiDispatchLocked();
}

void ApplicationController::enqueueWaveform(WaveformSnapshotPtr snapshot) {
  std::lock_guard lock(pending_ui_mutex_);
  ++ui_dispatch_metrics_.waveform_published;
  if (pending_waveform_ != nullptr) {
    ++ui_dispatch_metrics_.waveform_coalesced;
  }
  pending_waveform_ = std::move(snapshot);
  schedulePendingUiDispatchLocked();
}

void ApplicationController::enqueueFft(FftSnapshotPtr snapshot) {
  std::lock_guard lock(pending_ui_mutex_);
  ++ui_dispatch_metrics_.fft_published;
  if (pending_fft_ != nullptr) {
    ++ui_dispatch_metrics_.fft_coalesced;
  }
  pending_fft_ = std::move(snapshot);
  schedulePendingUiDispatchLocked();
}

void ApplicationController::enqueueScanLine(ScanLineSnapshotPtr snapshot) {
  std::lock_guard lock(pending_ui_mutex_);
  pending_scan_line_ = std::move(snapshot);
  schedulePendingUiDispatchLocked();
}

void ApplicationController::enqueueBScan(BScanSnapshotPtr snapshot) {
  std::lock_guard lock(pending_ui_mutex_);
  pending_bscan_ = std::move(snapshot);
  schedulePendingUiDispatchLocked();
}

void ApplicationController::enqueuePointCloud(PointCloudSnapshotPtr snapshot) {
  std::lock_guard lock(pending_ui_mutex_);
  pending_point_cloud_ = std::move(snapshot);
  schedulePendingUiDispatchLocked();
}

void ApplicationController::drainPendingUiUpdates() {
  std::optional<RuntimeStatus> status;
  WaveformSnapshotPtr waveform;
  FftSnapshotPtr fft;
  ScanLineSnapshotPtr scan_line;
  BScanSnapshotPtr bscan;
  PointCloudSnapshotPtr point_cloud;
  {
    std::lock_guard lock(pending_ui_mutex_);
    status.swap(pending_status_);
    waveform.swap(pending_waveform_);
    fft.swap(pending_fft_);
    scan_line.swap(pending_scan_line_);
    bscan.swap(pending_bscan_);
    point_cloud.swap(pending_point_cloud_);
    ui_dispatch_scheduled_ = false;
  }

  if (status.has_value()) {
    emit statusChanged(std::move(*status));
  }
  if (waveform != nullptr) {
    emit waveformReady(std::move(waveform));
  }
  if (fft != nullptr) {
    emit fftReady(std::move(fft));
  }
  if (scan_line != nullptr) {
    emit scanLineReady(std::move(scan_line));
  }
  if (bscan != nullptr) {
    emit bscanReady(std::move(bscan));
  }
  if (point_cloud != nullptr) {
    emit pointCloudReady(std::move(point_cloud));
  }
}

UiDispatchMetrics ApplicationController::takeUiDispatchMetrics() {
  std::lock_guard lock(pending_ui_mutex_);
  UiDispatchMetrics metrics;
  std::swap(metrics, ui_dispatch_metrics_);
  return metrics;
}

ApplicationController::~ApplicationController() {
  ++*cancellation_epoch_;
  if (worker_ != nullptr && runtime_thread_.isRunning()) {
    QMetaObject::invokeMethod(worker_, &RuntimeWorker::shutdown, Qt::BlockingQueuedConnection);
  }
  runtime_thread_.quit();
  runtime_thread_.wait();
}

void ApplicationController::applyConfig(const SystemConfig& config) {
  QMetaObject::invokeMethod(worker_, [worker = worker_, config] { worker->configure(config); }, Qt::QueuedConnection);
}

void ApplicationController::connectSystem(const SystemConfig& config) {
  QMetaObject::invokeMethod(worker_, [worker = worker_, config] { worker->connectRuntime(config); },
                            Qt::QueuedConnection);
}

void ApplicationController::disconnectSystem() {
  ++*cancellation_epoch_;
  QMetaObject::invokeMethod(worker_, &RuntimeWorker::disconnectRuntime, Qt::QueuedConnection);
}

void ApplicationController::startSystem() {
  if (upload_active_->load()) {
    emit commandFailed("Start", "Wait for waveform upload to finish or cancel it with Stop");
    return;
  }
  const auto epoch = cancellation_epoch_->load();
  QMetaObject::invokeMethod(worker_, [worker = worker_, epoch] { worker->startRuntime(epoch); }, Qt::QueuedConnection);
}

void ApplicationController::stopSystem() {
  ++*cancellation_epoch_;
  const auto requested_at = std::chrono::steady_clock::now();
  emit stopRequested();
  QMetaObject::invokeMethod(worker_, [worker = worker_, requested_at] {
    worker->logMessage("INFO", "Stop", QString("Stop request waited %1 ms for the runtime worker")
        .arg(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - requested_at).count()));
    worker->stopRuntimeCommand();
  }, Qt::QueuedConnection);
}

void ApplicationController::emergencyStop() {
  ++*cancellation_epoch_;
  emit stopRequested();
  QMetaObject::invokeMethod(worker_, &RuntimeWorker::emergencyStopRuntime, Qt::QueuedConnection);
}

void ApplicationController::updateProcessing(const ProcessingConfig& config) {
  QMetaObject::invokeMethod(worker_, [worker = worker_, config] { worker->updateProcessingRuntime(config); },
                            Qt::QueuedConnection);
}

void ApplicationController::setSelectedAScan(std::uint32_t record_index) {
  QMetaObject::invokeMethod(worker_, [worker = worker_, record_index] {
    worker->setSelectedAScanRuntime(record_index);
  }, Qt::QueuedConnection);
}

void ApplicationController::setLivePlotIndex(int plot_index) {
  QMetaObject::invokeMethod(worker_, [worker = worker_, plot_index] {
    worker->setLivePlotIndexRuntime(plot_index);
  }, Qt::QueuedConnection);
}

void ApplicationController::setEdfaOutput(bool enabled) {
  QMetaObject::invokeMethod(worker_, [worker = worker_, enabled] { worker->setEdfaOutputRuntime(enabled); },
                            Qt::QueuedConnection);
}

void ApplicationController::uploadMcuWaveform() {
  if (upload_active_->exchange(true)) {
    emit commandFailed("MCU waveform", "Waveform upload is already active");
    return;
  }
  const auto epoch = cancellation_epoch_->load();
  QMetaObject::invokeMethod(worker_, [worker = worker_, epoch, active = upload_active_] {
    struct Reset { std::shared_ptr<std::atomic_bool> active; ~Reset() { active->store(false); } } reset{active};
    worker->uploadMcuWaveformRuntime(epoch);
  }, Qt::QueuedConnection);
}

void ApplicationController::captureSegmentationSnapshot() {
  QMetaObject::invokeMethod(worker_, &RuntimeWorker::captureSegmentationSnapshotRuntime, Qt::QueuedConnection);
}

void ApplicationController::clearScannerFault() {
  QMetaObject::invokeMethod(worker_, &RuntimeWorker::clearScannerFaultRuntime, Qt::QueuedConnection);
}

void ApplicationController::setScannerTriggerDelay(std::uint32_t delay_us) {
  QMetaObject::invokeMethod(worker_, [worker = worker_, delay_us] {
    worker->setScannerTriggerDelayRuntime(delay_us);
  }, Qt::QueuedConnection);
}

void ApplicationController::setScannerYAmplitude(std::uint32_t amplitude_pm) {
  QMetaObject::invokeMethod(worker_, [worker = worker_, amplitude_pm] {
    worker->setScannerYAmplitudeRuntime(amplitude_pm);
  }, Qt::QueuedConnection);
}

void ApplicationController::setDisplayUpdateRates(double plot_hz, double cloud_hz) {
  QMetaObject::invokeMethod(worker_, [worker = worker_, plot_hz, cloud_hz] {
    worker->setDisplayUpdateRatesRuntime(plot_hz, cloud_hz);
  }, Qt::QueuedConnection);
}

}  // namespace fmcw

#include "application_controller.moc"
