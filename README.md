# FMCW LiDAR · CenterPoint

**실시간 계측 또는 저장된 점군에서 CenterPoint로 객체를 탐지하고 3D 화면에서 확인하는 버전입니다.** 실시간 계측·FFT·저장·RAW 재생도 지원합니다. 파일로 탐지할 때는 계측을 시작할 필요가 없습니다.

## 처음 오셨나요?

| 하고 싶은 일 | 여기서 시작하세요 |
|---|---|
| 패키지가 있는 PC에서 실행하기 | [RUN.cmd](RUN.cmd) 더블클릭 · [배포 폴더 구성](docs/package_layout.md) |
| 단일 점군으로 탐지하기 | [탐지 순서](#파일로-객체-탐지하기) · [Waymo 데이터 준비](docs/waymo_point_cloud_demo.md) |
| 탐지 모델과 입력 형식 확인하기 | [탐지 입력 구성](src/detection/centerpoint_input_builder.cpp) · [추론 실행 조건](src/detection/object_detection_policy.cpp) |
| 소스에서 빌드하기 | [FMCW_CenterPoint.code-workspace](FMCW_CenterPoint.code-workspace) · [Windows 빌드](#windows-빌드) · [Jetson 안내](deploy/jetson/README_KO.md) |
| 설정과 장비 문서 찾기 | [문서 목록](docs/README.md) · [장비 연결](docs/device_protocols.md) |

## 브랜치 구성

| 브랜치 | 역할 | 작업 폴더 | Windows 프리셋 |
|---|---|---|---|
| [`main`](https://github.com/min5921/FMCW_LiDAR_v1/tree/main) | Basic 빌드·배포, 계측·FFT·3D 표시·저장·RAW 재생 | `FMCW_LiDAR` | `windows-base` |
| [`develop`](https://github.com/min5921/FMCW_LiDAR_v1/tree/develop) | Basic의 다음 변경 통합·검증 | `FMCW_LiDAR` | `windows-base` |
| [`centerpoint`](https://github.com/min5921/FMCW_LiDAR_v1/tree/centerpoint) | **현재 브랜치** · 계측·점군 파일 입력과 CenterPoint 객체 탐지 | `FMCW_LiDAR_CenterPoint` | `windows-centerpoint` |
| [`pcd-replay`](https://github.com/min5921/FMCW_LiDAR_v1/tree/pcd-replay) | 계측·점군 파일 재생, 객체 탐지 제외 | `FMCW_LiDAR_PCDReplay` | `windows-pcd` |

Basic의 `develop`은 다음 변경을 시험하는 브랜치이고 `main`은 검증 후 배포하는 기준입니다. **CenterPoint 변경은 `centerpoint`에서 진행합니다.** 공통 수정은 필요한 커밋만 공유하고 각 제품에서 테스트합니다.

<details>
<summary>이 브랜치의 분기점과 이전 이름</summary>

v2 공통 수정 `803da89`에서 객체 탐지 제품이 분리됐습니다. 이전 이름은 [`codex/centerpoint`](https://github.com/min5921/FMCW_LiDAR_v1/tree/codex/centerpoint)입니다. [`archive/jetson-centerpoint-v1`](https://github.com/min5921/FMCW_LiDAR_v1/tree/archive/jetson-centerpoint-v1)에서 초기 Waymo 점군 탐지 데모를 확인할 수 있습니다.

[전체 분기 그림과 보관 브랜치](https://github.com/min5921/FMCW_LiDAR_v1/blob/main/README.md#브랜치-구성) · [제품별 작업 폴더 설정](docs/workspaces_ko.md)

</details>

## 파일로 객체 탐지하기

1. 계측을 정지하고 **Processing → Backend → CUDA cuFFT**를 선택한 뒤 **Apply Setup**을 누릅니다.
2. **Live View → 3D Point Cloud**에서 입력에 맞는 열기 버튼을 선택합니다.
3. **Weights...**에서 내보낸 모델 가중치의 `04_pfn`, `06_rpn`, `07_head` 세 폴더가 들어 있는 상위 폴더를 선택합니다.
4. **Objects OFF**를 눌러 탐지를 켭니다. **Objects ON** 옆 숫자는 처리한 프레임 수입니다. 연속 파일은 재생 버튼으로 진행합니다.

| 입력 | 열기 방식 |
|---|---|
| 단일 점군 | **Open Cloud...**에서 ASCII·binary PCD, 모델 입력용 N×5 `.bin` 또는 Waymo N×6 `*_returnN.bin` 선택 |
| 연속 점군 | 재생 도구의 폴더 아이콘(**Open point-cloud replay file**)에서 `.pointcloud.bin` 선택 |

**탐지 버튼이 비활성화되면** CUDA 장치가 인식되고 CUDA cuFFT 설정이 적용됐는지 확인하세요. 탐지 시작 중 오류가 나면 가중치 폴더를 확인하세요. [Waymo 예제](docs/waymo_point_cloud_demo.md)에는 입력 특성과 변환 절차가 있습니다.

## 실행하기

### Windows

루트의 [RUN.cmd](RUN.cmd)는 `build/package/Windows-CenterPoint/FMCW_LiDAR.exe`를 실행합니다. 다른 PC로 옮길 때는 DLL, Qt 플러그인, 설정을 포함한 **`Windows-CenterPoint` 폴더 전체**를 복사하세요. 모델 가중치도 대상 PC에 준비합니다. Git에서 소스만 받았다면 먼저 아래 절차로 빌드하고 패키징합니다.

### Jetson

[jetson.env](deploy/jetson/jetson.env)에서 장비와 SDK 경로를 확인합니다. Jetson은 기본적으로 Alazar를 사용합니다. 보드 없이 파일만 시험하려면 `FMCW_JETSON_WITH_ALAZAR=OFF`로 설정합니다. `FMCW_JETSON_WITH_CENTERPOINT=ON`을 유지하고 외부 런타임과 모델 가중치 경로를 지정합니다. [Jetson 안내](deploy/jetson/README_KO.md)에 따라 ARM64 장치의 저장소 루트에서 실행합니다.

```bash
bash deploy/jetson/build.sh
bash build/package/FMCW_LiDAR_Jetson/run.sh
```

## Windows 빌드

새 PC에서 이 제품만 받을 때는 아래 두 명령을 사용하세요. 기존 작업 폴더가 있으면 `git status --short --branch`로 `centerpoint`인지 확인합니다.

```powershell
git clone --branch centerpoint https://github.com/min5921/FMCW_LiDAR_v1.git FMCW_LiDAR_CenterPoint
Set-Location FMCW_LiDAR_CenterPoint
```

VS 2022 x64 Developer PowerShell에서 CMake, Qt 6 MSVC x64, FFTW를 준비하고 `QT_ROOT`와 `FFTW_ROOT` 환경 변수에 각각 설치 경로를 지정합니다. CUDA Toolkit과 cuDNN을 설치합니다. `FMCW_CENTERPOINT_SOURCE_DIR`에는 외부 `20_active_count_nms_project` 런타임 소스 폴더 또는 그 상위 경로를, `FMCW_CUDNN_ROOT`에는 cuDNN 설치 경로를 지정합니다. 모델 가중치는 실행할 때 따로 선택합니다.

**[`windows-centerpoint`](CMakePresets.json)의 Alazar 어댑터는 기본 OFF입니다.** 실측 시 ATS-SDK를 설치하고 아래 `cmake --preset` 명령에 `-DFMCW_WITH_ALAZAR=ON -DFMCW_REQUIRE_ALAZAR=ON "-DALAZAR_SDK_ROOT=$env:ALAZAR_SDK_ROOT"`를 추가합니다. `ALAZAR_SDK_ROOT` 환경 변수에는 SDK 설치 경로를 지정합니다.

```powershell
$env:PATH = "$env:QT_ROOT\bin;$env:FFTW_ROOT\bin;$env:PATH"
cmake --preset windows-centerpoint `
  "-DCMAKE_PREFIX_PATH=$env:QT_ROOT" "-DFFTW_ROOT=$env:FFTW_ROOT" `
  "-DFMCW_CENTERPOINT_SOURCE_DIR=$env:FMCW_CENTERPOINT_SOURCE_DIR" `
  "-DFMCW_CUDNN_ROOT=$env:FMCW_CUDNN_ROOT"
cmake --build --preset windows-centerpoint
ctest --preset windows-centerpoint --output-on-failure
.\deploy\windows\package.ps1
```

각 단계가 성공한 후 다음 명령을 실행합니다. 빌드 폴더는 `build/preset-windows-centerpoint/`입니다. 기존 패키지를 보존하려면 [패키징 스크립트](deploy/windows/package.ps1)를 실행할 때 `-OutputDirectory`로 새 폴더를 지정하세요. `RUN.cmd`는 기본 배포 폴더를 엽니다.

## 폴더 찾기

단일 파일 탐지는 **점군 읽기 → 모델 입력 변환 → 추론 → 3D 표시** 순서로 진행됩니다.

| 확인할 동작 | 시작할 파일 |
|---|---|
| UI와 3D 표시 | [main_window.cpp](src/apps/common/main_window.cpp) · [point_cloud_widget.cpp](src/apps/common/point_cloud_widget.cpp) |
| 단일 점군 읽기와 입력 변환 | [point_cloud_file_loader.cpp](src/detection/point_cloud_file_loader.cpp) → [centerpoint_input_builder.cpp](src/detection/centerpoint_input_builder.cpp) |
| 탐지 요청과 추론 | [object_detection_service.cpp](src/detection/object_detection_service.cpp) · [centerpoint_detector.cpp](src/detection/centerpoint_detector.cpp) |
| 탐지 입력 검증 | [detection_input_builder_test.cpp](tests/detection_input_builder_test.cpp) |
| 계측과 FFT | [acquisition_session.cpp](src/core/acquisition_session.cpp) · [processing_service.cpp](src/processing/processing_service.cpp) |
| 설정·저장·통신 | [config/](config/) · [src/storage/](src/storage/) · [src/network/](src/network/) |
| MCU·ROS | [기존 H750 파형 프로젝트](src/firmware/mcu/FMCW_LiDAR_MCU/README.md) · [ROS 수신과 RViz](Ros_project/ROS_NOETIC_DEPLOY_KO.md) |

H750 v5, F411, G474의 Gecko·MEMS 펌웨어는 [Basic의 보드별 폴더](https://github.com/min5921/FMCW_LiDAR_v1/tree/main/src/firmware/mcu)에서 관리합니다.

`data/`와 `outputs/`에는 측정 자료와 실행 결과를 둡니다. 이전 패키지는 `build/package_archive/`, 검증 자료는 `build/archive/`에 보관합니다.

## 확인된 상태

[2026-09-22 Windows 검증 기록](docs/workspace_verification_2026-09-22.md)에서 CenterPoint는 CTest **19/19**와 패키지 시작 검사를 통과했습니다. 당시 검증 범위에서 실제 가중치 추론, 실물 계측 장비와 Jetson ARM64 실행은 제외됐습니다.

[제품 범위](WORKSPACE.md) · [파일 정리 기록](docs/file_organization_2026-09-22.md) · [이전 개발 기록](docs/archive/development_readme.md)
