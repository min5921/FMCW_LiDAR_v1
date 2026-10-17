#include "application/startup_coordinator.h"

#include "drivers/alazar/alazar_digitizer.h"
#include "ui/main_window.h"

#include <QElapsedTimer>
#include <QFrame>
#include <QGuiApplication>
#include <QLabel>
#include <QPixmap>
#include <QPaintEvent>
#include <QProgressBar>
#include <QScreen>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>

#include <exception>
#include <utility>

// Static library의 로고 resource가 실행 파일에 포함되도록 명시적으로 연결한다.
static void initializeBrandingResources() { Q_INIT_RESOURCE(branding); }

namespace fmcw {
namespace {
class StartupSplash final : public QWidget {
 public:
  StartupSplash() : QWidget(nullptr, Qt::SplashScreen | Qt::FramelessWindowHint) {
    initializeBrandingResources();
    setObjectName("startupSplash");
    setWindowTitle("FMCW LiDAR — Loading");
    setFixedSize(600, 350);
    setStyleSheet(
        "#startupSplash { background:#101c24; border:1px solid #314650; }"
        "#startupLogoCard { background:white; border-radius:8px; }"
        "#startupTitle { color:#edf6fa; font-size:25px; font-weight:600; }"
        "#startupStep { color:#52d2c2; font-size:10px; letter-spacing:1px; }"
        "#startupMessage { color:#d9e9ef; font-size:13px; }"
        "#startupElapsed { color:#8fa6b0; font-size:10px; }"
        "#startupProgress { background:#253942; border:0; border-radius:3px; }"
        "#startupProgress::chunk { background:#40cbb6; border-radius:3px; }");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(38, 28, 38, 24);
    layout->setSpacing(12);
    auto* card = new QFrame(this);
    card->setObjectName("startupLogoCard");
    auto* card_layout = new QVBoxLayout(card);
    card_layout->setContentsMargins(20, 23, 20, 23);
    auto* logo = new QLabel(card);
    logo->setObjectName("startupLogo");
    const QPixmap original(":/branding/kopti_logo.png");
    logo->setPixmap(original.scaledToWidth(360, Qt::SmoothTransformation));
    logo->setAlignment(Qt::AlignCenter);
    logo->setAccessibleName("KOPTI 한국광기술원");
    card_layout->addWidget(logo);
    layout->addWidget(card);
    auto* title = new QLabel("FMCW LiDAR", this);
    title->setObjectName("startupTitle");
    layout->addWidget(title);
    step_ = new QLabel(this);
    step_->setObjectName("startupStep");
    message_ = new QLabel(this);
    message_->setObjectName("startupMessage");
    layout->addWidget(step_);
    layout->addWidget(message_);
    auto* progress = new QProgressBar(this);
    progress->setObjectName("startupProgress");
    progress->setRange(0, 0);
    progress->setTextVisible(false);
    progress->setFixedHeight(6);
    layout->addWidget(progress);
    elapsed_ = new QLabel(this);
    elapsed_->setObjectName("startupElapsed");
    layout->addWidget(elapsed_);
    elapsed_timer_.start();
    auto* timer = new QTimer(this);
    timer->setInterval(100);
    connect(timer, &QTimer::timeout, this, [this] {
      elapsed_->setText(QString("Preparing your workspace  ·  %1 s")
                            .arg(elapsed_timer_.elapsed() / 1000.0, 0, 'f', 1));
    });
    timer->start();
    setStage(1, "Initializing device libraries...");
    if (auto* screen = QGuiApplication::primaryScreen())
      move(screen->availableGeometry().center() - rect().center());
  }

  void setStage(int step, const QString& message) {
    step_->setText(QString("%1 / 3   STARTING UP").arg(step));
    message_->setText(message);
  }
  std::function<void()> first_frame_ready;

 protected:
  void paintEvent(QPaintEvent* event) override {
    QWidget::paintEvent(event);
    if (first_frame_painted_) return;
    first_frame_painted_ = true;
    // Finish the first logo/font paint before ATSApi takes the Windows loader lock.
    QTimer::singleShot(0, this, [this] { if (first_frame_ready) first_frame_ready(); });
  }

 private:
  bool first_frame_painted_ = false;
  QLabel* step_ = nullptr;
  QLabel* message_ = nullptr;
  QLabel* elapsed_ = nullptr;
  QElapsedTimer elapsed_timer_;
};

QString initializeDeviceLibraries() {
  // 보드 조회만 수행한다. MCU/EDFA 연결이나 스캐너·광출력 시작은 하지 않는다.
  if (!AlazarDigitizer::sdkAvailable()) return "Alazar SDK is not enabled in this build";
  return QString::fromStdString(AlazarDigitizer::detectConnectedBoard().detail);
}
}  // namespace

StartupCoordinator::StartupCoordinator(QString platform, QObject* parent)
    : StartupCoordinator(std::move(platform), initializeDeviceLibraries, parent) {}

StartupCoordinator::StartupCoordinator(QString platform, DeviceInitializer initialize_devices, QObject* parent)
    : QObject(parent), platform_(std::move(platform)),
      initialize_devices_(std::move(initialize_devices)), splash_(std::make_unique<StartupSplash>()) {}

StartupCoordinator::~StartupCoordinator() {
  // SDK 조회 도중 종료되어도 작업 스레드가 소멸한 UI를 참조하지 않도록 기다린다.
  if (initializer_thread_ != nullptr) {
    initializer_thread_->wait();
    delete initializer_thread_;
  }
}

QWidget* StartupCoordinator::splashWidget() const { return splash_.get(); }
void StartupCoordinator::onReady(ReadyCallback callback) { ready_callback_ = std::move(callback); }

void StartupCoordinator::start() {
  if (started_) return;
  started_ = true;
  static_cast<StartupSplash*>(splash_.get())->first_frame_ready = [this] {
    const auto result = std::make_shared<QString>();
    const auto initialize = initialize_devices_;
    initializer_thread_ = QThread::create([result, initialize] {
      try { *result = initialize ? initialize() : QString{}; }
      catch (const std::exception& error) { *result = QString("Device initialization: %1").arg(error.what()); }
    });
    connect(initializer_thread_, &QThread::finished, this, [this, result] {
      initializer_thread_->wait();
      delete initializer_thread_;
      initializer_thread_ = nullptr;
      prepareWindow(*result);
    });
    initializer_thread_->start();
  };
  splash_->show();
  // Complete font/image rendering even in hidden smoke tests before the SDK loader runs.
  static_cast<void>(splash_->grab());
}

void StartupCoordinator::prepareWindow(const QString& device_detail) {
  auto* splash = static_cast<StartupSplash*>(splash_.get());
  splash->setStage(2, "Preparing the interface...");
  // 위젯은 GUI thread에서 만든다. SDK의 긴 초기화는 이미 별도 thread에서 끝났다.
  QTimer::singleShot(0, this, [this, device_detail] {
    window_ = std::make_unique<MainWindow>(platform_);
    auto* controller = window_->findChild<ApplicationController*>();
    static_cast<StartupSplash*>(splash_.get())->setStage(3, "Preparing FFT and acquisition buffers...");
    connect(controller, &ApplicationController::commandCompleted, this,
            [this, device_detail](const QString& command, const QString&) {
              if (command == "Apply configuration") finish(device_detail);
            });
    connect(controller, &ApplicationController::commandFailed, this,
            [this, device_detail](const QString& command, const QString&) {
              // 설정 오류는 메인 화면에서 고칠 수 있도록 표시하고 로딩을 끝낸다.
              if (command == "Apply configuration") finish(device_detail);
            });
  });
}

void StartupCoordinator::finish(const QString& device_detail) {
  if (finished_) return;
  finished_ = true;
  auto* controller = window_->findChild<ApplicationController*>();
  controller->logMessage("INFO", "Startup", device_detail);
  window_->show();
  splash_->hide();
  if (ready_callback_) ready_callback_(window_.get());
}
}  // namespace fmcw
