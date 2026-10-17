#include "application/startup_coordinator.h"
#include "ui/main_window.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QLabel>
#include <QTimer>
#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  app.setQuitOnLastWindowClosed(false);
  fmcw::applyDarkApplicationTheme(app);
  std::atomic_bool initialized{false};
  fmcw::StartupCoordinator startup("Windows", [&] {
    std::this_thread::sleep_for(std::chrono::milliseconds(450));
    initialized = true;
    return QString("Injected startup initializer completed");
  });
  fmcw::MainWindow* ready_window = nullptr;
  unsigned beats = 0;
  bool visible_during_initialization = false;
  QTimer heartbeat;
  heartbeat.setInterval(10);
  QObject::connect(&heartbeat, &QTimer::timeout, &app, [&] {
    ++beats;
    if (!initialized) visible_during_initialization |= startup.splashWidget()->isVisible();
  });
  startup.onReady([&](fmcw::MainWindow* window) { ready_window = window; });
  startup.start();
  heartbeat.start();
  QElapsedTimer wait;
  wait.start();
  while (!ready_window && wait.elapsed() < 5000) {
    QApplication::processEvents();
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  auto* logo = startup.splashWidget()->findChild<QLabel*>("startupLogo");
  if (!ready_window || !initialized || !visible_during_initialization || beats < 10 ||
      startup.splashWidget()->isVisible() || !ready_window->isVisible() ||
      !logo || logo->pixmap().isNull()) {
    std::cerr << "Startup must display the embedded KOPTI logo, keep the event loop responsive, "
                 "and wait for SDK initialization and initial setup before showing MainWindow\n";
    return 1;
  }
  std::cout << "Startup splash heartbeat=" << beats << "; initialized workspace ready\n";
  return 0;
}
