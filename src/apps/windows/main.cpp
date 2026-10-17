// MainWindow 클래스와 테마 함수의 선언을 가져온다. 구현은 src/ui/main_window.cpp에 있다.
#include "ui/main_window.h"
#include "application/startup_coordinator.h"

// 아래 Q로 시작하는 클래스들은 프로젝트 코드가 아니라 Qt 라이브러리에서 제공한다.
#include <QApplication>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QPixmap>
#include <QTimer>

// Windows 앱의 시작점: 화면을 준비하고 실행 옵션에 따른 작업을 예약한다.
// argc는 실행 인자의 개수, argv는 실행 파일 경로와 --demo-run 같은 인자 문자열 목록이다.
int main(int argc, char* argv[]) {
  // Qt 앱을 만들기 전에 스타일의 글꼴·색상 설정이 자식 위젯에도 전파되도록 설정한다.
  QCoreApplication::setAttribute(Qt::AA_UseStyleSheetPropagationInWidgetStyles, true);
  // QApplication은 Qt의 GUI 앱 관리 클래스다. app이 입력 처리와 이벤트 루프를 관리한다.
  QApplication app(argc, argv);

  // fmcw는 프로젝트의 이름 공간(namespace)이며, applyDarkApplicationTheme는 일반 함수다.
  // 선언: src/ui/main_window.h / 구현: src/ui/main_window.cpp
  // app에 Fusion 스타일, darkPalette() 색상표, darkStyleSheet() 스타일시트를 적용한다.
  fmcw::applyDarkApplicationTheme(app);

  const auto arguments = app.arguments();
  // StartupCoordinator(application/startup_coordinator.cpp)가 KOPTI 로딩창을 먼저
  // 띄운다. SDK 조회와 최초 FFT 설정을 마친 뒤 MainWindow를 표시하고 ready 콜백을 호출한다.
  fmcw::StartupCoordinator startup(QStringLiteral(FMCW_PLATFORM_NAME));
  startup.onReady([&](fmcw::MainWindow* ready_window) {
    auto& window = *ready_window;

    // 창이 열린 뒤 현재 설정으로 계측을 시작한다. 입력 장치도 현재 설정을 따른다.
    // QTimer::singleShot은 지정한 시간(ms) 뒤 함수를 한 번 호출하는 Qt 기능이다.
    // MainWindow::startDemo()는 설정을 확인하고 ApplicationController::startSystem()을 호출한다.
    // Controller의 구현은 src/application/application_controller.cpp에서 찾을 수 있다.
    if (arguments.contains(QStringLiteral("--demo-run"))) {
      QTimer::singleShot(200, &window, &fmcw::MainWindow::startDemo);
    }
    if (arguments.contains(QStringLiteral("--capture-segmentation"))) {
      // MainWindow::captureSegmentation()도 src/ui/main_window.cpp에 구현되어 있다.
      // Controller에 최신 파형 고정을 요청하여 Chirp의 Up/Down 구간을 확인하게 한다.
      QTimer::singleShot(1600, &window, &fmcw::MainWindow::captureSegmentation);
    }
    // 캡처 경로와 처음 열 페이지·탭을 읽는다. 인덱스 -1은 미지정을 뜻한다.
    QString screenshot_path;
    int page_index = -1;
    int live_tab_index = -1;
    for (const auto& argument : arguments) {
      if (argument.startsWith(QStringLiteral("--screenshot="))) {
        screenshot_path = argument.mid(QStringLiteral("--screenshot=").size());
      } else if (argument.startsWith(QStringLiteral("--point-cloud="))) {
        // PCD 파일 재생은 별도 제품 기능이므로 기본 앱에서는 오류로 종료한다.
        qWarning("Point-cloud file playback belongs to the FMCW_LiDAR_PCDReplay workspace.");
        app.exit(2);
        return;
      } else if (argument.startsWith(QStringLiteral("--page="))) {
        page_index = argument.mid(QStringLiteral("--page=").size()).toInt();
      } else if (argument.startsWith(QStringLiteral("--live-tab="))) {
        live_tab_index = argument.mid(QStringLiteral("--live-tab=").size()).toInt();
      }
    }
    // 자동 실행이 화면을 전환한 뒤, 옵션으로 지정한 페이지와 탭을 연다.
    // 아래 MainWindow 멤버들은 src/ui/main_window.cpp에 구현되어 있다.
    // showPage()는 왼쪽 메뉴의 페이지를, showLiveTab()은 Live View 내부의 탭을 선택한다.
    // 람다 [&window, ...]는 window를 참조하고 인덱스 값을 복사하여 타이머 호출 때 사용한다.
    if (page_index >= 0) {
      QTimer::singleShot(arguments.contains(QStringLiteral("--demo-run")) ? 400 : 0, &window,
                         [&window, page_index] { window.showPage(page_index); });
    }
    if (live_tab_index >= 0) {
      QTimer::singleShot(arguments.contains(QStringLiteral("--demo-run")) ? 400 : 0, &window,
                         [&window, live_tab_index] { window.showLiveTab(live_tab_index); });
    }
    // 화면 갱신을 기다린 후 PNG로 저장하고 종료한다. 종료 코드 0은 성공, 2는 실패다.
    if (!screenshot_path.isEmpty()) {
      QTimer::singleShot(arguments.contains(QStringLiteral("--demo-run")) ? 5200 : 1000, &window,
                         [&app, &window, screenshot_path, live_tab_index] {
                           // QDir/QFileInfo는 Qt의 폴더·경로 도구다. 먼저 저장할 폴더를 준비한다.
                           QDir().mkpath(QFileInfo(screenshot_path).absolutePath());
                           window.repaint();
                           QApplication::processEvents(QEventLoop::AllEvents, 100);
                           if (live_tab_index == 5) {
                             // MainWindow::savePointCloudFramebuffer()는 src/ui/main_window.cpp에 있다.
                             // 3D 위젯의 OpenGL 화면 버퍼를 직접 가져와 PNG로 저장한다.
                             app.exit(window.savePointCloudFramebuffer(screenshot_path) ? 0 : 2);
                             return;
                           }
                           // QPixmap은 Qt의 화면 이미지 클래스다. 일반 페이지는 창 전체를 그려 저장한다.
                           QPixmap capture(window.size());
                           capture.fill(Qt::transparent);
                           window.render(&capture);
                           app.exit(capture.save(screenshot_path, "PNG") ? 0 : 2);
                         });
    } else if (arguments.contains(QStringLiteral("--smoke-test"))) {
      // 시작 여부만 빠르게 확인하는 테스트에서는 잠시 후 자동 종료한다.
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
  // app.exec()는 Qt 이벤트 루프를 실행한다. 위에서 예약한 타이머들도 이때 동작한다.
  // 사용자 입력·화면 갱신을 처리하다 종료 요청을 받으면 종료 코드를 main()의 반환값으로 전달한다.
  return app.exec();
}
