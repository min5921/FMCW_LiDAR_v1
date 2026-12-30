# FMCW LiDAR · Basic

**계측 데이터를 받아 FFT로 거리·속도를 계산하고, 그래프·실시간 3D로 확인하며 저장하는 기본 프로그램입니다.**

Windows와 Jetson은 Basic의 공통 소스를 사용합니다. **계측·RAW 재생은 `main`**, **PCD 파일 재생은 `pcd-replay`**, **객체 탐지는 `centerpoint`**에서 시작하세요.

## 처음 오셨나요?

| 하고 싶은 일 | 여기서 시작하세요 |
|---|---|
| 패키지가 있는 PC에서 실행하기 | **[RUN.cmd](RUN.cmd)** 더블클릭 → [장비 연결과 구동 순서](docs/guides/basic_operation_ko.md) |
| 폴더와 코드 이해하기 | **[소스 설명서](docs/source/source_guide_ko.md)** → [파일별 역할 목록](docs/source/source_file_index_ko.md) |
| 다른 Windows PC에서 개발하기 | **[Windows 시작 안내](docs/guides/windows_setup_ko.md)** |
| Jetson에서 빌드·실행하기 | **[Jetson 배포 안내](deploy/jetson/README_KO.md)** |
| H750 v5로 MEMS·Polygon 연결하기 | **[H750 v5 연결 안내](docs/hardware/h750_v5_compatibility_ko.md)** |
| 설정·장비·설계 문서 찾기 | **[문서 목록](docs/README.md)** |

## 브랜치 구성

GitHub 기본 브랜치는 `main`입니다. Basic은 한 작업 폴더에서 `main`과 `develop`을 전환해 사용합니다. CenterPoint와 PCDReplay는 각각 별도 작업 폴더에서 관리합니다.

| 브랜치 | 언제 사용하나요? | 작업 폴더 | Windows 빌드 프리셋 |
|---|---|---|---|
| [`main`](https://github.com/min5921/FMCW_LiDAR_v1/tree/main) | Basic 빌드·배포, 실시간 계측, FFT, 3D 표시, 저장, RAW 재생 | `FMCW_LiDAR` | `windows-base` |
| [`develop`](https://github.com/min5921/FMCW_LiDAR_v1/tree/develop) | Basic의 새 기능과 MCU 연동 변경을 통합·시험 | `FMCW_LiDAR` | `windows-base` |
| [`centerpoint`](https://github.com/min5921/FMCW_LiDAR_v1/tree/centerpoint) | 계측 또는 파일 입력으로 CenterPoint 객체 탐지. 모델 가중치와 CUDA·cuDNN 필요 | `FMCW_LiDAR_CenterPoint` | `windows-centerpoint` |
| [`pcd-replay`](https://github.com/min5921/FMCW_LiDAR_v1/tree/pcd-replay) | 계측 기능과 저장된 PCD·점군 파일 재생. 객체 탐지 제외 | `FMCW_LiDAR_PCDReplay` | `windows-pcd` |

### 제품이 나뉜 과정

아래는 Git 이력에서 제품별 분기점만 추린 그림입니다. 같은 조상에서 출발한 제품도 이후 추가된 기능과 보드 지원 범위가 다릅니다.

```text
803da89  v2 공통 수정
├── centerpoint  객체 탐지
└── f4a0938  점군 재생 분리와 3D 카메라 수정
    ├── pcd-replay  점군 파일 재생
    └── Basic  계측·RAW 재생·스캐너 제어
        ├── main     빌드·배포 기준
        └── develop  다음 변경 통합·검증
```

- **Basic**에서 [MCU 통신](src/drivers/mcu/)과 [H750 V5 통합 펌웨어](src/firmware/mcu/FMCW_H750_GeckoMEMS/)를 함께 관리합니다. 새로운 스캐너 기능은 H750 V5를 기준으로 개발하고 검증합니다.
- **CenterPoint**의 탐지 코드는 [`src/detection/`](https://github.com/min5921/FMCW_LiDAR_v1/tree/centerpoint/src/detection), **PCDReplay**의 재생 코드는 [`src/storage/point_cloud_replay.cpp`](https://github.com/min5921/FMCW_LiDAR_v1/blob/pcd-replay/src/storage/point_cloud_replay.cpp)에서 시작합니다.
- **Basic 앱·MCU 펌웨어·문서**는 `develop`에서 수정합니다. 사용자가 검증 완료를 알리면 확인한 변경만 `main`에 반영합니다. 여러 제품에 필요한 수정은 해당 커밋만 `git cherry-pick <commit>`으로 가져와 각 제품에서 테스트합니다.

현재 폴더와 브랜치는 `git worktree list`로 확인합니다. 새 PC에서 제품별 폴더를 만들 때는 [작업 공간 설정 안내](docs/guides/workspaces_ko.md)를 따르세요.

<details>
<summary>이전 브랜치 이름과 보관 이력 보기 (<code>codex/*</code> · <code>archive/*</code>)</summary>

기존 문서나 작업 폴더에서 아래의 옛 이름이 보이면 새 작업에는 오른쪽 브랜치를 사용하세요.

| GitHub에 남겨 둔 이전 이름 | 현재 사용처 |
|---|---|
| [`codex/fmcw-base`](https://github.com/min5921/FMCW_LiDAR_v1/tree/codex/fmcw-base) | Basic 배포는 `main`, 개발은 `develop` |
| [`codex/centerpoint`](https://github.com/min5921/FMCW_LiDAR_v1/tree/codex/centerpoint) | 객체 탐지는 `centerpoint` |
| [`codex/pcd-replay`](https://github.com/min5921/FMCW_LiDAR_v1/tree/codex/pcd-replay) | 점군 파일 재생은 `pcd-replay` |

| 보관 브랜치 | 보존한 시점과 내용 |
|---|---|
| [`archive/main-remote-20260821`](https://github.com/min5921/FMCW_LiDAR_v1/tree/archive/main-remote-20260821) | `5a820da` · Basic 전환 직전 GitHub의 `main` |
| [`archive/main-v2`](https://github.com/min5921/FMCW_LiDAR_v1/tree/archive/main-v2) | `f5e63ef` · 이전 로컬 `main`의 FMCW LiDAR v2 |
| [`archive/fmcw-base`](https://github.com/min5921/FMCW_LiDAR_v1/tree/archive/fmcw-base) | `fe46cc1` · H750 v5 보드 소스를 추가하기 직전의 Basic. 호스트의 v5 통신 지원 포함 |
| [`archive/jetson-centerpoint-v1`](https://github.com/min5921/FMCW_LiDAR_v1/tree/archive/jetson-centerpoint-v1) | `fe8ac2d` · 초기 CenterPoint와 Waymo 점군 탐지 데모 |
| [`archive/pcd-replay-only`](https://github.com/min5921/FMCW_LiDAR_v1/tree/archive/pcd-replay-only) | `f4a0938` · 탐지와 점군 재생을 분리하고 3D 투영·회전 조작을 수정한 시점 |
| [`archive/pointcloud-fusion`](https://github.com/min5921/FMCW_LiDAR_v1/tree/archive/pointcloud-fusion) | `66c90d3` · 점군 융합과 GPU 렌더러 |
| [`archive/ros-noetic-deploy`](https://github.com/min5921/FMCW_LiDAR_v1/tree/archive/ros-noetic-deploy) | `8426d4a` · ROS Noetic 배포 구성 |

Fusion과 ROS 보관 브랜치에는 마지막 커밋까지 들어 있습니다. 원래 작업 폴더의 미커밋 변경은 로컬에 남아 있습니다.

</details>

## Basic에서 할 수 있는 일

- **입력:** Alazar 계측 보드, 시뮬레이터, 저장된 RAW 재생
- **처리:** CPU FFTW 또는 GPU CUDA/cuFFT, 피크·거리·속도 계산
- **표시:** 시간 파형, FFT, 피크 분석, 거리·속도, B-scan, 실시간 3D 점군
- **연결·출력:** MCU·EDFA 제어, RAW·처리 결과 저장, UDP 전송

### Basic의 MCU 지원 범위

**H750 V5**는 펌웨어 하나로 두 스캐너 모드를 지원합니다. 수집을 정지한 뒤 **Scanner**에서 모드를 바꾸고 **Apply Setup → Connect**로 다시 연결합니다. [H750 V5 연결 안내](docs/hardware/h750_v5_compatibility_ko.md)

| 펌웨어 | 관리 구분 | Basic에서 지원하는 Scanner 모드 |
|---|---|---|
| H750 V5 | 통합 개발·검증 기준 | `MEMS Mirror` (WAVEFORM) 또는 `Polygon` (GECKO) |
| F411 V3 · G474 V13 | Legacy | `Polygon` |
| 구형 H750 (`FMCW_LiDAR_MCU`) | Legacy | `MEMS Mirror` |

[Legacy 프로젝트와 배선 자료](legacy/firmware/mcu/README.md)는 `legacy/firmware/mcu/`에 보관합니다. 기존 장비는 같은 통신 방식으로 계속 사용할 수 있습니다.

## 실행하기

### Windows

배포본이 준비된 이 PC에서는 `RUN.cmd`를 실행합니다. 이 파일은 아래 실행 파일을 여는 바로가기 역할을 합니다.

```text
build/package/Windows-Basic/FMCW_LiDAR.exe
```

다른 PC로 실행본만 옮길 때는 **`Windows-Basic` 폴더 전체**를 복사합니다.
Git에는 실행 파일·DLL·SDK가 포함되지 않으므로, 소스만 받은 PC는 먼저 [빌드와 패키징](docs/guides/windows_setup_ko.md)을 해야 합니다.

### Jetson

Windows에서 만든 **소스 배포 ZIP**을 Jetson으로 옮겨 ARM64에서 빌드합니다.

```text
build/package/Jetson-Basic/FMCW_LiDAR_Basic_Jetson_Source.zip
```

Jetson은 CUDA/cuFFT 구성입니다. 설정·명령은 [Jetson 매뉴얼](deploy/jetson/README_KO.md)을 따릅니다.
패키지별 역할과 보관 위치는 [배포 파일 안내](docs/guides/package_layout.md)에 정리했습니다.

## 개발 시작하기

1. Visual Studio의 **x64 개발 환경**에서 [FMCW_Basic.code-workspace](FMCW_Basic.code-workspace)를 엽니다.
2. 아래에서 필요한 CMake preset을 선택하고 **Configure → Build**를 실행합니다.
3. 수정할 파일은 [소스 지도](src/README.md)에서 찾습니다.

| 빌드 설정 | 포함 기능 | 빌드 폴더 |
|---|---|---|
| `windows-base` | Alazar + CPU FFTW + GPU CUDA | `build/preset-windows-base/` |
| `windows-base-cpu` | Simulator·RAW·CPU FFTW, Alazar/CUDA 제외 | `build/preset-windows-base-cpu/` |

이 메뉴는 **우리가 정한 빌드 설정 묶음**입니다. 실행 중에는 포함된 입력·처리 방식 중 사용할 것을 선택합니다.
SDK 경로 설정과 VS Code의 헤더 인식 문제는 [Windows 시작 안내](docs/guides/windows_setup_ko.md)에 설명했습니다.

## 폴더 찾기

[프로젝트 폴더 구조](docs/guides/folder_structure.md)에서 실제 경로를 확인할 수 있습니다. PC·Jetson에서 보내는 명령은 `src/drivers/mcu/`, H750 V5 통합 펌웨어는 `src/firmware/mcu/`에서 관리합니다.

```text
src/
  drivers/mcu/                 PC·Jetson의 MCU 통신과 제어
  firmware/mcu/
    FMCW_H750_GeckoMEMS/       H750 V5 · WAVEFORM과 GECKO
legacy/firmware/mcu/
  FMCW_F411_GeckoMEMS/         F411 V3 · Polygon
  FMCW_G474_GeckoMEMS/         G474 V13 · Polygon
  FMCW_LiDAR_MCU/              구형 H750 · 파형 재생
  docs/                        F411 배선 자료
```

보드별 소스 이력과 부팅 메시지 확인 방법은 [MCU 버전 확인](docs/guides/folder_structure.md#mcu-버전-확인)에 정리했습니다.

| 위치 | 용도 |
|---|---|
| [src/](src/README.md) | 앱 시작·화면·계측·장치 연결·신호 처리·저장 코드 |
| [docs/](docs/README.md) | 사용 안내, 소스 설명, 설계, 장비 문서 |
| `config/` | 실행 설정·보정값·MCU 파형 |
| `tests/` | 기능 검증과 테스트 보조 코드 |
| `deploy/`, `tools/` | 배포·데이터 변환·문서 목록 생성 도구 |
| `data/`, `outputs/` | 측정·재생 데이터와 실행 결과 |
| `build/package/` | 현재 배포본 |
| `build/package_archive/`, `build/reports/` | 이전 배포본 / 검증·작업 기록 |
| [H750 V5](src/firmware/mcu/FMCW_H750_GeckoMEMS/README.md) | 통합 펌웨어와 시험 도구 |
| Legacy | [F411 V3](legacy/firmware/mcu/FMCW_F411_GeckoMEMS/README.md) · [G474 V13](legacy/firmware/mcu/FMCW_G474_GeckoMEMS/README.md) · [구형 H750](legacy/firmware/mcu/FMCW_LiDAR_MCU/README.md) |
| `Ros_project/`, `hardware/`, `legacy/` | ROS 수신 코드, 하드웨어 자료, 과거 원본 |

## 확인된 상태

2026-09-22 소스 정리 후 Windows 기본 구성 **24/24**, CPU 구성 **22/22** 테스트와 Windows 패키지 시작 검사를 통과했습니다.
Jetson 소스 ZIP의 파일·해시는 확인했으며, 실제 Jetson ARM64 빌드·실측 장비 동작은 별도 확인 대상입니다.

[소스 정리·검증 기록](docs/archive/source_layout_2026-09-22.md) · [작업 공간 범위](WORKSPACE.md) · [과거 기록](docs/archive/README.md)
