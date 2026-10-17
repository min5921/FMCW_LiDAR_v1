#include "ui/main_window.h"
#include "application/startup_coordinator.h"

#include <QApplication>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QPixmap>
#include <QTimer>

int main(int argc, char* argv[]) {
  QCoreApplication::setAttribute(Qt::AA_UseStyleSheetPropagationInWidgetStyles, true);
  QApplication app(argc, argv);
  fmcw::applyDarkApplicationTheme(app);
  const auto arguments = app.arguments();
  fmcw::StartupCoordinator startup(QStringLiteral(FMCW_PLATFORM_NAME));
  startup.onReady([&](fmcw::MainWindow* ready_window) {
    auto& window = *ready_window;

    if (arguments.contains(QStringLiteral("--demo-run"))) {
      QTimer::singleShot(200, &window, &fmcw::MainWindow::startDemo);
    }
    if (arguments.contains(QStringLiteral("--capture-segmentation"))) {
      QTimer::singleShot(1600, &window, &fmcw::MainWindow::captureSegmentation);
    }
    QString screenshot_path;
    int page_index = -1;
    int live_tab_index = -1;
    for (const auto& argument : arguments) {
      if (argument.startsWith(QStringLiteral("--screenshot="))) {
        screenshot_path = argument.mid(QStringLiteral("--screenshot=").size());
      } else if (argument.startsWith(QStringLiteral("--point-cloud="))) {
        qWarning("Point-cloud file playback belongs to the FMCW_LiDAR_PCDReplay workspace.");
        app.exit(2);
        return;
      } else if (argument.startsWith(QStringLiteral("--page="))) {
        page_index = argument.mid(QStringLiteral("--page=").size()).toInt();
      } else if (argument.startsWith(QStringLiteral("--live-tab="))) {
        live_tab_index = argument.mid(QStringLiteral("--live-tab=").size()).toInt();
      }
    }
    if (page_index >= 0) {
      QTimer::singleShot(arguments.contains(QStringLiteral("--demo-run")) ? 400 : 0, &window,
                         [&window, page_index] { window.showPage(page_index); });
    }
    if (live_tab_index >= 0) {
      QTimer::singleShot(arguments.contains(QStringLiteral("--demo-run")) ? 400 : 0, &window,
                         [&window, live_tab_index] { window.showLiveTab(live_tab_index); });
    }
    if (!screenshot_path.isEmpty()) {
      QTimer::singleShot(arguments.contains(QStringLiteral("--demo-run")) ? 5200 : 1000, &window,
                         [&app, &window, screenshot_path, live_tab_index] {
                           QDir().mkpath(QFileInfo(screenshot_path).absolutePath());
                           window.repaint();
                           QApplication::processEvents(QEventLoop::AllEvents, 100);
                           if (live_tab_index == 5) {
                             app.exit(window.savePointCloudFramebuffer(screenshot_path) ? 0 : 2);
                             return;
                           }
                           QPixmap capture(window.size());
                           capture.fill(Qt::transparent);
                           window.render(&capture);
                           app.exit(capture.save(screenshot_path, "PNG") ? 0 : 2);
                         });
    } else if (arguments.contains(QStringLiteral("--smoke-test"))) {
      QTimer::singleShot(100, &app, &QApplication::quit);
    }
  });
  startup.start();
  for (const auto& argument : arguments) {
    if (!argument.startsWith(QStringLiteral("--startup-screenshot="))) continue;
    const auto path = argument.mid(QStringLiteral("--startup-screenshot=").size());
    QTimer::singleShot(250, &app, [&, path] {
      QDir().mkpath(QFileInfo(path).absolutePath());
      if (!startup.splashWidget()->grab().save(path, "PNG")) app.exit(2);
    });
  }
  return app.exec();
}
