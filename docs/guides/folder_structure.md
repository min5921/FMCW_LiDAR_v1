> 현재 `Basic` 제품의 폴더별 진입점은 [루트 README](../../README.md), 문서 목록은 [문서 안내](../README.md)를 확인하세요. 현재/과거 실행본의 구분은 [패키지 안내](package_layout.md)를 따릅니다.

# Basic 프로젝트 폴더 구조

아래는 Basic의 `develop`에서 Git으로 관리하는 주요 폴더다. 로컬에서 생성되는 `build/`와 보드별 빌드 결과는 [배포 경로](package_layout.md)와 [보드별 실행 안내](basic_operation_ko.md)에서 확인한다.

```text
FMCW_LiDAR/
  docs/
    guides/
    source/
    design/
    hardware/
    reference/
    archive/
  config/
    calibration/
    profiles/
    waveforms/
  data/
    raw/
    processed/
    samples/
  deploy/
    windows/
    jetson/
  hardware/
  legacy/
    fmcw_lidar_v2_legacy/
    MEMS_control_v3/
    EDFA-Amplifier-V20240219/
    Waveform converter/
    centerpoint_reference/
  outputs/
  Ros_project/
    src/
  src/
    apps/
      windows/
      jetson/
    application/
    ui/
      plots/
      point_cloud/
      resources/
    core/
      acquisition/
      config/
      runtime/
      devices/
      types/
      diagnostics/
    drivers/
      alazar/
      edfa/
      mcu/
      replay/
      serial/
      simulator/
    processing/
      cpu/
      cuda/
    storage/
    network/
    firmware/
      mcu/
        FMCW_H750_GeckoMEMS/
        FMCW_F411_GeckoMEMS/
        FMCW_G474_GeckoMEMS/
        FMCW_LiDAR_MCU/
        docs/
  tests/
    support/
      config_prototypes/
      point_cloud_replay/
  tools/
```

## MCU 버전 확인

Basic의 [호스트 제어 코드](../../src/drivers/mcu/)와 [보드별 CubeIDE 프로젝트](../../src/firmware/mcu/)를 구분한다. 아래 커밋은 각 프로젝트의 `Core/` 소스가 처음 들어온 시점이다. 각 버전의 전체 변경 이력은 해당 폴더에서 확인한다.

| 프로젝트 | 관리 구분 | Basic 스캐너 | 부팅 메시지의 버전 식별자 | 최초 수록 커밋 |
|---|---|---|---|---|
| [FMCW_H750_GeckoMEMS](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/README.md) | H750 V5 통합 개발·검증 기준 | MEMS Mirror · Polygon | `FMCW_H750_GECKO_V5` | `8f4fcfa` |
| [FMCW_F411_GeckoMEMS](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/README.md) | Legacy · F411 V3 | Polygon | `FMCW_F411_GECKO_V3` | `baad094` |
| [FMCW_G474_GeckoMEMS](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/README.md) | Legacy · G474 V13 | Polygon | `FMCW_G474_GECKO_V13` | `baad094` |
| [FMCW_LiDAR_MCU](../../src/firmware/mcu/FMCW_LiDAR_MCU/README.md) | Legacy · 구형 H750 | MEMS Mirror | 별도 프로젝트로 구분 | `782b1db` |

Legacy는 기존 장비와의 호환성을 유지하는 프로젝트다. 프로젝트 위치는 `src/firmware/mcu/`에 그대로 둔다.

Gecko 프로젝트의 UART 부팅 로그에서 `BOOT:` 뒤의 식별자를 확인한다. 뒤에 붙는 `FAST`와 `SLOW100`은 빌드 옵션이다. H750 V5의 `WAVEFORM`과 `GECKO`는 같은 펌웨어에서 선택하는 실행 모드다.

예를 들어 H750 통합 펌웨어의 파일 변경 이력과 특정 커밋의 부팅 문자열은 저장소 루트에서 다음 명령으로 확인한다.

```powershell
git log --oneline -- src/firmware/mcu/FMCW_H750_GeckoMEMS/
git show 8f4fcfa:src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/board_profile.h | Select-String BOARD_BOOT_TAG
```

Git으로 복원할 수 있는 범위는 커밋에 포함된 소스다. 보드별로 검증한 버전을 따로 표시하려면 해당 커밋에 `mcu/h750/v5` 같은 태그를 붙일 수 있다. 태그는 저장소 전체 커밋을 가리키며, 빌드 옵션과 HEX·ELF 파일은 별도로 보관한다.

## Where Things Go

### `docs/`

요구사항, 설계 문서, 사용법, 통신 규격, 데이터 포맷 문서를 둔다.

현재 문서는 [문서 목록](../README.md)에서 찾는다.

- `guides/`: Windows 개발 시작·작업 공간·배포 안내
- `source/`: 현재 폴더·파일별 코드 설명
- `design/`: 요구사항·설정·데이터·처리·GUI 규약
- `hardware/`: 장치 프로토콜·지원 사양·검증 절차
- `reference/`: 다른 제품 기능의 참고 자료
- `archive/`: 과거 계획·매뉴얼·리뷰·날짜별 검증 기록

### `config/`

실행 설정과 calibration profile을 둔다.

예:

- Windows profile
- Jetson profile
- `profiles/`: 사용자/측정 profile
- `calibration/`
- `waveforms/`: Windows와 Jetson package에 포함되는 활성 MCU X/Y/M waveform

현재 계층은 `default.yaml` -> `windows.yaml` 또는 `jetson.yaml` -> `profiles/*.yaml` -> `calibration/*.yaml` 순서로 적용한다. 상세 규칙은 [설정 안내](../design/configuration.md)에 있다.

legacy converter에 보관된 원본을 실제 GUI에서 사용할 때는 활성 사본을 `config/waveforms/`에 둔다. 현재 기본 파일은 `mems_xym_100ksps.txt`이며 GUI의 Scan / MCU 페이지에서 다른 파일을 선택할 수도 있다.

### `data/`

입력 데이터와 검증용 데이터를 둔다.

- `raw/`: 측정 원본 raw ADC data
- `processed/`: 처리된 결과 데이터
- `samples/`: 장비 없이 테스트할 작은 샘플 데이터

### `hardware/`

회로, 광학계, 기구, 부품 데이터시트처럼 하드웨어 관련 자료를 둔다.

처음부터 세부 폴더를 많이 만들지 않고, 실제 파일이 생기면 그때 나눈다.

### `legacy/`

기존에 작성한 원본 코드를 보관한다.

현재 기존 코드는 여기에 있다.

```text
legacy/fmcw_lidar_v2_legacy/
legacy/MEMS_control_v3/
legacy/EDFA-Amplifier-V20240219/
legacy/centerpoint_reference/
```

원칙:

- 원본 비교 기준으로 둔다.
- 직접 수정하지 않는다.
- 새 구조로 옮길 때는 `src/`로 복사하거나 새로 정리한다.
- MCU/STM32 관련 기존 코드는 `legacy/MEMS_control_v3/`에서 참조하고, 새 firmware/protocol 정리는 `src/firmware/mcu/`에 둔다.
- CubeMX/CubeIDE 프로젝트는 `src/firmware/mcu/` 아래에서 보드별 폴더로 구분한다.
- EDFA vendor controller, FTDI driver, command PDF는 `legacy/EDFA-Amplifier-V20240219/`에서 참조하고, 새 EDFA 제어 코드는 `src/drivers/edfa/`에 둔다.

### `outputs/`

실행 중 생성되는 결과물을 둔다.

예:

- screenshots
- exported point cloud
- diagnostics package
- session summary
- plot image

### `src/`

기본 제품의 실제 개발 코드를 둔다. [역할별 소스 안내](../../src/README.md)에서 수정할 파일을 찾을 수 있다.

- `application/`: 실제 RuntimeWorker와 ApplicationController, RAW 재생 설정 복원
- `ui/`: MainWindow 화면과 입력 처리
- `ui/plots/`: 2D 그래프
- `ui/point_cloud/`: 실시간 점군 renderer와 카메라
- `apps/windows/`: Windows 실행 진입점
- `apps/jetson/`: Jetson/Linux Qt UI 실행 앱
- `core/acquisition/`: 계측 session, 연속 수집 worker, raw buffer pool
- `core/config/`: 설정 자료형, 파일 읽기, 검증과 변경 정책
- `core/runtime/`: 상태, 중단 요청, 스레드와 telemetry
- `core/devices/`: 장치 공통 인터페이스와 digitizer 지원 사양
- `core/types/`: 프레임 자료형과 스캔 좌표
- `core/diagnostics/`: 로그와 버전 정보
- `drivers/`: Alazar, MCU, EDFA, serial, simulator/replay adapter
- `drivers/alazar/`: Windows/Jetson 공통 AlazarTech adapter와 OS별 SDK wrapper
- `drivers/edfa/`: EDFA optional driver, output on/off, optical output setting, simulator
- `drivers/mcu/`: STM32 waveform command/ACK protocol과 controller
- `drivers/serial/`: Win32 COM과 Jetson/Linux tty 공통 transport
- `drivers/simulator/`: 장비 없는 full-period acquisition과 optional device simulator
- `network/`: UDP point packet codec and asynchronous sender service
- `processing/`: GPU FFT, CPU FFT, peak detection, distance/velocity
- `processing/cpu/`: active FFTW implementation
- `processing/cuda/`: active CUDA/cuFFT implementation compiled from `.cu`
- `storage/`: raw/point writer, 비동기 저장과 processing history
- `drivers/replay/`: 저장된 raw를 digitizer interface로 재생
- `firmware/mcu/FMCW_H750_GeckoMEMS/`는 H750 v5의 GECKO·WAVEFORM 통합 펌웨어와 Python 도구를 담는다.
- `firmware/mcu/FMCW_LiDAR_MCU/`는 기존 H750 파형 재생 프로젝트다.
- `firmware/mcu/FMCW_F411_GeckoMEMS/`와 `firmware/mcu/FMCW_G474_GeckoMEMS/`는 각각 F411, G474용 Polygon 프로젝트다.

### `tests/`

FFT 비교, 설정 검증, 저장 포맷, replay, UDP 수신기, MCU protocol, EDFA optional-device 테스트를 둔다.

`support/config_prototypes/`의 ConfigManager/OperationController와
`support/point_cloud_replay/`의 PCD reader는 테스트에만 연결한다. 기본 앱에는 링크하지 않는다.
미사용 CenterPoint 소스와 관련 테스트는 `legacy/centerpoint_reference/`에 보존한다.

## Current Rule

제품 코드는 `src/`의 역할에 맞는 폴더에 만들고, 테스트 전용 코드는 `tests/`에 둔다.

기존 코드는 `legacy/`에서 바로 수정하지 말고, 필요한 파일을 `src/` 아래 역할에 맞게 옮겨서 정리한다.

`legacy/` paths must not appear in active CMake source lists, includes, or runtime calls.
