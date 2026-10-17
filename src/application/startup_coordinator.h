#pragma once

#include <QObject>
#include <QString>
#include <functional>
#include <memory>

class QThread;
class QWidget;

namespace fmcw {
class MainWindow;

// 로고를 먼저 표시하고 SDK 초기화와 최초 FFT 설정이 끝나면 메인 창을 연다.
class StartupCoordinator final : public QObject {
 public:
  using DeviceInitializer = std::function<QString()>;
  using ReadyCallback = std::function<void(MainWindow*)>;
  explicit StartupCoordinator(QString platform, QObject* parent = nullptr);
  StartupCoordinator(QString platform, DeviceInitializer initialize_devices, QObject* parent = nullptr);
  ~StartupCoordinator() override;
  void start();
  QWidget* splashWidget() const;
  void onReady(ReadyCallback callback);

 private:
  void prepareWindow(const QString& device_detail);
  void finish(const QString& device_detail);
  QString platform_;
  DeviceInitializer initialize_devices_;
  ReadyCallback ready_callback_;
  std::unique_ptr<QWidget> splash_;
  std::unique_ptr<MainWindow> window_;
  QThread* initializer_thread_ = nullptr;
  bool started_ = false;
  bool finished_ = false;
};
}  // namespace fmcw
