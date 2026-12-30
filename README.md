# FMCW LiDAR · PCDReplay

**저장된 점군을 한 장씩 확인하거나 여러 프레임을 연속 재생하는 버전입니다.** 실시간 계측과 RAW 재생도 지원합니다. PCD 파일을 볼 때는 계측 장비나 모델 가중치가 필요 없습니다.

## 처음 오셨나요?

| 하고 싶은 일 | 여기서 시작하세요 |
|---|---|
| 패키지가 있는 PC에서 실행하기 | [RUN.cmd](RUN.cmd) 더블클릭 · [배포 폴더 구성](docs/package_layout.md) |
| 저장된 점군 열기 | [파일 형식과 재생 순서](#점군-파일-재생하기) |
| RAW 데이터로 FFT 다시 계산하기 | [RAW 재생 설정](src/apps/common/replay_setup_loader.cpp) · [데이터 형식](docs/data_contract.md) |
| 소스에서 빌드하기 | [FMCW_PCDReplay.code-workspace](FMCW_PCDReplay.code-workspace) · [Windows 빌드](#windows-빌드) · [Jetson 안내](deploy/jetson/README_KO.md) |
| 설정과 장비 문서 찾기 | [문서 목록](docs/README.md) · [장비 연결](docs/device_protocols.md) |

## 브랜치 구성

| 브랜치 | 역할 | 작업 폴더 | Windows 프리셋 |
|---|---|---|---|
| [`main`](https://github.com/min5921/FMCW_LiDAR_v1/tree/main) | Basic 빌드·배포, 계측·FFT·3D 표시·저장·RAW 재생 | `FMCW_LiDAR` | `windows-base` |
| [`develop`](https://github.com/min5921/FMCW_LiDAR_v1/tree/develop) | Basic의 다음 변경 통합·검증 | `FMCW_LiDAR` | `windows-base` |
| [`centerpoint`](https://github.com/min5921/FMCW_LiDAR_v1/tree/centerpoint) | 계측·점군 파일 입력과 CenterPoint 객체 탐지 | `FMCW_LiDAR_CenterPoint` | `windows-centerpoint` |
| [`pcd-replay`](https://github.com/min5921/FMCW_LiDAR_v1/tree/pcd-replay) | **현재 브랜치** · 계측·점군 파일 재생, 객체 탐지 제외 | `FMCW_LiDAR_PCDReplay` | `windows-pcd` |

Basic의 `develop`은 다음 변경을 시험하는 브랜치이고 `main`은 검증 후 배포하는 기준입니다. **PCDReplay 변경은 `pcd-replay`에서 진행합니다.** 공통 수정은 필요한 커밋만 공유하고 각 제품에서 테스트합니다.

<details>
<summary>이 브랜치의 분기점과 이전 이름</summary>

v2 공통 수정 `803da89` 이후 점군 재생을 분리한 `f4a0938`에서 Basic과 PCDReplay가 갈라졌습니다. 이전 이름은 [`codex/pcd-replay`](https://github.com/min5921/FMCW_LiDAR_v1/tree/codex/pcd-replay)입니다. [`archive/pcd-replay-only`](https://github.com/min5921/FMCW_LiDAR_v1/tree/archive/pcd-replay-only)에서 점군 재생 분리 및 3D 카메라 수정 이력을 확인할 수 있습니다.

[전체 분기 그림과 보관 브랜치](https://github.com/min5921/FMCW_LiDAR_v1/blob/main/README.md#브랜치-구성) · [제품별 작업 폴더 설정](docs/workspaces_ko.md)

</details>

## 점군 파일 재생하기

1. 계측을 정지하고 MCU 파형 업로드가 끝났는지 확인합니다.
2. **Live View → 3D Point Cloud**에서 폴더 아이콘(**Open point-cloud replay file**)을 눌러 파일을 엽니다. 첫 프레임이 표시됩니다. 계측용 **START**는 누르지 않아도 됩니다.
3. 여러 프레임이 들어 있으면 재생·일시정지, 한 프레임 이동, 처음으로 돌아가기, Loop를 사용할 수 있습니다. 재생 속도는 기본 10 FPS이며 0.5~60 FPS로 조절합니다.

| 데이터 | 형식 | 동작 |
|---|---|---|
| 한 장의 점군 | `.pcd`(ASCII 또는 binary), `.xyz`, `.xyzi`, `.csv`, `.txt` | 한 프레임만 표시합니다. 재생 버튼이 비활성화되는 것이 정상입니다. |
| 연속 점군 | FMCWPCD1 또는 WaymoPCD2 형식의 `.pointcloud.bin` | 여러 프레임을 순서대로 재생합니다. |
| 원시 계측 신호 | `*.raw.0000.bin` | Digitizer의 **Raw Replay**에서 첫 파일을 열고 FFT부터 다시 처리합니다. |

`binary_compressed` PCD는 지원하지 않습니다. ASCII 또는 binary로 저장한 파일을 사용하세요.

Windows에서는 파일 경로를 직접 전달할 수도 있습니다. [RUN.cmd](RUN.cmd)가 실행 폴더를 변경하므로 파일의 절대 경로를 사용하세요.

```powershell
.\RUN.cmd "--point-cloud=D:\data\scan.pcd"
```

## 실행하기

### Windows

루트의 [RUN.cmd](RUN.cmd)는 `build/package/Windows-PCDReplay/FMCW_LiDAR.exe`를 실행합니다. 다른 PC로 옮길 때는 DLL, Qt 플러그인, 설정을 포함한 **`Windows-PCDReplay` 폴더 전체**를 복사하세요. Git에서 소스만 받았다면 먼저 아래 절차로 빌드하고 패키징합니다.

### Jetson

[jetson.env](deploy/jetson/jetson.env)에서 장비와 SDK 경로를 확인합니다. Jetson은 기본적으로 Alazar를 사용합니다. 보드 없이 파일만 시험하려면 `FMCW_JETSON_WITH_ALAZAR=OFF`로 설정합니다. `FMCW_JETSON_WITH_CENTERPOINT=OFF`를 유지합니다. Jetson 빌드에는 CUDA가 필요합니다. [Jetson 안내](deploy/jetson/README_KO.md)에 따라 ARM64 장치의 저장소 루트에서 실행합니다.

```bash
bash deploy/jetson/build.sh
bash build/package/FMCW_LiDAR_Jetson/run.sh
```

## Windows 빌드

새 PC에서 이 제품만 받을 때는 아래 두 명령을 사용하세요. 기존 작업 폴더가 있으면 `git status --short --branch`로 `pcd-replay`인지 확인합니다.

```powershell
git clone --branch pcd-replay https://github.com/min5921/FMCW_LiDAR_v1.git FMCW_LiDAR_PCDReplay
Set-Location FMCW_LiDAR_PCDReplay
```

VS 2022 x64 Developer PowerShell에서 CMake, Qt 6 MSVC x64, FFTW를 준비하고 `QT_ROOT`와 `FFTW_ROOT` 환경 변수에 각각 설치 경로를 지정합니다. 기본 프리셋은 CPU FFTW를 사용하며 CUDA와 객체 탐지를 끕니다. CUDA FFT가 필요하면 구성 명령에 `-DFMCW_WITH_CUDA=ON -DFMCW_REQUIRE_CUDA=ON`을 추가합니다.

**[`windows-pcd`](CMakePresets.json)의 Alazar 어댑터는 기본 OFF입니다.** 실측 시 ATS-SDK를 설치하고 아래 `cmake --preset` 명령에 `-DFMCW_WITH_ALAZAR=ON -DFMCW_REQUIRE_ALAZAR=ON "-DALAZAR_SDK_ROOT=$env:ALAZAR_SDK_ROOT"`를 추가합니다. `ALAZAR_SDK_ROOT` 환경 변수에는 SDK 설치 경로를 지정합니다.

```powershell
$env:PATH = "$env:QT_ROOT\bin;$env:FFTW_ROOT\bin;$env:PATH"
cmake --preset windows-pcd `
  "-DCMAKE_PREFIX_PATH=$env:QT_ROOT" "-DFFTW_ROOT=$env:FFTW_ROOT"
cmake --build --preset windows-pcd
ctest --preset windows-pcd --output-on-failure
.\deploy\windows\package.ps1
```

각 단계가 성공한 후 다음 명령을 실행합니다. 빌드 폴더는 `build/preset-windows-pcd/`입니다. 기존 패키지를 보존하려면 [패키징 스크립트](deploy/windows/package.ps1)를 실행할 때 `-OutputDirectory`로 새 폴더를 지정하세요. `RUN.cmd`는 기본 배포 폴더를 엽니다.

## 폴더 찾기

점군 파일은 **파일 열기 → 프레임 읽기 → 3D 표시** 순서로 재생합니다. 저장된 좌표를 읽기 때문에 RAW 신호에 적용하는 FFT 단계를 거치지 않습니다.

| 확인할 동작 | 시작할 파일 |
|---|---|
| UI와 3D 표시 | [main_window.cpp](src/apps/common/main_window.cpp) · [point_cloud_widget.cpp](src/apps/common/point_cloud_widget.cpp) |
| 파일 읽기와 프레임 이동 | [async_point_cloud_replay.cpp](src/storage/async_point_cloud_replay.cpp) · [point_cloud_replay.cpp](src/storage/point_cloud_replay.cpp) |
| 시점과 카메라 조작 | [point_cloud_camera.h](src/apps/common/point_cloud_camera.h) |
| 파일 및 화면 테스트 | [point_cloud_replay_test.cpp](tests/point_cloud_replay_test.cpp) · [point_cloud_ui_test.cpp](tests/point_cloud_ui_test.cpp) |
| 계측과 FFT | [acquisition_session.cpp](src/core/acquisition_session.cpp) · [processing_service.cpp](src/processing/processing_service.cpp) |
| 설정·저장·통신 | [config/](config/) · [src/storage/](src/storage/) · [src/network/](src/network/) |
| MCU·ROS | [기존 H750 파형 프로젝트](src/firmware/mcu/FMCW_LiDAR_MCU/README.md) · [ROS 수신과 RViz](Ros_project/ROS_NOETIC_DEPLOY_KO.md) |

H750 v5, F411, G474의 Gecko·MEMS 펌웨어는 [Basic의 보드별 폴더](https://github.com/min5921/FMCW_LiDAR_v1/tree/main/src/firmware/mcu)에서 관리합니다. 이 브랜치의 `src/detection/`에는 과거 소스가 남아 있지만 제품 빌드에서는 객체 탐지를 제외합니다.

`data/`와 `outputs/`에는 측정 자료와 실행 결과를 둡니다. 이전 패키지는 `build/package_archive/`, 검증 자료는 `build/archive/`에 보관합니다.

## 확인된 상태

[2026-09-22 Windows 검증 기록](docs/workspace_verification_2026-09-22.md)에서 PCDReplay는 CTest **22/22**와 패키지 시작 검사를 통과했습니다. 당시 검증 범위에서 실물 계측 장비와 Jetson ARM64 실행은 제외됐습니다.

[제품 범위](WORKSPACE.md) · [파일 정리 기록](docs/file_organization_2026-09-22.md) · [이전 개발 기록](docs/archive/development_readme.md)
