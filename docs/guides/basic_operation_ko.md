# FMCW LiDAR Basic 실행과 장비 구동 순서

**Windows 패키지가 준비된 PC에서는 프로젝트 루트의 [RUN.cmd](../../RUN.cmd)를 열면 됩니다.** 새로 복제한 저장소에서는 [Windows 빌드와 패키징](windows_setup_ko.md)을 먼저 진행합니다. 이 안내에서 확인한 Basic 실행본은 2026년 10월 26일에 빌드한 **v0.2.0**입니다. Windows와 Jetson에 H750 v5의 두 가지 스캐너 모드를 지원하는 코드를 반영했습니다. Gecko로 X축을 돌리고 MEMS로 Y축을 움직이는 실험은 **Polygon**을 선택합니다.

확인일 2026-12-30 · Basic `main` · 기존 실행본의 호스트 소스 기준 `adbda73` · 경로는 별도 표시가 없으면 프로젝트 루트 기준입니다.

**장비 제어와 측정 데이터는 서로 다른 경로를 따릅니다.** Basic이 UART로 MCU를 제어하고, Alazar가 측정 데이터를 PC 또는 Jetson에 직접 전달합니다. Basic에서 운전할 때 Python 시험 도구는 필요하지 않습니다.

```text
제어    Windows 또는 Jetson ↔ UART ↔ STM32 → Gecko 회전과 MEMS 위치 제어
동기    SOS 센서 → STM32 → B-trigger → Alazar AUX
수집    레이저 A-scan 트리거 → Alazar EXT
처리    Alazar → DMA → Up/Down FFT → 거리·속도 → 3D 표시 / 저장 / UDP
```

## 1. 어떤 파일을 열면 되는가

| 목적 | 이 PC의 파일 또는 폴더 | 사용 방법 |
|---|---|---|
| Windows에서 실행 | `build/package/Windows-Basic/FMCW_LiDAR.exe` | `RUN.cmd`가 이 폴더로 이동해 실행합니다. |
| 다른 Windows PC로 전달 | `build/package/FMCW_LiDAR.zip` | 압축을 풀고 `Windows-Basic` 안의 EXE를 실행합니다. DLL, Qt 플러그인, 설정 파일을 함께 둡니다. |
| 소스 수정 | [FMCW_Basic.code-workspace](../../FMCW_Basic.code-workspace) · [src/](../../src/README.md) | VS Code에서 열고 계측용 `windows-base` 프리셋을 사용합니다. [Windows 개발 환경](windows_setup_ko.md) |
| Jetson에서 실행 | `build/package/Jetson-Basic/FMCW_LiDAR_Basic_Jetson_Source.zip` | 공통 소스를 Jetson ARM64에서 빌드합니다. 아래 6절을 따릅니다. |
| 기본 · H750 V5 펌웨어와 시험 도구 | [H750 v5 프로젝트](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/README.md) | CubeIDE 프로젝트와 Python 시험 도구를 포함합니다. HEX·ELF는 아래 5절에 따라 빌드합니다. |
| Legacy · F411 V3 또는 G474 V13 | [F411 프로젝트](../../legacy/firmware/mcu/FMCW_F411_GeckoMEMS/README.md) · [G474 프로젝트](../../legacy/firmware/mcu/FMCW_G474_GeckoMEMS/README.md) | Basic에서는 두 보드 모두 **Polygon**으로 연결합니다. |

### 대화별로 달라 보였던 버전

| 시점 | 개발 결과 | 지금 사용할 때의 의미 |
|---|---|---|
| 9월 22일 | Basic, CenterPoint, PCDReplay 작업 공간 분리 | 이 폴더는 계측·FFT·실시간 3D·저장·RAW 재생을 담당합니다. [제품별 범위](workspaces_ko.md) |
| 10월 15~17일 | G474와 F411의 Gecko 제어, Basic의 Polygon 설정과 정지 처리 구현 | F411에서 SOS에 맞춘 DAC 갱신과 Y 범위 조절을 사용할 수 있습니다. |
| **10월 26일** | **H750 v5 통합 펌웨어에 맞춰 Windows·Jetson 공통 제어 코드 수정** | 같은 H750에서 파형 재생과 Polygon을 선택하고, 긴 상태 응답과 정지·재부팅·재생 오류를 처리합니다. |
| 11월 9일 | 별도 LabVIEW용 FFT DLL v0.4.0에 이중 버퍼와 비동기 처리 추가 | LabVIEW가 호출하는 별도 라이브러리입니다. Basic은 자체 FFTW 또는 CUDA 경로를 사용합니다. |
| 11월 16일·21일 | Windows ZIP 생성과 사진 기반 개발 보고서 작성 | Windows ZIP 안의 47개 파일이 10월 26일 배포 폴더와 모두 일치했습니다. 11월 21일 결과물은 개발 기록입니다. |

## 2. 처음 실행할 때

1. 다른 프로그램이 같은 Alazar 보드를 사용 중이면 계측을 마친 뒤 종료합니다. 앱 시작 시 장치 라이브러리를 초기화합니다. Python 시험 도구와 Basic은 같은 MCU 포트를 동시에 열 수 없습니다.
2. [RUN.cmd](../../RUN.cmd)를 실행합니다. 초기 화면은 **ATS9371 200 Hz Simulator**입니다. 기본값은 1 GS/s, 레코드당 4,992샘플, 버퍼당 998레코드, 프레임당 25라인입니다. 저장과 UDP는 꺼져 있습니다.
3. 목적에 따라 아래 조합을 선택합니다. **Simulator는 수집기만 모사합니다.** 장비를 구동하지 않는 시험에서는 Scanner와 EDFA 설정도 확인합니다.

| 목적 | Digitizer | Scan / MCU → Scanner | 다음 작업 |
|---|---|---|---|
| 화면과 FFT만 확인 | Simulator | Bypass | Laser / EDFA를 **None / Bypass**로 두고 START 후 Live View를 확인합니다. |
| Gecko X축과 MEMS Y축 계측 | AlazarTech ATS | Polygon | 보드와 UART 포트를 선택하고 3절을 따릅니다. |
| H750에서 X/Y/M 파형 재생 | AlazarTech ATS | MEMS Mirror | 파형과 라인 수를 맞추고 4절을 따릅니다. |
| 기존 측정 재생 | Raw Replay | Bypass | `*.raw.0000.bin`을 선택하고 복원된 설정을 확인합니다. |

설정을 바꿨으면 **Apply Setup → Connect → START** 순서로 진행합니다. START에 자동 연결 기능도 있습니다. 실험할 때는 먼저 Connect로 장비 응답을 읽으면 구동 전에 상태와 설정값을 확인할 수 있습니다.

## 3. Polygon으로 10 fps를 만드는 과정

### 화면에서 설정

1. **Digitizer**에서 `AlazarTech ATS`와 실제 수집 조건을 선택합니다. 연속 수집에서 `Records / buffer`는 한 B-scan에 담을 A-scan 수입니다. 레이저의 A-scan 트리거는 Alazar EXT, MCU의 B-trigger는 AUX에 대응합니다.
2. **Scan / MCU**에서 `Polygon`과 MCU 포트를 선택합니다. 프로그램이 단방향 24라인으로 바꿉니다. 레코드 수는 기존 값을 유지하므로 실험 조건과 맞는지 확인합니다. **798레코드와 3,300 µs**는 이전 LabVIEW 실험에서 사용자가 확인한 조합입니다. 최신 Basic의 기본 설정이나 실측 보증값으로 사용하지 않습니다.
3. 필요하면 **Processing**에서 FFT 방식을, **Storage / UDP**에서 저장 항목과 위치를 정합니다. **Apply Setup → Connect**를 누릅니다. H750 v5는 `STATUS → STOP → MODE GECKO → STATUS`를 수행합니다. 기존 F411/G474는 `STATUS`로 연결합니다. 이 시점에는 모터가 시작되지 않습니다.
4. MCU에서 읽은 값을 확인합니다. 변경할 때만 아래 버튼을 누르고 요청값과 적용값이 일치하는지 확인합니다. 연결이나 Apply Setup만으로 MCU 값을 덮어쓰지 않습니다. 저장 중에는 두 설정을 변경할 수 없습니다.

| 조절 항목 | 범위와 기본값 | 효과 |
|---|---|---|
| **Send Delay** | 1~3,739 µs, 기본 500 µs | SOS 하강 에지를 기준으로 B-trigger 시점을 이동합니다. Digitizer의 샘플 단위 지연과 별개입니다. |
| **Send Y Range** | 0.000~1.000, 기본 0.500 | 0은 중앙 고정, 0.5는 ±0.5입니다. 동작 중 변경은 프레임 복귀 구간에 적용됩니다. YAMP를 지원하는 펌웨어에서만 조절할 수 있습니다. |

화면의 방위각·고도각은 3D 좌표 보정에 쓰입니다. 미러의 실제 구동 범위는 `YAMP`로 바꿉니다. **Current status**에서 H750 v5의 `APP_MODE=GECKO`, `IDLE`과 오류 없음을 확인한 후 **START**를 누릅니다. Basic은 연결된 스캐너의 상태를 0.5초마다 조회합니다.

### START 이후의 실제 순서

| 순서 | 담당 | 수행 내용과 확인 신호 |
|---|---|---|
| 1 | Basic | 설정·장치 준비 상태를 검사하고 저장·UDP·FFT 작업을 준비합니다. EDFA가 Controlled이면 출력을 켜고 예열합니다. |
| 2 | Basic과 Alazar | 먼저 수집기를 트리거 대기 상태로 만들고 DMA 수신 작업을 시작합니다. 다음으로 MCU에 `START`를 한 번 보냅니다. `ACK:START`는 명령 수락을 뜻합니다. |
| 3 | H750 v5 | `WAIT_POWER`에서 릴레이를 켜고 500 ms 기다립니다. 1.5 kHz 기준 신호와 Gecko ENABLE을 활성화한 뒤 `WAIT_SPEED`에서 At Speed Low가 100 ms 유지되는지 확인합니다. |
| 4 | H750 v5 | `WAIT_MEMS`에서 중앙 바이어스 20 ms → 첫 위치로 200 ms 이동 → 20 ms 대기를 거칩니다. `WAIT_SYNC`에서 3.8~4.2 ms 범위의 SOS 주기 3개를 확인한 뒤 다음 SOS부터 측정합니다. |
| 5 | H750 v5 | `RUNNING`에서 다음 위치의 A/B/C/D 값을 미리 기록합니다. 측정 SOS가 오면 `0x0F0000`으로 DAC 출력을 한 번에 갱신합니다. 타이머는 SOS 기준 지연 후 폭 10 µs의 B-trigger를 냅니다. 현재 장착 방향은 A/B가 시스템 Y이고 C/D는 중앙에 유지됩니다. |
| 6 | Alazar와 Basic | B-trigger에 맞춰 한 라인의 데이터를 받아 처리합니다. **Live View**와 **Scan / MCU**에서 DMA 주기, MCU 상태, 라인·프레임 증가를 함께 확인합니다. |

**기본 FAST 설정에서 한 프레임은 100 ms입니다.** 250 Hz SOS가 4 ms마다 들어오고, 24개 위치에서 측정한 뒤 25번째 슬롯은 첫 위치로 복귀합니다. 복귀에는 0.5 ms 램프를 쓰며 B-trigger를 생략합니다. 따라서 정상 반복 구간에서 B-trigger 간격은 보통 4 ms, 프레임 경계에서는 약 8 ms입니다. 1초에 약 240개 측정 라인, 10프레임이 목표입니다. 이는 설계값이며 실제 광학 정착과 수집 동기화는 별도 실측 대상입니다.

### STOP과 오류 확인

**STOP → MCU 정지 확인 → 수집기 정지 → 제어 중인 EDFA OFF → 처리·저장 마감** 순서로 진행합니다. H750 v5의 정상 정지에서는 B-trigger와 모터 구동을 먼저 차단하고, 전원 종료 절차와 MEMS 중앙 복귀를 진행합니다. MEMS는 약 200 ms에 걸쳐 중앙으로 이동하고 20 ms 유지한 뒤 비활성화합니다.

- 정상 종료는 `IDLE`, `SHUTDOWN_PENDING=0`, `POWER_CMD=0`으로 확인합니다. `FAULT`가 남아 있으면 오류를 기록하고 원인을 확인한 뒤 종료 절차가 끝나면 **Clear Fault**를 사용합니다.
- `Polygon stop is unconfirmed`는 정지 응답을 확인하지 못했다는 뜻입니다. 앞선 RUNNING 표시나 포트가 닫혔다는 사실만으로 정지를 판정할 수 없습니다. 장비 상태와 새 STATUS를 확인합니다.
- `RUNNING`은 MCU 상태입니다. 과거 A/B 출력과 Vref가 함께 0 V가 된 현상의 원인은 확정되지 않았습니다. MCU 카운터가 증가해도 실제 미러 움직임은 따로 확인해야 합니다.

## 4. MEMS Mirror를 선택한 경우

H750 v5는 `STOP → MODE WAVEFORM → STATUS`로 연결합니다. Polygon의 SOS 동기 동작과 달리 업로드한 X·Y 위치와 M 마커를 100 kS/s로 반복 재생합니다.

1. **Scan / MCU → MEMS Mirror**에서 `Legacy X/Y/M file` 또는 `Generated raster`를 선택합니다.
2. [동봉 파형](../../config/waveforms/mems_xym_100ksps.txt)은 10,388포인트에 M 상승 에지가 12개입니다. 이 파일을 쓸 때는 **B-scans / frame을 12**로 맞춥니다. 직접 생성한 래스터는 가로 점 수와 라인 수의 곱이 15,000 이하여야 합니다.
3. **Apply Setup → Connect → Upload Waveform** 후 적재한 포인트 수를 확인하고 **START**를 누릅니다. H750 v5는 두 모드 모두 PA9에서 마커 또는 B-trigger를 출력합니다.

## 5. 보드별 소스와 실행 파일

**H750 v5는 [src/firmware/mcu/FMCW_H750_GeckoMEMS/](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/README.md)에서 엽니다.** 아래 첫 표의 경로는 이 폴더 기준입니다. [구형 H750 파형 프로젝트](../../legacy/firmware/mcu/FMCW_LiDAR_MCU/README.md)는 Legacy이며 **MEMS Mirror**만 지원합니다. 이전 경로로 등록했던 프로젝트는 [Legacy MCU 안내](../../legacy/firmware/mcu/README.md)에 따라 다시 등록합니다. 빌드 결과와 기존 ZIP은 Git에 포함하지 않습니다.

| H750 v5 목적 | 프로젝트 안에서 할 일 |
|---|---|
| CubeIDE에서 전체 코드 열기 | Existing Projects into Workspace에서 `FMCW_H750_GeckoMEMS` 폴더 선택 |
| 일반 스캔용 빌드 | `./build.ps1 -Configuration Release` 실행 후 `build/Release/FMCW_H750_GeckoMEMS.hex` 또는 같은 폴더의 `.elf` 사용 |
| Python에서 MCU만 제어 | `tools/run_h750_gui.cmd` · GECKO에서 `MEMS_START`는 Polygon과 B-trigger를 끈 MEMS 단독 시험입니다. |
| 모드와 타이밍 추적 | `Core/Src/` 아래 `firmware_app.c`, `scan_controller.c`, `board_profile.c`, `trigger_pa9.c`, `frame_player.c` |

| 펌웨어 | UART TX / RX | SOS 입력 | B-trigger 출력 | 일반 운전 파일 |
|---|---|---|---|---|
| H750 v5 | PA0 / PA1 | PB6 | **PA9** | 위에서 빌드한 H750 v5 Release |
| Legacy · F411 V3 FAST | PA9 / PA10 | PA0 | **PA1** | `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Debug/FMCW_F411_GeckoMEMS.elf` |
| Legacy · G474 V13 FAST | PA9 / PA10 | PA0 | **PA1** | `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Release/FMCW_G474_GeckoMEMS.elf` |

세 보드 모두 UART 115200 8-N-1을 사용합니다. F411과 G474는 각 프로젝트의 `tools/run_test_gui.cmd`로 단독 시험합니다. **10월 26일 F411 QUIET·REPEAT는 Vref 비교용**이므로 두 버전 모두 Y를 중앙에 고정합니다. 느린 비교 빌드도 일반 10 fps 운전과 구분합니다. [H750 v5 연결 안내](../hardware/h750_v5_compatibility_ko.md) · [F411 배선표](../../legacy/firmware/mcu/FMCW_F411_GeckoMEMS/docs/wiring_ko.md)

## 6. Jetson에서 실행

Jetson ZIP을 풀고 `FMCW_LiDAR_Basic_Jetson_Source/`에서 먼저 `sha256sum -c SOURCE_MANIFEST.sha256`으로 검사합니다. [설치 안내](../../deploy/jetson/README_KO.md)에 따라 Qt, CUDA, 실측용 ATS 드라이버와 SDK를 준비하고 `deploy/jetson/jetson.env`를 확인합니다.

```bash
bash deploy/jetson/build.sh
bash build/package/Jetson-Basic/run.sh
```

Jetson은 CUDA/cuFFT 전용입니다. 이 프로젝트의 AGX Orin 40핀 UART 기본값은 `/dev/ttyTHS0`입니다. 실제로 연결한 포트를 선택합니다. 이후 Scanner 선택과 START·STOP 흐름은 Windows와 같습니다.

## 7. 데이터를 다시 보거나 코드를 수정할 때

연속 계측에서는 한 레코드가 한 A-scan이고 한 DMA 버퍼가 한 B-scan입니다. 프로그램은 각 레코드의 Up/Down 구간을 나눠 FFT와 피크 검출을 수행하고 거리·속도·XYZ를 계산합니다. **Live View**에서 파형, FFT, B-scan과 3D 점군을 확인합니다. Windows 기본값은 CPU FFTW이며 CUDA도 선택할 수 있습니다.

**기본 저장 위치**는 `RUN.cmd`로 시작하고 저장을 켠 경우 `build/package/Windows-Basic/data/raw/<UTC 세션>/`입니다. 다른 출력 폴더를 지정했다면 그 경로를 따릅니다. 세션 폴더 전체를 보관하면 RAW 분할 파일과 `.raw.json`, `.setup.yaml` 및 처리 설정 이력을 함께 유지할 수 있습니다. 처리 결과 저장을 켜면 `.pointcloud.bin`과 `.pointcloud.json`도 생성됩니다.

**재생**은 Digitizer → Raw Replay에서 `fmcw_lidar.raw.0000.bin`을 선택합니다. 설정 복원에 성공하면 MCU·EDFA·저장·UDP를 끕니다. `Replay setup not found`가 뜨면 기존 설정이 유지되므로 기록 조건과 장치 설정을 확인한 뒤 Apply Setup과 START를 진행합니다.

**ROS로 전송**하려면 Storage / UDP에서 수신 측 IP와 포트를 설정하고 `Enable UDP point output`을 선택합니다. [ROS Noetic 수신 프로그램](../../Ros_project/ROS_NOETIC_DEPLOY_KO.md)은 UDP v2 패킷을 모아 `/fmcw/points`로 발행합니다. RViz에서 이 토픽을 선택해 점군을 봅니다.

| 궁금한 동작 | 먼저 읽을 코드 |
|---|---|
| 실행과 화면 초기화 | [Windows main.cpp](../../src/apps/windows/main.cpp) · [Jetson main.cpp](../../src/apps/jetson/main.cpp) → [시작 화면](../../src/application/startup_coordinator.cpp) → [버튼과 설정](../../src/ui/main_window.cpp) |
| START·STOP 순서 | [ApplicationController](../../src/application/application_controller.cpp)의 `startRuntime`, `stopRuntime` → [AcquisitionSession](../../src/core/acquisition/acquisition_session.cpp)의 `arm`, `enableTrigger`, `stopDevices` |
| 포트 연결과 MCU 응답 | [Polygon 제어](../../src/drivers/mcu/polygon_mcu_serial_controller.cpp) · [MEMS 파형 제어](../../src/drivers/mcu/mcu_serial_controller.cpp) |
| Alazar 수집과 신호 처리 | [Alazar DMA](../../src/drivers/alazar/alazar_digitizer.cpp) → [연속 수집](../../src/core/acquisition/continuous_acquisition_worker.cpp) → [신호 처리](../../src/processing/signal_processor.cpp) |
| 저장·재생·전송 | [바이너리 저장](../../src/storage/binary_storage.cpp) · [기록 설정 복원](../../src/application/replay_setup_loader.cpp) · [UDP](../../src/network/udp_sender_service.cpp) |

## 8. 확인한 범위

10월 26일 빌드 기록의 `b8a813d-dirty`는 커밋 전 작업본으로 빌드했을 때 남은 표시입니다. Windows의 `BUILD_SOURCES.sha256`에 기록된 147개 항목은 확인 당시 호스트 소스와 모두 일치했습니다. Windows EXE와 Jetson ZIP의 SHA-256도 당시 `build/reports/firmware-v5-20261026/package-verification.json`과 일치합니다.

당시 Windows 자동 테스트는 **30개 중 30개 통과**했습니다. 이번 정리는 기존 대화·소스·배포 파일과 검증 기록을 대조한 결과입니다. 현재 연결된 보드의 펌웨어, 최신 조합의 광학 동기화와 장시간 계측, Jetson ARM64 실기 실행은 이번에 확인하지 않았습니다.
