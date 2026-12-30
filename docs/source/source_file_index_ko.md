# 기본 FMCW 소스 파일별 역할 목록

[처음 읽는 설명서](source_guide_ko.md) · [짧은 소스 지도](../../src/README.md)

기준: 2026-09-22 정리 이후 기본 작업 공간. **`src/` 파일 734개**를 각각 설명합니다.

파일명은 클릭하면 해당 소스로 이동합니다. `Ctrl+F`로 파일명이나 역할을 찾을 수 있습니다.
제품 코드와 MCU 코드, ST/ARM 제공 코드를 구분했습니다. 제공 파일의 존재가 실제 기능 사용을 뜻하지는 않습니다.
Git 대상 소스를 기준으로 하며 삭제된 옛 경로·빌드 산출물·개인 indexer 설정은 제외합니다.

| 분류 | 파일 수 |
|---|---:|
| ARM/ST 제공 CMSIS | 114 |
| Gecko MCU 설정/테스트 | 116 |
| MCU 배선 자료 | 4 |
| MCU 설정/문서 | 11 |
| MCU 시작 코드 | 4 |
| MCU 프로젝트 코드 | 121 |
| PC/Jetson 제품 코드 | 105 |
| ST 제공 HAL/LL | 240 |
| 빌드 설정 | 1 |
| 시작 화면 리소스 | 3 |
| 안내 문서 | 1 |
| 제공 코드의 라이선스 | 14 |

## 폴더 바로가기

- [src](#folder-1)
- [src/application](#folder-2)
- [src/apps/jetson](#folder-3)
- [src/apps/windows](#folder-4)
- [src/core/acquisition](#folder-5)
- [src/core/config](#folder-6)
- [src/core/devices](#folder-7)
- [src/core/diagnostics](#folder-8)
- [src/core/runtime](#folder-9)
- [src/core/types](#folder-10)
- [src/drivers](#folder-11)
- [src/drivers/alazar](#folder-12)
- [src/drivers/edfa](#folder-13)
- [src/drivers/mcu](#folder-14)
- [src/drivers/replay](#folder-15)
- [src/drivers/serial](#folder-16)
- [src/drivers/simulator](#folder-17)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS](#folder-18)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/.settings](#folder-19)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc](#folder-20)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src](#folder-21)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Startup](#folder-22)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS](#folder-23)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx](#folder-24)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx/Include](#folder-25)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include](#folder-26)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver](#folder-27)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc](#folder-28)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/Legacy](#folder-29)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src](#folder-30)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/diagnostics/vref_compare](#folder-31)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/docs](#folder-32)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/tests](#folder-33)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/support](#folder-34)
- [src/firmware/mcu/FMCW_F411_GeckoMEMS/tools](#folder-35)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS](#folder-36)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS/.settings](#folder-37)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc](#folder-38)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src](#folder-39)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Startup](#folder-40)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS](#folder-41)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32G4xx](#folder-42)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32G4xx/Include](#folder-43)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include](#folder-44)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver](#folder-45)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc](#folder-46)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/Legacy](#folder-47)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src](#folder-48)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS/docs](#folder-49)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS/tests](#folder-50)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/support](#folder-51)
- [src/firmware/mcu/FMCW_G474_GeckoMEMS/tools](#folder-52)
- [src/firmware/mcu/FMCW_H750_GeckoMEMS](#folder-53)
- [src/firmware/mcu/FMCW_H750_GeckoMEMS/.settings](#folder-54)
- [src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc](#folder-55)
- [src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src](#folder-56)
- [src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Startup](#folder-57)
- [src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS](#folder-58)
- [src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32H7xx](#folder-59)
- [src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32H7xx/Include](#folder-60)
- [src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include](#folder-61)
- [src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver](#folder-62)
- [src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc](#folder-63)
- [src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/Legacy](#folder-64)
- [src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src](#folder-65)
- [src/firmware/mcu/FMCW_H750_GeckoMEMS/tests](#folder-66)
- [src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/support](#folder-67)
- [src/firmware/mcu/FMCW_H750_GeckoMEMS/tools](#folder-68)
- [src/firmware/mcu/FMCW_LiDAR_MCU](#folder-69)
- [src/firmware/mcu/FMCW_LiDAR_MCU/.settings](#folder-70)
- [src/firmware/mcu/FMCW_LiDAR_MCU/Core/Inc](#folder-71)
- [src/firmware/mcu/FMCW_LiDAR_MCU/Core/Src](#folder-72)
- [src/firmware/mcu/FMCW_LiDAR_MCU/Core/Startup](#folder-73)
- [src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS](#folder-74)
- [src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Device/ST/STM32H7xx](#folder-75)
- [src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Device/ST/STM32H7xx/Include](#folder-76)
- [src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include](#folder-77)
- [src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver](#folder-78)
- [src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc](#folder-79)
- [src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/Legacy](#folder-80)
- [src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src](#folder-81)
- [src/firmware/mcu/docs](#folder-82)
- [src/network](#folder-83)
- [src/processing](#folder-84)
- [src/processing/cpu](#folder-85)
- [src/processing/cuda](#folder-86)
- [src/storage](#folder-87)
- [src/ui](#folder-88)
- [src/ui/plots](#folder-89)
- [src/ui/point_cloud](#folder-90)
- [src/ui/resources](#folder-91)

<a id="folder-1"></a>
## `src/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [CMakeLists.txt](../../src/CMakeLists.txt) | 빌드 설정 | 제품 소스 목록, core·Qt·실행 target과 SDK·FFTW·CUDA 연결 |
| [README.md](../../src/README.md) | 안내 문서 | 역할별 소스 위치를 빠르게 찾는 지도와 상세 안내서 링크 |

<a id="folder-2"></a>
## `src/application/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [application_controller.cpp](../../src/application/application_controller.cpp) | PC/Jetson 제품 코드 | 화면의 실행 요청을 worker에 전달하고 장치·계측·처리·저장 연결, 시작·정지 및 상태·결과 전달을 조정 · C++ 구현 |
| [application_controller.h](../../src/application/application_controller.h) | PC/Jetson 제품 코드 | 화면의 실행 요청을 worker에 전달하고 장치·계측·처리·저장 연결, 시작·정지 및 상태·결과 전달을 조정 · 헤더: 선언·자료형·상수/inline 코드 |
| [replay_setup_loader.cpp](../../src/application/replay_setup_loader.cpp) | PC/Jetson 제품 코드 | RAW에 기록된 설정을 읽어 재생 준비에 사용하고 재생 경로 변경 여부를 확인 · C++ 구현 |
| [replay_setup_loader.h](../../src/application/replay_setup_loader.h) | PC/Jetson 제품 코드 | RAW에 기록된 설정을 읽어 재생 준비에 사용하고 재생 경로 변경 여부를 확인 · 헤더: 선언·자료형·상수/inline 코드 |
| [startup_coordinator.cpp](../../src/application/startup_coordinator.cpp) | PC/Jetson 제품 코드 | KOPTI 로딩창 표시, 별도 thread의 SDK 초기 조회, 최초 FFT 설정 완료 후 메인 창 표시 · C++ 구현 |
| [startup_coordinator.h](../../src/application/startup_coordinator.h) | PC/Jetson 제품 코드 | KOPTI 로딩창 표시, 별도 thread의 SDK 초기 조회, 최초 FFT 설정 완료 후 메인 창 표시 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-3"></a>
## `src/apps/jetson/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [main.cpp](../../src/apps/jetson/main.cpp) | PC/Jetson 제품 코드 | Jetson Qt 앱 시작, MainWindow 생성, 명령행 옵션 처리 · C++ 구현 |

<a id="folder-4"></a>
## `src/apps/windows/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [main.cpp](../../src/apps/windows/main.cpp) | PC/Jetson 제품 코드 | Windows Qt 앱 시작, MainWindow 생성, 명령행 옵션 처리 · C++ 구현 |

<a id="folder-5"></a>
## `src/core/acquisition/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [acquisition_session.cpp](../../src/core/acquisition/acquisition_session.cpp) | PC/Jetson 제품 코드 | digitizer·MCU·EDFA의 계측 설정·연결·준비·트리거·데이터 수신·정지 관리 · C++ 구현 |
| [acquisition_session.h](../../src/core/acquisition/acquisition_session.h) | PC/Jetson 제품 코드 | digitizer·MCU·EDFA의 계측 설정·연결·준비·트리거·데이터 수신·정지 관리 · 헤더: 선언·자료형·상수/inline 코드 |
| [continuous_acquisition_worker.cpp](../../src/core/acquisition/continuous_acquisition_worker.cpp) | PC/Jetson 제품 코드 | 별도 worker에서 연속 수집하고 RAW 배치를 전달하며 중단·종료 상태 관리 · C++ 구현 |
| [continuous_acquisition_worker.h](../../src/core/acquisition/continuous_acquisition_worker.h) | PC/Jetson 제품 코드 | 별도 worker에서 연속 수집하고 RAW 배치를 전달하며 중단·종료 상태 관리 · 헤더: 선언·자료형·상수/inline 코드 |
| [raw_frame_batch_pool.cpp](../../src/core/acquisition/raw_frame_batch_pool.cpp) | PC/Jetson 제품 코드 | RAW 배치를 담을 메모리 버퍼의 재사용 관리 · C++ 구현 |
| [raw_frame_batch_pool.h](../../src/core/acquisition/raw_frame_batch_pool.h) | PC/Jetson 제품 코드 | RAW 배치를 담을 메모리 버퍼의 재사용 관리 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-6"></a>
## `src/core/config/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [config_document.cpp](../../src/core/config/config_document.cpp) | PC/Jetson 제품 코드 | 프로젝트 설정 YAML 파싱, 항목 조회·병합 및 YAML/JSON 직렬화 · C++ 구현 |
| [config_document.h](../../src/core/config/config_document.h) | PC/Jetson 제품 코드 | 프로젝트 설정 YAML 파싱, 항목 조회·병합 및 YAML/JSON 직렬화 · 헤더: 선언·자료형·상수/inline 코드 |
| [config_policy.cpp](../../src/core/config/config_policy.cpp) | PC/Jetson 제품 코드 | 초기 설계의 항목별 변경 정책표. 현재 GUI 동작 허용 여부는 RuntimeWorker도 확인 · C++ 구현 |
| [config_policy.h](../../src/core/config/config_policy.h) | PC/Jetson 제품 코드 | 초기 설계의 항목별 변경 정책표. 현재 GUI 동작 허용 여부는 RuntimeWorker도 확인 · 헤더: 선언·자료형·상수/inline 코드 |
| [config_profile.cpp](../../src/core/config/config_profile.cpp) | PC/Jetson 제품 코드 | 설정 문서와 SystemConfig 변환, 계층별 설정 읽기, 프로필·스냅샷 저장 · C++ 구현 |
| [config_profile.h](../../src/core/config/config_profile.h) | PC/Jetson 제품 코드 | 설정 문서와 SystemConfig 변환, 계층별 설정 읽기, 프로필·스냅샷 저장 · 헤더: 선언·자료형·상수/inline 코드 |
| [config_types.cpp](../../src/core/config/config_types.cpp) | PC/Jetson 제품 코드 | 계측·처리·저장 등의 설정 자료형과 enum/문자열 변환 · C++ 구현 |
| [config_types.h](../../src/core/config/config_types.h) | PC/Jetson 제품 코드 | 계측·처리·저장 등의 설정 자료형과 enum/문자열 변환 · 헤더: 선언·자료형·상수/inline 코드 |
| [config_validation.cpp](../../src/core/config/config_validation.cpp) | PC/Jetson 제품 코드 | 설정의 값 범위·지원 사양·항목 조합 검증과 오류·경고 반환 · C++ 구현 |
| [config_validation.h](../../src/core/config/config_validation.h) | PC/Jetson 제품 코드 | 설정의 값 범위·지원 사양·항목 조합 검증과 오류·경고 반환 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-7"></a>
## `src/core/devices/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [device_interfaces.h](../../src/core/devices/device_interfaces.h) | PC/Jetson 제품 코드 | 계측기·MCU·EDFA·UDP의 공통 호출 인터페이스와 장치 상태·파형 자료형 · 헤더: 선언·자료형·상수/inline 코드 |
| [digitizer_capabilities.cpp](../../src/core/devices/digitizer_capabilities.cpp) | PC/Jetson 제품 코드 | Alazar 보드별 지원 사양과 샘플링 속도·레코드 길이·입력 범위 등 검사 · C++ 구현 |
| [digitizer_capabilities.h](../../src/core/devices/digitizer_capabilities.h) | PC/Jetson 제품 코드 | Alazar 보드별 지원 사양과 샘플링 속도·레코드 길이·입력 범위 등 검사 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-8"></a>
## `src/core/diagnostics/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [app_version.cpp](../../src/core/diagnostics/app_version.cpp) | PC/Jetson 제품 코드 | 프로그램 버전 정보와 표시용 버전 문자열 · C++ 구현 |
| [app_version.h](../../src/core/diagnostics/app_version.h) | PC/Jetson 제품 코드 | 프로그램 버전 정보와 표시용 버전 문자열 · 헤더: 선언·자료형·상수/inline 코드 |
| [logging.cpp](../../src/core/diagnostics/logging.cpp) | PC/Jetson 제품 코드 | 로그 수준·항목·메모리 저장과 시간·문자열 표시 · C++ 구현 |
| [logging.h](../../src/core/diagnostics/logging.h) | PC/Jetson 제품 코드 | 로그 수준·항목·메모리 저장과 시간·문자열 표시 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-9"></a>
## `src/core/runtime/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [cancellation.h](../../src/core/runtime/cancellation.h) | PC/Jetson 제품 코드 | 작업 취소 여부를 전달·확인하는 callback 형식과 inline 함수 · 헤더: 선언·자료형·상수/inline 코드 |
| [realtime_thread.cpp](../../src/core/runtime/realtime_thread.cpp) | PC/Jetson 제품 코드 | 처리 스레드와 프로세스의 우선순위 설정을 위한 플랫폼별 지원 · C++ 구현 |
| [realtime_thread.h](../../src/core/runtime/realtime_thread.h) | PC/Jetson 제품 코드 | 처리 스레드와 프로세스의 우선순위 설정을 위한 플랫폼별 지원 · 헤더: 선언·자료형·상수/inline 코드 |
| [stop_result.h](../../src/core/runtime/stop_result.h) | PC/Jetson 제품 코드 | 정지 단계별 오류를 수집하고 성공 여부·오류 요약 반환 · 헤더: 선언·자료형·상수/inline 코드 |
| [system_state.cpp](../../src/core/runtime/system_state.cpp) | PC/Jetson 제품 코드 | 동작 상태, 상태 전환 허용 여부와 상태 문자열 표현 · C++ 구현 |
| [system_state.h](../../src/core/runtime/system_state.h) | PC/Jetson 제품 코드 | 동작 상태, 상태 전환 허용 여부와 상태 문자열 표현 · 헤더: 선언·자료형·상수/inline 코드 |
| [system_telemetry.h](../../src/core/runtime/system_telemetry.h) | PC/Jetson 제품 코드 | 계측 설정·연결·실행 상태와 digitizer·MCU·EDFA 상태를 묶는 자료형 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-10"></a>
## `src/core/types/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [frame_types.h](../../src/core/types/frame_types.h) | PC/Jetson 제품 코드 | 샘플 버퍼, RAW 프레임·배치, 스캔 위치, 피크와 처리 결과·XYZ 점의 공통 자료형 · 헤더: 선언·자료형·상수/inline 코드 |
| [scan_trajectory.cpp](../../src/core/types/scan_trajectory.cpp) | PC/Jetson 제품 코드 | 스캔 raster 위치 계산, 생성 데이터의 위치 기록과 RAW 재생 위치 정렬 · C++ 구현 |
| [scan_trajectory.h](../../src/core/types/scan_trajectory.h) | PC/Jetson 제품 코드 | 스캔 raster 위치 계산, 생성 데이터의 위치 기록과 RAW 재생 위치 정렬 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-11"></a>
## `src/drivers/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [runtime_adapter_factory.cpp](../../src/drivers/runtime_adapter_factory.cpp) | PC/Jetson 제품 코드 | 입력 종류에 맞는 digitizer 생성. MCU·EDFA는 별도 프로필 모드를 따르는 serial controller로 연결 · C++ 구현 |
| [runtime_adapter_factory.h](../../src/drivers/runtime_adapter_factory.h) | PC/Jetson 제품 코드 | 입력 종류에 맞는 digitizer 생성. MCU·EDFA는 별도 프로필 모드를 따르는 serial controller로 연결 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-12"></a>
## `src/drivers/alazar/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [alazar_digitizer.cpp](../../src/drivers/alazar/alazar_digitizer.cpp) | PC/Jetson 제품 코드 | ATS-SDK 보드 검색·설정·DMA 수집, 수신 대기/중단 직렬화와 소비자 버퍼 수명 관리 · C++ 구현 |
| [alazar_digitizer.h](../../src/drivers/alazar/alazar_digitizer.h) | PC/Jetson 제품 코드 | ATS-SDK 보드 검색·설정·DMA 수집, 수신 대기/중단 직렬화와 소비자 버퍼 수명 관리 · 헤더: 선언·자료형·상수/inline 코드 |
| [alazar_sample_conversion.cpp](../../src/drivers/alazar/alazar_sample_conversion.cpp) | PC/Jetson 제품 코드 | Alazar left-aligned ADC 샘플을 signed 16-bit 표현으로 변환 · C++ 구현 |
| [alazar_sample_conversion.h](../../src/drivers/alazar/alazar_sample_conversion.h) | PC/Jetson 제품 코드 | Alazar left-aligned ADC 샘플을 signed 16-bit 표현으로 변환 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-13"></a>
## `src/drivers/edfa/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [edfa_protocol.cpp](../../src/drivers/edfa/edfa_protocol.cpp) | PC/Jetson 제품 코드 | EDFA 명령 packet 생성과 상태·출력·모드·활성화 응답 해석 · C++ 구현 |
| [edfa_protocol.h](../../src/drivers/edfa/edfa_protocol.h) | PC/Jetson 제품 코드 | EDFA 명령 packet 생성과 상태·출력·모드·활성화 응답 해석 · 헤더: 선언·자료형·상수/inline 코드 |
| [edfa_serial_controller.cpp](../../src/drivers/edfa/edfa_serial_controller.cpp) | PC/Jetson 제품 코드 | EDFA 시리얼 연결과 명령 왕복, 출력 설정·상태 관리 · C++ 구현 |
| [edfa_serial_controller.h](../../src/drivers/edfa/edfa_serial_controller.h) | PC/Jetson 제품 코드 | EDFA 시리얼 연결과 명령 왕복, 출력 설정·상태 관리 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-14"></a>
## `src/drivers/mcu/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [mcu_protocol.cpp](../../src/drivers/mcu/mcu_protocol.cpp) | PC/Jetson 제품 코드 | 파형 구성·XYM 파일 읽기, MCU 명령 생성과 ACK/오류 응답 해석 · C++ 구현 |
| [mcu_protocol.h](../../src/drivers/mcu/mcu_protocol.h) | PC/Jetson 제품 코드 | 파형 구성·XYM 파일 읽기, MCU 명령 생성과 ACK/오류 응답 해석 · 헤더: 선언·자료형·상수/inline 코드 |
| [mcu_serial_controller.cpp](../../src/drivers/mcu/mcu_serial_controller.cpp) | PC/Jetson 제품 코드 | H750 v5 WAVEFORM과 구형 H750 연결, 파형 업로드·재생·정지와 오류 감시 · C++ 구현 |
| [mcu_serial_controller.h](../../src/drivers/mcu/mcu_serial_controller.h) | PC/Jetson 제품 코드 | H750 v5 WAVEFORM과 구형 H750 연결, 파형 업로드·재생·정지와 오류 감시 · 헤더: 선언·자료형·상수/inline 코드 |
| [polygon_mcu_protocol.cpp](../../src/drivers/mcu/polygon_mcu_protocol.cpp) | PC/Jetson 제품 코드 | H750 v5·G474·F411의 STATUS 응답을 해석하고 모드·스캔 프로파일·상태·지연값을 검증 · C++ 구현 |
| [polygon_mcu_protocol.h](../../src/drivers/mcu/polygon_mcu_protocol.h) | PC/Jetson 제품 코드 | H750 v5·G474·F411의 STATUS 응답을 해석하고 모드·스캔 프로파일·상태·지연값을 검증 · 헤더: 선언·자료형·상수/inline 코드 |
| [polygon_mcu_serial_controller.cpp](../../src/drivers/mcu/polygon_mcu_serial_controller.cpp) | PC/Jetson 제품 코드 | Polygon MCU의 UART 연결·SOS 지연 설정·START/STOP·상태 조회·오류 해제. MEMS 파형 업로드와 분리 · C++ 구현 |
| [polygon_mcu_serial_controller.h](../../src/drivers/mcu/polygon_mcu_serial_controller.h) | PC/Jetson 제품 코드 | Polygon MCU의 UART 연결·SOS 지연 설정·START/STOP·상태 조회·오류 해제. MEMS 파형 업로드와 분리 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-15"></a>
## `src/drivers/replay/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [replay_digitizer.cpp](../../src/drivers/replay/replay_digitizer.cpp) | PC/Jetson 제품 코드 | RAW 파일을 읽어 IDigitizer 공통 인터페이스로 데이터를 공급 · C++ 구현 |
| [replay_digitizer.h](../../src/drivers/replay/replay_digitizer.h) | PC/Jetson 제품 코드 | RAW 파일을 읽어 IDigitizer 공통 인터페이스로 데이터를 공급 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-16"></a>
## `src/drivers/serial/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [serial_transport.cpp](../../src/drivers/serial/serial_transport.cpp) | PC/Jetson 제품 코드 | Windows COM/Linux tty 열기·읽기·쓰기·종료와 포트 조회 · C++ 구현 |
| [serial_transport.h](../../src/drivers/serial/serial_transport.h) | PC/Jetson 제품 코드 | Windows COM/Linux tty 열기·읽기·쓰기·종료와 포트 조회 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-17"></a>
## `src/drivers/simulator/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [fake_digitizer.cpp](../../src/drivers/simulator/fake_digitizer.cpp) | PC/Jetson 제품 코드 | 계측기 없이 사용하는 모의 측정 데이터 생성 · C++ 구현 |
| [fake_digitizer.h](../../src/drivers/simulator/fake_digitizer.h) | PC/Jetson 제품 코드 | 계측기 없이 사용하는 모의 측정 데이터 생성 · 헤더: 선언·자료형·상수/inline 코드 |
| [fake_edfa.cpp](../../src/drivers/simulator/fake_edfa.cpp) | PC/Jetson 제품 코드 | EDFA 상태·출력 제어를 모의 구현. 실제 runtime 선택은 adapter factory와 controller 설정 참조 · C++ 구현 |
| [fake_edfa.h](../../src/drivers/simulator/fake_edfa.h) | PC/Jetson 제품 코드 | EDFA 상태·출력 제어를 모의 구현. 실제 runtime 선택은 adapter factory와 controller 설정 참조 · 헤더: 선언·자료형·상수/inline 코드 |
| [fake_mcu.cpp](../../src/drivers/simulator/fake_mcu.cpp) | PC/Jetson 제품 코드 | MCU 상태·파형 제어를 모의 구현. 실제 runtime 선택은 adapter factory와 controller 설정 참조 · C++ 구현 |
| [fake_mcu.h](../../src/drivers/simulator/fake_mcu.h) | PC/Jetson 제품 코드 | MCU 상태·파형 제어를 모의 구현. 실제 runtime 선택은 adapter factory와 controller 설정 참조 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-18"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [.cproject](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/.cproject) | Gecko MCU 설정/테스트 | CubeIDE compiler·linker·빌드 구성 |
| [.gitignore](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/.gitignore) | Gecko MCU 설정/테스트 | F411 빌드 산출물·Python cache·IDE 개인 설정의 Git 제외 규칙 |
| [.mxproject](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/.mxproject) | Gecko MCU 설정/테스트 | CubeMX 생성 프로젝트 메타데이터 |
| [.project](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/.project) | Gecko MCU 설정/테스트 | CubeIDE 프로젝트 등록 |
| [CMakeLists.txt](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/CMakeLists.txt) | Gecko MCU 설정/테스트 | F411 fast/slow·MEMS 단독 호스트 테스트와 Arm firmware 빌드 구성 |
| [FMCW_F411_GeckoMEMS Debug.launch](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/FMCW_F411_GeckoMEMS%20Debug.launch) | Gecko MCU 설정/테스트 | CubeIDE F411 ST-LINK 디버그 실행 구성 |
| [FMCW_F411_GeckoMEMS.ioc](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/FMCW_F411_GeckoMEMS.ioc) | Gecko MCU 설정/테스트 | WeAct F411 CubeMX 핀·96 MHz 클록·주변장치 설정 |
| [README.md](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/README.md) | Gecko MCU 설정/테스트 | WeAct F411 프로젝트 열기·기록·UART·fast/slow 운전 및 테스트 안내 |
| [STM32F411CEUX_FLASH.ld](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/STM32F411CEUX_FLASH.ld) | Gecko MCU 설정/테스트 | F411 512 KiB Flash·128 KiB RAM 코드·데이터 배치 |
| [STM32F411CEUX_RAM.ld](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/STM32F411CEUX_RAM.ld) | Gecko MCU 설정/테스트 | F411 RAM 실행 메모리 배치 |
| [build.ps1](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/build.ps1) | Gecko MCU 설정/테스트 | F411 fast/slow 프로파일의 호스트 테스트·Arm 빌드 도구 |

<a id="folder-19"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/.settings/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [org.eclipse.core.resources.prefs](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/.settings/org.eclipse.core.resources.prefs) | Gecko MCU 설정/테스트 | IDE 리소스 인코딩 설정 |
| [stm32cubeide.project.prefs](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/.settings/stm32cubeide.project.prefs) | Gecko MCU 설정/테스트 | CubeIDE 프로젝트 설정 |

<a id="folder-20"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [app.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/app.h) | MCU 프로젝트 코드 | UART 명령·STATUS 응답과 스캔 상태를 연결하는 주 루프 · 헤더: 선언·자료형·상수/inline 코드 |
| [board_f411.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/board_f411.h) | MCU 프로젝트 코드 | Gecko·SOS·B-trigger와 MEMS DAC·DMA·램프를 WeAct F411 GPIO·타이머에 연결 · 헤더: 선언·자료형·상수/inline 코드 |
| [board_profile.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/board_profile.h) | MCU 프로젝트 코드 | 24개 Y 위치, 25 SOS 슬롯, 속도·지연·전원 제어 프로파일 · 헤더: 선언·자료형·상수/inline 코드 |
| [console_queue.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/console_queue.h) | MCU 프로젝트 코드 | UART 비동기 송수신 큐와 수신 오류 복구 · 헤더: 선언·자료형·상수/inline 코드 |
| [dma.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/dma.h) | MCU 프로젝트 코드 | SPI1 24-bit DAC 전송용 DMA2 Stream3·Channel3 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [gpio.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/gpio.h) | MCU 프로젝트 코드 | CubeMX 생성 GPIO 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [iwdg.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/iwdg.h) | MCU 프로젝트 코드 | 독립 watchdog 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [main.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/main.h) | MCU 프로젝트 코드 | F411 보드·96 MHz 클록·주변장치 초기화 후 App_Init/App_Poll 실행 · 헤더: 선언·자료형·상수/inline 코드 |
| [scan_commands.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/scan_commands.h) | MCU 프로젝트 코드 | DELAY 명령과 절대값·상대값 파싱 · 헤더: 선언·자료형·상수/inline 코드 |
| [scan_controller.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/scan_controller.h) | MCU 프로젝트 코드 | 시작·속도 대기·SOS 동기·라인 진행·정지·오류 상태 제어 · 헤더: 선언·자료형·상수/inline 코드 |
| [spi.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/spi.h) | MCU 프로젝트 코드 | MEMS DAC용 SPI 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_conf.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/stm32f4xx_hal_conf.h) | MCU 프로젝트 코드 | 사용할 F4 HAL 모듈과 25 MHz HSE 등 보드 상수 설정 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_it.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/stm32f4xx_it.h) | MCU 프로젝트 코드 | F4 UART·SOS·감시·MEMS 램프 interrupt 연결 · 헤더: 선언·자료형·상수/inline 코드 |
| [tim.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/tim.h) | MCU 프로젝트 코드 | 기준 PWM·SOS/B-trigger·FCLK·1 us 시각·감시·50 us 램프 타이머 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [uart_console.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/uart_console.h) | MCU 프로젝트 코드 | USART1 명령 수신·응답 전송과 UART 오류 처리 · 헤더: 선언·자료형·상수/inline 코드 |
| [usart.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/usart.h) | MCU 프로젝트 코드 | PA9/PA10 USART1 115200 8-N-1 초기화 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-21"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [app.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/app.c) | MCU 프로젝트 코드 | UART 명령·STATUS 응답과 스캔 상태를 연결하는 주 루프 · C 구현 |
| [board_f411.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/board_f411.c) | MCU 프로젝트 코드 | Gecko·SOS·B-trigger와 MEMS DAC·DMA·램프를 WeAct F411 GPIO·타이머에 연결 · C 구현 |
| [board_profile.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/board_profile.c) | MCU 프로젝트 코드 | 24개 Y 위치, 25 SOS 슬롯, 속도·지연·전원 제어 프로파일 · C 구현 |
| [console_queue.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/console_queue.c) | MCU 프로젝트 코드 | UART 비동기 송수신 큐와 수신 오류 복구 · C 구현 |
| [dma.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/dma.c) | MCU 프로젝트 코드 | SPI1 24-bit DAC 전송용 DMA2 Stream3·Channel3 초기화 · C 구현 |
| [gpio.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/gpio.c) | MCU 프로젝트 코드 | CubeMX 생성 GPIO 초기화 · C 구현 |
| [iwdg.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/iwdg.c) | MCU 프로젝트 코드 | 독립 watchdog 초기화 · C 구현 |
| [main.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/main.c) | MCU 프로젝트 코드 | F411 보드·96 MHz 클록·주변장치 초기화 후 App_Init/App_Poll 실행 · C 구현 |
| [scan_commands.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/scan_commands.c) | MCU 프로젝트 코드 | DELAY 명령과 절대값·상대값 파싱 · C 구현 |
| [scan_controller.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/scan_controller.c) | MCU 프로젝트 코드 | 시작·속도 대기·SOS 동기·라인 진행·정지·오류 상태 제어 · C 구현 |
| [spi.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/spi.c) | MCU 프로젝트 코드 | MEMS DAC용 SPI 초기화 · C 구현 |
| [stm32f4xx_hal_msp.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/stm32f4xx_hal_msp.c) | MCU 프로젝트 코드 | F4 주변장치의 핀·클록·interrupt 초기화 연결 · C 구현 |
| [stm32f4xx_it.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/stm32f4xx_it.c) | MCU 프로젝트 코드 | F4 UART·SOS·감시·MEMS 램프 interrupt 연결 · C 구현 |
| [syscalls.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/syscalls.c) | MCU 프로젝트 코드 | C runtime 시스템 함수 연결 · C 구현 |
| [sysmem.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/sysmem.c) | MCU 프로젝트 코드 | C runtime heap 메모리 지원 · C 구현 |
| [system_stm32f4xx.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/system_stm32f4xx.c) | MCU 프로젝트 코드 | F411 시스템 초기화와 클록 정보 · C 구현 |
| [tim.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/tim.c) | MCU 프로젝트 코드 | 기준 PWM·SOS/B-trigger·FCLK·1 us 시각·감시·50 us 램프 타이머 초기화 · C 구현 |
| [uart_console.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/uart_console.c) | MCU 프로젝트 코드 | USART1 명령 수신·응답 전송과 UART 오류 처리 · C 구현 |
| [usart.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/usart.c) | MCU 프로젝트 코드 | PA9/PA10 USART1 115200 8-N-1 초기화 · C 구현 |

<a id="folder-22"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Startup/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [startup_stm32f411ceux.s](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Startup/startup_stm32f411ceux.s) | MCU 시작 코드 | 리셋 후 실행 시작과 STM32F411 interrupt vector 정의 |

<a id="folder-23"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-24"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.md](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx/LICENSE.md) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |
| [LICENSE.txt](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-25"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx/Include/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32f411xe.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx/Include/stm32f411xe.h) | ARM/ST 제공 CMSIS | STM32F411xE register·주변장치·interrupt 정의 · 헤더 |
| [stm32f4xx.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx/Include/stm32f4xx.h) | ARM/ST 제공 CMSIS | STM32F4 장치 정의와 HAL 연결 · 헤더 |
| [system_stm32f4xx.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx/Include/system_stm32f4xx.h) | ARM/ST 제공 CMSIS | F4 SystemInit·SystemCoreClock 선언 · 헤더 |

<a id="folder-26"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [cachel1_armv7.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/cachel1_armv7.h) | ARM/ST 제공 CMSIS | Armv7 L1 cache 제어 지원 (공급 패키지에 함께 포함) · 헤더 |
| [cmsis_armcc.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/cmsis_armcc.h) | ARM/ST 제공 CMSIS | Arm Compiler용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_armclang.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/cmsis_armclang.h) | ARM/ST 제공 CMSIS | Arm Clang용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_armclang_ltm.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/cmsis_armclang_ltm.h) | ARM/ST 제공 CMSIS | Arm Clang LTM용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_compiler.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/cmsis_compiler.h) | ARM/ST 제공 CMSIS | compiler별 CMSIS 지원 헤더 선택 · 헤더 |
| [cmsis_gcc.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/cmsis_gcc.h) | ARM/ST 제공 CMSIS | GCC용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_iccarm.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/cmsis_iccarm.h) | ARM/ST 제공 CMSIS | IAR용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_version.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/cmsis_version.h) | ARM/ST 제공 CMSIS | CMSIS 버전 상수 · 헤더 |
| [core_armv81mml.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_armv81mml.h) | ARM/ST 제공 CMSIS | armv81mml CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_armv8mbl.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_armv8mbl.h) | ARM/ST 제공 CMSIS | armv8mbl CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_armv8mml.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_armv8mml.h) | ARM/ST 제공 CMSIS | armv8mml CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm0.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm0.h) | ARM/ST 제공 CMSIS | cm0 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm0plus.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm0plus.h) | ARM/ST 제공 CMSIS | cm0plus CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm1.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm1.h) | ARM/ST 제공 CMSIS | cm1 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm23.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm23.h) | ARM/ST 제공 CMSIS | cm23 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm3.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm3.h) | ARM/ST 제공 CMSIS | cm3 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm33.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm33.h) | ARM/ST 제공 CMSIS | cm33 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm35p.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm35p.h) | ARM/ST 제공 CMSIS | cm35p CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm4.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm4.h) | ARM/ST 제공 CMSIS | cm4 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm55.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm55.h) | ARM/ST 제공 CMSIS | cm55 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm7.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm7.h) | ARM/ST 제공 CMSIS | cm7 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm85.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm85.h) | ARM/ST 제공 CMSIS | cm85 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_sc000.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_sc000.h) | ARM/ST 제공 CMSIS | sc000 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_sc300.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_sc300.h) | ARM/ST 제공 CMSIS | sc300 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_starmc1.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_starmc1.h) | ARM/ST 제공 CMSIS | starmc1 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [mpu_armv7.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/mpu_armv7.h) | ARM/ST 제공 CMSIS | armv7 계열 MPU 메모리 보호 설정 지원 · 헤더 |
| [mpu_armv8.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/mpu_armv8.h) | ARM/ST 제공 CMSIS | armv8 계열 MPU 메모리 보호 설정 지원 · 헤더 |
| [pac_armv81.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/pac_armv81.h) | ARM/ST 제공 CMSIS | Armv8.1 pointer authentication 제어 지원 (공급 패키지에 함께 포함) · 헤더 |
| [pmu_armv8.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/pmu_armv8.h) | ARM/ST 제공 CMSIS | Armv8 성능 계수기 제어 지원 (공급 패키지에 함께 포함) · 헤더 |
| [tz_context.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/tz_context.h) | ARM/ST 제공 CMSIS | TrustZone context 관리 인터페이스 (공급 패키지에 함께 포함) · 헤더 |

<a id="folder-27"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.md](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/LICENSE.md) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |
| [LICENSE.txt](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-28"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32f4xx_hal.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal.h) | ST 제공 HAL/LL | HAL 공통 초기화·tick 등 기반 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_cortex.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_cortex.h) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_def.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_def.h) | ST 제공 HAL/LL | 공통 HAL 자료형·상수·매크로의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_dma.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_dma.h) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_dma_ex.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_dma_ex.h) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_exti.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_exti.h) | ST 제공 HAL/LL | 외부 interrupt/event의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_flash.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_flash.h) | ST 제공 HAL/LL | Flash 메모리의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_flash_ex.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_flash_ex.h) | ST 제공 HAL/LL | Flash 메모리의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_flash_ramfunc.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_flash_ramfunc.h) | ST 제공 HAL/LL | Flash 관련 RAM 실행 함수의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_gpio.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_gpio.h) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_gpio_ex.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_gpio_ex.h) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_iwdg.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_iwdg.h) | ST 제공 HAL/LL | 독립 watchdog의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_pwr.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_pwr.h) | ST 제공 HAL/LL | 전원 관리의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_pwr_ex.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_pwr_ex.h) | ST 제공 HAL/LL | 전원 관리의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_rcc.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_rcc.h) | ST 제공 HAL/LL | clock·reset의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_rcc_ex.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_rcc_ex.h) | ST 제공 HAL/LL | clock·reset의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_spi.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_spi.h) | ST 제공 HAL/LL | SPI 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_tim.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_tim.h) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_tim_ex.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_tim_ex.h) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_uart.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_uart.h) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_bus.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_bus.h) | ST 제공 HAL/LL | bus와 주변장치 clock의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_cortex.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_cortex.h) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_dma.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_dma.h) | ST 제공 HAL/LL | DMA 데이터 전송의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_exti.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_exti.h) | ST 제공 HAL/LL | 외부 interrupt/event의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_gpio.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_gpio.h) | ST 제공 HAL/LL | GPIO pin 입출력의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_iwdg.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_iwdg.h) | ST 제공 HAL/LL | 독립 watchdog의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_pwr.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_pwr.h) | ST 제공 HAL/LL | 전원 관리의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_rcc.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_rcc.h) | ST 제공 HAL/LL | clock·reset의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_spi.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_spi.h) | ST 제공 HAL/LL | SPI 통신의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_system.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_system.h) | ST 제공 HAL/LL | system 제어의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_tim.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_tim.h) | ST 제공 HAL/LL | timer·PWM·capture의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_usart.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_usart.h) | ST 제공 HAL/LL | USART 직렬 통신의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_utils.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_utils.h) | ST 제공 HAL/LL | 저수준 초기화·시간·clock 지원의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-29"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/Legacy/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32_hal_legacy.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/Legacy/stm32_hal_legacy.h) | ST 제공 HAL/LL | 이전 HAL 이름과의 호환 매크로·정의 |

<a id="folder-30"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32f4xx_hal.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal.c) | ST 제공 HAL/LL | HAL 공통 초기화·tick 등 기반 기능 · C 구현 |
| [stm32f4xx_hal_cortex.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_cortex.c) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 HAL API · C 구현 |
| [stm32f4xx_hal_dma.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_dma.c) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API · C 구현 |
| [stm32f4xx_hal_dma_ex.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_dma_ex.c) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API 확장 기능 · C 구현 |
| [stm32f4xx_hal_exti.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_exti.c) | ST 제공 HAL/LL | 외부 interrupt/event의 HAL API · C 구현 |
| [stm32f4xx_hal_flash.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash.c) | ST 제공 HAL/LL | Flash 메모리의 HAL API · C 구현 |
| [stm32f4xx_hal_flash_ex.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash_ex.c) | ST 제공 HAL/LL | Flash 메모리의 HAL API 확장 기능 · C 구현 |
| [stm32f4xx_hal_flash_ramfunc.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash_ramfunc.c) | ST 제공 HAL/LL | Flash 관련 RAM 실행 함수의 HAL API · C 구현 |
| [stm32f4xx_hal_gpio.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_gpio.c) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API · C 구현 |
| [stm32f4xx_hal_iwdg.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_iwdg.c) | ST 제공 HAL/LL | 독립 watchdog의 HAL API · C 구현 |
| [stm32f4xx_hal_pwr.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_pwr.c) | ST 제공 HAL/LL | 전원 관리의 HAL API · C 구현 |
| [stm32f4xx_hal_pwr_ex.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_pwr_ex.c) | ST 제공 HAL/LL | 전원 관리의 HAL API 확장 기능 · C 구현 |
| [stm32f4xx_hal_rcc.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_rcc.c) | ST 제공 HAL/LL | clock·reset의 HAL API · C 구현 |
| [stm32f4xx_hal_rcc_ex.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_rcc_ex.c) | ST 제공 HAL/LL | clock·reset의 HAL API 확장 기능 · C 구현 |
| [stm32f4xx_hal_spi.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_spi.c) | ST 제공 HAL/LL | SPI 통신의 HAL API · C 구현 |
| [stm32f4xx_hal_tim.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_tim.c) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API · C 구현 |
| [stm32f4xx_hal_tim_ex.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_tim_ex.c) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API 확장 기능 · C 구현 |
| [stm32f4xx_hal_uart.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_uart.c) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API · C 구현 |

<a id="folder-31"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/diagnostics/vref_compare/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [CMakeLists.txt](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/diagnostics/vref_compare/CMakeLists.txt) | Gecko MCU 설정/테스트 | F411 QUIET·REPEAT 진단용 호스트 테스트 빌드 설정 |
| [README_ko.md](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/diagnostics/vref_compare/README_ko.md) | Gecko MCU 설정/테스트 | 중앙 고정 상태에서 SPI 반복 전송 여부에 따른 Vref 변화를 비교하는 방법 |
| [build.py](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/diagnostics/vref_compare/build.py) | Gecko MCU 설정/테스트 | 준비한 두 진단용 소스를 검증하고 ELF·BIN·HEX 빌드 |
| [check.py](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/diagnostics/vref_compare/check.py) | Gecko MCU 설정/테스트 | Cortex-M4 모델에서 고정 바이어스, SPI 전송 횟수와 출력 활성화 순서 검증 |
| [prepare.py](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/diagnostics/vref_compare/prepare.py) | Gecko MCU 설정/테스트 | 원본을 보존하고 QUIET·REPEAT 소스 복사본과 변경 명세 생성 |
| [vref_app_test.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/diagnostics/vref_compare/vref_app_test.c) | Gecko MCU 설정/테스트 | UART 진단 식별자, Y 범위 제한, 시작·정지·오류 복구 검사 |
| [vref_sequence_test.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/diagnostics/vref_compare/vref_sequence_test.c) | Gecko MCU 설정/테스트 | Cortex-M4 모델에서 실행하는 Gecko 및 MEMS 단독 진단 시나리오 |

<a id="folder-32"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/docs/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [sos_commit_ko.md](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/docs/sos_commit_ko.md) | Gecko MCU 설정/테스트 | MEMS 다음 위치 사전 기록·SOS 출력 갱신 순서와 SPI·B-trigger 실측 방법 |
| [wiring_ko.md](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/docs/wiring_ko.md) | Gecko MCU 설정/테스트 | WeAct F411의 전원·UART·Gecko·MEMS 배선과 G474 대비 핀 변경 안내 |
| [y_range_ko.md](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/docs/y_range_ko.md) | Gecko MCU 설정/테스트 | F411 YAMP UART 명령·GUI 범위 조절과 프레임 복귀 시 적용 규약 |

<a id="folder-33"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [check_mems_sequence.py](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/check_mems_sequence.py) | Gecko MCU 설정/테스트 | MEMS SPI·Enable·filter clock·램프 이동 순서를 Cortex-M4에서 검사 |
| [check_sos_blanking.py](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/check_sos_blanking.py) | Gecko MCU 설정/테스트 | SOS 차단·재준비 타이밍 레지스터 회귀 검증 |
| [mems_only_sequence_test.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/mems_only_sequence_test.c) | Gecko MCU 설정/테스트 | 실제 F411 MEMS 단독 모드의 GPIO·DAC·내부 tick 레지스터 검사 |
| [mems_only_tests.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/mems_only_tests.c) | Gecko MCU 설정/테스트 | Gecko·SOS·B-trigger 없이 MEMS만 시작·반복·정지하는 상태 테스트 |
| [mems_sequence_test.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/mems_sequence_test.c) | Gecko MCU 설정/테스트 | 실제 MEMS 보드 코드와 상태 단계의 레지스터 검사 fixture |
| [preload_sequence_test.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/preload_sequence_test.c) | Gecko MCU 설정/테스트 | F411 DAC 사전 기록·SOS 동시 갱신·STOP 복귀와 오류 전송 검사 |
| [range_sequence_test.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/range_sequence_test.c) | Gecko MCU 설정/테스트 | 실제 F411 사전 기록·SOS·복귀 경로에서 Y 범위 변경 시점과 DAC 출력 검사 |
| [scan_controller_tests.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/scan_controller_tests.c) | Gecko MCU 설정/테스트 | 스캔 상태·프레임·지연·오류 제어 호스트 테스트 |
| [slow_mems_sequence_test.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/slow_mems_sequence_test.c) | Gecko MCU 설정/테스트 | 100 ms/슬롯·80 ms 램프의 F411 slow 프로파일 레지스터 검사 |
| [sos_blanking_test.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/sos_blanking_test.c) | Gecko MCU 설정/테스트 | SOS 차단·재준비 호스트 테스트 |
| [test_f411_gui.py](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/test_f411_gui.py) | Gecko MCU 설정/테스트 | F411 테스트 GUI의 작업 요청·상태 표시 검증 |
| [test_f411_uart.py](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/test_f411_uart.py) | Gecko MCU 설정/테스트 | F411 UART 응답·명령 큐·MEMS 단독 모드 검증 |
| [uart_console_tests.c](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/uart_console_tests.c) | Gecko MCU 설정/테스트 | UART 명령·응답·오류 복구 호스트 테스트 |

<a id="folder-34"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/support/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [main.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/support/main.h) | Gecko MCU 설정/테스트 | 호스트 보드 테스트용 HAL 선언 |
| [usart.h](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tests/support/usart.h) | Gecko MCU 설정/테스트 | 호스트 UART 테스트용 USART 선언 |

<a id="folder-35"></a>
## `src/firmware/mcu/FMCW_F411_GeckoMEMS/tools/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [f411_test.py](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tools/f411_test.py) | Gecko MCU 설정/테스트 | F411 UART 테스트 GUI·CLI와 가상 MCU 실행 |
| [f411_uart.py](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tools/f411_uart.py) | Gecko MCU 설정/테스트 | F411 UART 명령·상태 해석, 연결과 가상 MCU·MEMS 단독 모드 |
| [requirements.txt](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tools/requirements.txt) | Gecko MCU 설정/테스트 | Python UART 테스트 프로그램의 의존성 |
| [run_test_gui.cmd](../../src/firmware/mcu/FMCW_F411_GeckoMEMS/tools/run_test_gui.cmd) | Gecko MCU 설정/테스트 | F411 UART 테스트 GUI 실행 |

<a id="folder-36"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [.cproject](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/.cproject) | Gecko MCU 설정/테스트 | CubeIDE compiler·linker·빌드 구성 |
| [.mxproject](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/.mxproject) | Gecko MCU 설정/테스트 | CubeMX 생성 프로젝트 메타데이터 |
| [.project](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/.project) | Gecko MCU 설정/테스트 | CubeIDE 프로젝트 등록 |
| [CMakeLists.txt](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/CMakeLists.txt) | Gecko MCU 설정/테스트 | 호스트 스캔 상태 테스트와 Arm firmware 빌드 구성 |
| [FMCW_G474_GeckoMEMS Debug.cfg](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/FMCW_G474_GeckoMEMS%20Debug.cfg) | Gecko MCU 설정/테스트 | G474 디버거 연결 설정 |
| [FMCW_G474_GeckoMEMS Debug.launch](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/FMCW_G474_GeckoMEMS%20Debug.launch) | Gecko MCU 설정/테스트 | CubeIDE G474 디버그 실행 구성 |
| [FMCW_G474_GeckoMEMS.ioc](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/FMCW_G474_GeckoMEMS.ioc) | Gecko MCU 설정/테스트 | G474 CubeMX 핀·클록·주변장치 설정 |
| [README.md](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/README.md) | Gecko MCU 설정/테스트 | Gecko MCU 핀·타이밍·UART·테스트 프로그램 사용 안내 |
| [STM32G474CEUX_FLASH.ld](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/STM32G474CEUX_FLASH.ld) | Gecko MCU 설정/테스트 | G474 Flash 코드·데이터 메모리 배치 |
| [STM32G474CEUX_RAM.ld](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/STM32G474CEUX_RAM.ld) | Gecko MCU 설정/테스트 | G474 RAM 실행 메모리 배치 |
| [build.ps1](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/build.ps1) | Gecko MCU 설정/테스트 | G474 호스트 테스트·Arm 빌드를 실행하는 PowerShell 도구 |

<a id="folder-37"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/.settings/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [org.eclipse.core.resources.prefs](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/.settings/org.eclipse.core.resources.prefs) | Gecko MCU 설정/테스트 | IDE 리소스 인코딩 설정 |
| [stm32cubeide.project.prefs](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/.settings/stm32cubeide.project.prefs) | Gecko MCU 설정/테스트 | CubeIDE 프로젝트 설정 |

<a id="folder-38"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [app.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/app.h) | MCU 프로젝트 코드 | UART 명령·STATUS 응답과 스캔 상태를 연결하는 주 루프 · 헤더: 선언·자료형·상수/inline 코드 |
| [board_g474.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/board_g474.h) | MCU 프로젝트 코드 | Gecko 전원·Enable·SOS·B-trigger·MEMS DAC를 실제 G474 GPIO와 타이머에 연결 · 헤더: 선언·자료형·상수/inline 코드 |
| [board_profile.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/board_profile.h) | MCU 프로젝트 코드 | 24개 Y 위치, 25 SOS 슬롯, 속도·지연·전원 제어 프로파일 · 헤더: 선언·자료형·상수/inline 코드 |
| [console_queue.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/console_queue.h) | MCU 프로젝트 코드 | UART 비동기 송수신 큐와 수신 오류 복구 · 헤더: 선언·자료형·상수/inline 코드 |
| [dma.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/dma.h) | MCU 프로젝트 코드 | MEMS SPI 전송용 DMA1·DMAMUX 클록 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [gpio.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/gpio.h) | MCU 프로젝트 코드 | CubeMX 생성 GPIO 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [iwdg.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/iwdg.h) | MCU 프로젝트 코드 | 독립 watchdog 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [main.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/main.h) | MCU 프로젝트 코드 | G474 보드 초기화 후 App_Init/App_Poll 실행 · 헤더: 선언·자료형·상수/inline 코드 |
| [scan_commands.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/scan_commands.h) | MCU 프로젝트 코드 | DELAY 명령과 절대값·상대값 파싱 · 헤더: 선언·자료형·상수/inline 코드 |
| [scan_controller.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/scan_controller.h) | MCU 프로젝트 코드 | 시작·속도 대기·SOS 동기·라인 진행·정지·오류 상태 제어 · 헤더: 선언·자료형·상수/inline 코드 |
| [spi.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/spi.h) | MCU 프로젝트 코드 | MEMS DAC용 SPI 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_conf.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/stm32g4xx_hal_conf.h) | MCU 프로젝트 코드 | 사용할 G4 HAL 모듈 설정 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_it.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/stm32g4xx_it.h) | MCU 프로젝트 코드 | G4 UART·타이머·SOS interrupt 연결 · 헤더: 선언·자료형·상수/inline 코드 |
| [tim.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/tim.h) | MCU 프로젝트 코드 | PWM·SOS 입력·지연 B-trigger·감시 타이머 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [uart_console.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/uart_console.h) | MCU 프로젝트 코드 | USART1 명령 수신·응답 전송과 UART 오류 처리 · 헤더: 선언·자료형·상수/inline 코드 |
| [usart.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/usart.h) | MCU 프로젝트 코드 | PA9/PA10 USART1 115200 8-N-1 초기화 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-39"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [app.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/app.c) | MCU 프로젝트 코드 | UART 명령·STATUS 응답과 스캔 상태를 연결하는 주 루프 · C 구현 |
| [board_g474.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/board_g474.c) | MCU 프로젝트 코드 | Gecko 전원·Enable·SOS·B-trigger·MEMS DAC를 실제 G474 GPIO와 타이머에 연결 · C 구현 |
| [board_profile.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/board_profile.c) | MCU 프로젝트 코드 | 24개 Y 위치, 25 SOS 슬롯, 속도·지연·전원 제어 프로파일 · C 구현 |
| [console_queue.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/console_queue.c) | MCU 프로젝트 코드 | UART 비동기 송수신 큐와 수신 오류 복구 · C 구현 |
| [dma.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/dma.c) | MCU 프로젝트 코드 | MEMS SPI 전송용 DMA1·DMAMUX 클록 초기화 · C 구현 |
| [gpio.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/gpio.c) | MCU 프로젝트 코드 | CubeMX 생성 GPIO 초기화 · C 구현 |
| [iwdg.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/iwdg.c) | MCU 프로젝트 코드 | 독립 watchdog 초기화 · C 구현 |
| [main.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/main.c) | MCU 프로젝트 코드 | G474 보드 초기화 후 App_Init/App_Poll 실행 · C 구현 |
| [scan_commands.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/scan_commands.c) | MCU 프로젝트 코드 | DELAY 명령과 절대값·상대값 파싱 · C 구현 |
| [scan_controller.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/scan_controller.c) | MCU 프로젝트 코드 | 시작·속도 대기·SOS 동기·라인 진행·정지·오류 상태 제어 · C 구현 |
| [spi.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/spi.c) | MCU 프로젝트 코드 | MEMS DAC용 SPI 초기화 · C 구현 |
| [stm32g4xx_hal_msp.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/stm32g4xx_hal_msp.c) | MCU 프로젝트 코드 | G4 주변장치의 핀·클록·interrupt 초기화 연결 · C 구현 |
| [stm32g4xx_it.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/stm32g4xx_it.c) | MCU 프로젝트 코드 | G4 UART·타이머·SOS interrupt 연결 · C 구현 |
| [syscalls.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/syscalls.c) | MCU 프로젝트 코드 | C runtime 시스템 함수 연결 · C 구현 |
| [sysmem.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/sysmem.c) | MCU 프로젝트 코드 | C runtime heap 메모리 지원 · C 구현 |
| [system_stm32g4xx.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/system_stm32g4xx.c) | MCU 프로젝트 코드 | G474 시스템 초기화와 클록 정보 · C 구현 |
| [tim.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/tim.c) | MCU 프로젝트 코드 | PWM·SOS 입력·지연 B-trigger·감시 타이머 초기화 · C 구현 |
| [uart_console.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/uart_console.c) | MCU 프로젝트 코드 | USART1 명령 수신·응답 전송과 UART 오류 처리 · C 구현 |
| [usart.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/usart.c) | MCU 프로젝트 코드 | PA9/PA10 USART1 115200 8-N-1 초기화 · C 구현 |

<a id="folder-40"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Startup/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [startup_stm32g474ceux.s](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Startup/startup_stm32g474ceux.s) | MCU 시작 코드 | 리셋 후 실행 시작과 STM32G474 interrupt vector 정의 |

<a id="folder-41"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-42"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32G4xx/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32G4xx/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-43"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32G4xx/Include/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32g474xx.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32G4xx/Include/stm32g474xx.h) | ARM/ST 제공 CMSIS | STM32G474 register·주변장치·interrupt 정의 · 헤더 |
| [stm32g4xx.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32G4xx/Include/stm32g4xx.h) | ARM/ST 제공 CMSIS | STM32G4 장치 정의와 HAL 연결 · 헤더 |
| [system_stm32g4xx.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32G4xx/Include/system_stm32g4xx.h) | ARM/ST 제공 CMSIS | G4 SystemInit·SystemCoreClock 선언 · 헤더 |

<a id="folder-44"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [cmsis_armcc.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/cmsis_armcc.h) | ARM/ST 제공 CMSIS | Arm Compiler용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_armclang.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/cmsis_armclang.h) | ARM/ST 제공 CMSIS | Arm Clang용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_armclang_ltm.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/cmsis_armclang_ltm.h) | ARM/ST 제공 CMSIS | Arm Clang LTM용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_compiler.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/cmsis_compiler.h) | ARM/ST 제공 CMSIS | compiler별 CMSIS 지원 헤더 선택 · 헤더 |
| [cmsis_gcc.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/cmsis_gcc.h) | ARM/ST 제공 CMSIS | GCC용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_iccarm.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/cmsis_iccarm.h) | ARM/ST 제공 CMSIS | IAR용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_version.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/cmsis_version.h) | ARM/ST 제공 CMSIS | CMSIS 버전 상수 · 헤더 |
| [core_armv81mml.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_armv81mml.h) | ARM/ST 제공 CMSIS | armv81mml CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_armv8mbl.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_armv8mbl.h) | ARM/ST 제공 CMSIS | armv8mbl CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_armv8mml.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_armv8mml.h) | ARM/ST 제공 CMSIS | armv8mml CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm0.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm0.h) | ARM/ST 제공 CMSIS | cm0 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm0plus.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm0plus.h) | ARM/ST 제공 CMSIS | cm0plus CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm1.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm1.h) | ARM/ST 제공 CMSIS | cm1 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm23.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm23.h) | ARM/ST 제공 CMSIS | cm23 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm3.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm3.h) | ARM/ST 제공 CMSIS | cm3 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm33.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm33.h) | ARM/ST 제공 CMSIS | cm33 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm35p.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm35p.h) | ARM/ST 제공 CMSIS | cm35p CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm4.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm4.h) | ARM/ST 제공 CMSIS | cm4 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm7.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm7.h) | ARM/ST 제공 CMSIS | cm7 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_sc000.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_sc000.h) | ARM/ST 제공 CMSIS | sc000 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_sc300.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_sc300.h) | ARM/ST 제공 CMSIS | sc300 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [mpu_armv7.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/mpu_armv7.h) | ARM/ST 제공 CMSIS | armv7 계열 MPU 메모리 보호 설정 지원 · 헤더 |
| [mpu_armv8.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/mpu_armv8.h) | ARM/ST 제공 CMSIS | armv8 계열 MPU 메모리 보호 설정 지원 · 헤더 |
| [tz_context.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/tz_context.h) | ARM/ST 제공 CMSIS | TrustZone context 관리 인터페이스 (공급 패키지에 함께 포함) · 헤더 |

<a id="folder-45"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-46"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32g4xx_hal.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal.h) | ST 제공 HAL/LL | HAL 공통 초기화·tick 등 기반 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_cortex.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_cortex.h) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_def.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_def.h) | ST 제공 HAL/LL | 공통 HAL 자료형·상수·매크로의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_dma.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_dma.h) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_dma_ex.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_dma_ex.h) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_exti.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_exti.h) | ST 제공 HAL/LL | 외부 interrupt/event의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_flash.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_flash.h) | ST 제공 HAL/LL | Flash 메모리의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_flash_ex.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_flash_ex.h) | ST 제공 HAL/LL | Flash 메모리의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_flash_ramfunc.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_flash_ramfunc.h) | ST 제공 HAL/LL | Flash 관련 RAM 실행 함수의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_gpio.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_gpio.h) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_gpio_ex.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_gpio_ex.h) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_iwdg.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_iwdg.h) | ST 제공 HAL/LL | 독립 watchdog의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_pwr.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_pwr.h) | ST 제공 HAL/LL | 전원 관리의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_pwr_ex.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_pwr_ex.h) | ST 제공 HAL/LL | 전원 관리의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_rcc.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_rcc.h) | ST 제공 HAL/LL | clock·reset의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_rcc_ex.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_rcc_ex.h) | ST 제공 HAL/LL | clock·reset의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_spi.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_spi.h) | ST 제공 HAL/LL | SPI 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_spi_ex.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_spi_ex.h) | ST 제공 HAL/LL | SPI 통신의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_tim.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_tim.h) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_tim_ex.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_tim_ex.h) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_uart.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_uart.h) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_uart_ex.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_uart_ex.h) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_bus.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_bus.h) | ST 제공 HAL/LL | bus와 주변장치 clock의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_cortex.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_cortex.h) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_crs.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_crs.h) | ST 제공 HAL/LL | clock 복구·동기화의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_dma.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_dma.h) | ST 제공 HAL/LL | DMA 데이터 전송의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_dmamux.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_dmamux.h) | ST 제공 HAL/LL | DMA 요청 연결의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_exti.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_exti.h) | ST 제공 HAL/LL | 외부 interrupt/event의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_gpio.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_gpio.h) | ST 제공 HAL/LL | GPIO pin 입출력의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_iwdg.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_iwdg.h) | ST 제공 HAL/LL | 독립 watchdog의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_lpuart.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_lpuart.h) | ST 제공 HAL/LL | 저전력 UART의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_pwr.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_pwr.h) | ST 제공 HAL/LL | 전원 관리의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_rcc.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_rcc.h) | ST 제공 HAL/LL | clock·reset의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_spi.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_spi.h) | ST 제공 HAL/LL | SPI 통신의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_system.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_system.h) | ST 제공 HAL/LL | system 제어의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_tim.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_tim.h) | ST 제공 HAL/LL | timer·PWM·capture의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_usart.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_usart.h) | ST 제공 HAL/LL | USART 직렬 통신의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_utils.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_utils.h) | ST 제공 HAL/LL | 저수준 초기화·시간·clock 지원의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-47"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/Legacy/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32_hal_legacy.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/Legacy/stm32_hal_legacy.h) | ST 제공 HAL/LL | 이전 HAL 이름과의 호환 매크로·정의 |

<a id="folder-48"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32g4xx_hal.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal.c) | ST 제공 HAL/LL | HAL 공통 초기화·tick 등 기반 기능 · C 구현 |
| [stm32g4xx_hal_cortex.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_cortex.c) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 HAL API · C 구현 |
| [stm32g4xx_hal_dma.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_dma.c) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API · C 구현 |
| [stm32g4xx_hal_dma_ex.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_dma_ex.c) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API 확장 기능 · C 구현 |
| [stm32g4xx_hal_exti.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_exti.c) | ST 제공 HAL/LL | 외부 interrupt/event의 HAL API · C 구현 |
| [stm32g4xx_hal_flash.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_flash.c) | ST 제공 HAL/LL | Flash 메모리의 HAL API · C 구현 |
| [stm32g4xx_hal_flash_ex.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_flash_ex.c) | ST 제공 HAL/LL | Flash 메모리의 HAL API 확장 기능 · C 구현 |
| [stm32g4xx_hal_flash_ramfunc.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_flash_ramfunc.c) | ST 제공 HAL/LL | Flash 관련 RAM 실행 함수의 HAL API · C 구현 |
| [stm32g4xx_hal_gpio.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_gpio.c) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API · C 구현 |
| [stm32g4xx_hal_iwdg.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_iwdg.c) | ST 제공 HAL/LL | 독립 watchdog의 HAL API · C 구현 |
| [stm32g4xx_hal_pwr.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_pwr.c) | ST 제공 HAL/LL | 전원 관리의 HAL API · C 구현 |
| [stm32g4xx_hal_pwr_ex.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_pwr_ex.c) | ST 제공 HAL/LL | 전원 관리의 HAL API 확장 기능 · C 구현 |
| [stm32g4xx_hal_rcc.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_rcc.c) | ST 제공 HAL/LL | clock·reset의 HAL API · C 구현 |
| [stm32g4xx_hal_rcc_ex.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_rcc_ex.c) | ST 제공 HAL/LL | clock·reset의 HAL API 확장 기능 · C 구현 |
| [stm32g4xx_hal_spi.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_spi.c) | ST 제공 HAL/LL | SPI 통신의 HAL API · C 구현 |
| [stm32g4xx_hal_spi_ex.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_spi_ex.c) | ST 제공 HAL/LL | SPI 통신의 HAL API 확장 기능 · C 구현 |
| [stm32g4xx_hal_tim.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_tim.c) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API · C 구현 |
| [stm32g4xx_hal_tim_ex.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_tim_ex.c) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API 확장 기능 · C 구현 |
| [stm32g4xx_hal_uart.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_uart.c) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API · C 구현 |
| [stm32g4xx_hal_uart_ex.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_uart_ex.c) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API 확장 기능 · C 구현 |

<a id="folder-49"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/docs/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [requirements_ko.md](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/docs/requirements_ko.md) | Gecko MCU 설정/테스트 | Gecko X/MEMS Y 동기화와 MCU 타이밍 요구사항 |

<a id="folder-50"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [check_mems_sequence.py](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/check_mems_sequence.py) | Gecko MCU 설정/테스트 | MEMS SPI·Enable·filter clock·램프 이동 순서를 Cortex-M4에서 검사 |
| [check_power_gpio.py](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/check_power_gpio.py) | Gecko MCU 설정/테스트 | 전원 릴레이 GPIO 레지스터 회귀 검증 |
| [check_sos_blanking.py](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/check_sos_blanking.py) | Gecko MCU 설정/테스트 | SOS 차단·재준비 타이밍 레지스터 회귀 검증 |
| [check_tim2_registers.py](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/check_tim2_registers.py) | Gecko MCU 설정/테스트 | SOS 입력과 지연 트리거 TIM2 레지스터 회귀 검증 |
| [check_uart_registers.py](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/check_uart_registers.py) | Gecko MCU 설정/테스트 | USART1 설정과 RX/TX interrupt 회귀 검증 |
| [mems_only_sequence_test.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/mems_only_sequence_test.c) | Gecko MCU 설정/테스트 | 실제 G474 MEMS 단독 모드의 GPIO·DAC·내부 tick 레지스터 검사 |
| [mems_only_tests.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/mems_only_tests.c) | Gecko MCU 설정/테스트 | Gecko·SOS·B-trigger 없이 MEMS만 시작·반복·정지하는 상태 테스트 |
| [mems_sequence_test.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/mems_sequence_test.c) | Gecko MCU 설정/테스트 | 실제 MEMS 보드 코드와 상태 단계의 레지스터 검사 fixture |
| [power_gpio_test.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/power_gpio_test.c) | Gecko MCU 설정/테스트 | 전원·Enable GPIO 동작 테스트 |
| [scan_controller_tests.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/scan_controller_tests.c) | Gecko MCU 설정/테스트 | 스캔 상태·프레임·지연·오류 제어 호스트 테스트 |
| [slow_mems_sequence_test.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/slow_mems_sequence_test.c) | Gecko MCU 설정/테스트 | 100 ms/슬롯·80 ms 램프의 G474 slow 프로파일 레지스터 검사 |
| [sos_blanking_test.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/sos_blanking_test.c) | Gecko MCU 설정/테스트 | SOS 차단·재준비 호스트 테스트 |
| [test_g474_gui.py](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/test_g474_gui.py) | Gecko MCU 설정/테스트 | Python 테스트 GUI·작업 요청 검증 |
| [test_g474_uart.py](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/test_g474_uart.py) | Gecko MCU 설정/테스트 | Python UART 응답·명령 큐 검증 |
| [tim2_register_test.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/tim2_register_test.c) | Gecko MCU 설정/테스트 | 실제 TIM2 초기화 레지스터 검사 fixture |
| [uart_console_tests.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/uart_console_tests.c) | Gecko MCU 설정/테스트 | UART 명령·응답·오류 복구 호스트 테스트 |
| [uart_register_test.c](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/uart_register_test.c) | Gecko MCU 설정/테스트 | 실제 USART1 초기화·IRQ 레지스터 검사 fixture |

<a id="folder-51"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/support/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [main.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/support/main.h) | Gecko MCU 설정/테스트 | 호스트 보드 테스트용 HAL 선언 |
| [usart.h](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tests/support/usart.h) | Gecko MCU 설정/테스트 | 호스트 UART 테스트용 USART 선언 |

<a id="folder-52"></a>
## `src/firmware/mcu/FMCW_G474_GeckoMEMS/tools/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [g474_test.py](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tools/g474_test.py) | Gecko MCU 설정/테스트 | G474 UART 테스트 GUI·CLI와 가상 MCU 실행 |
| [g474_uart.py](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tools/g474_uart.py) | Gecko MCU 설정/테스트 | Python UART 명령·응답 해석, 연결과 가상 MCU |
| [requirements.txt](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tools/requirements.txt) | Gecko MCU 설정/테스트 | Python UART 테스트 프로그램의 의존성 |
| [run_test_gui.cmd](../../src/firmware/mcu/FMCW_G474_GeckoMEMS/tools/run_test_gui.cmd) | Gecko MCU 설정/테스트 | G474 UART 테스트 GUI 실행 |

<a id="folder-53"></a>
## `src/firmware/mcu/FMCW_H750_GeckoMEMS/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [.cproject](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/.cproject) | Gecko MCU 설정/테스트 | CubeIDE compiler·linker·빌드 구성 |
| [.mxproject](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/.mxproject) | Gecko MCU 설정/테스트 | CubeMX 생성 프로젝트 메타데이터 |
| [.project](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/.project) | Gecko MCU 설정/테스트 | CubeIDE 프로젝트 등록 |
| [CMakeLists.txt](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/CMakeLists.txt) | Gecko MCU 설정/테스트 | H750 스캔·모드·UART 호스트 테스트 빌드 설정 |
| [FMCW_H750_GeckoMEMS.ioc](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/FMCW_H750_GeckoMEMS.ioc) | Gecko MCU 설정/테스트 | H750 v5 CubeMX 핀·클록·타이머·DMA 설정 |
| [README.md](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/README.md) | Gecko MCU 설정/테스트 | H750 v5 CubeIDE 프로젝트, 모드 선택과 빌드 안내 |
| [STM32H750VBTX_FLASH.ld](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/STM32H750VBTX_FLASH.ld) | Gecko MCU 설정/테스트 | H750 Flash 실행용 코드·데이터·메모리 배치 |
| [STM32H750VBTX_RAM.ld](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/STM32H750VBTX_RAM.ld) | Gecko MCU 설정/테스트 | H750 RAM 실행용 코드·데이터·메모리 배치 |
| [WIRING_KO.md](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/WIRING_KO.md) | Gecko MCU 설정/테스트 | H750 v5 UART·MEMS·Gecko·SOS와 공용 PA9 트리거 배선표 |
| [build.ps1](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/build.ps1) | Gecko MCU 설정/테스트 | H750 v5 펌웨어의 Arm 빌드와 ELF·BIN·HEX 생성 |

<a id="folder-54"></a>
## `src/firmware/mcu/FMCW_H750_GeckoMEMS/.settings/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [com.st.stm32cube.ide.mcu.sfrview.prefs](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/.settings/com.st.stm32cube.ide.mcu.sfrview.prefs) | Gecko MCU 설정/테스트 | CubeIDE 레지스터 표시 설정 |
| [org.eclipse.core.resources.prefs](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/.settings/org.eclipse.core.resources.prefs) | Gecko MCU 설정/테스트 | IDE 리소스 인코딩 설정 |
| [stm32cubeide.project.prefs](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/.settings/stm32cubeide.project.prefs) | Gecko MCU 설정/테스트 | CubeIDE 프로젝트 설정 |

<a id="folder-55"></a>
## `src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [ad5664.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/ad5664.h) | MCU 프로젝트 코드 | AD5664 DAC 명령 word와 A/B/C/D 채널 전송 word 구성 · 헤더: 선언·자료형·상수/inline 코드 |
| [board_h750.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/board_h750.h) | MCU 프로젝트 코드 | Gecko 전원·속도 감시, SOS 동기 DAC 갱신과 MEMS 복귀 제어 · 헤더: 선언·자료형·상수/inline 코드 |
| [board_profile.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/board_profile.h) | MCU 프로젝트 코드 | 24개 Y 위치, 25개 슬롯, YAMP 적용 시점과 차동 DAC 코드 계산 · 헤더: 선언·자료형·상수/inline 코드 |
| [firmware_app.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/firmware_app.h) | MCU 프로젝트 코드 | WAVEFORM·GECKO 모드 선택, 명령·상태 응답과 정지 요청 처리 · 헤더: 선언·자료형·상수/inline 코드 |
| [frame_player.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/frame_player.h) | MCU 프로젝트 코드 | 업로드 파형 buffer·재생 상태와 timer tick에 따른 DAC word·marker 출력 · 헤더: 선언·자료형·상수/inline 코드 |
| [main.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/main.h) | MCU 프로젝트 코드 | MCU 핀 정의·주변장치 초기화·부팅과 메인 루프 · 헤더: 선언·자료형·상수/inline 코드 |
| [mirrorcle_drv.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/mirrorcle_drv.h) | MCU 프로젝트 코드 | 미러 구동 DAC 초기화·bias·출력 enable/disable 제어 · 헤더: 선언·자료형·상수/inline 코드 |
| [realtime.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/realtime.h) | MCU 프로젝트 코드 | Debug 빌드에서도 파형 재생 인터럽트와 SPI 경로에 최적화를 적용하는 매크로 · 헤더: 선언·자료형·상수/inline 코드 |
| [scan_commands.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/scan_commands.h) | MCU 프로젝트 코드 | GECKO 모드의 DELAY·YAMP 명령 해석과 입력 범위 검증 · 헤더: 선언·자료형·상수/inline 코드 |
| [scan_controller.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/scan_controller.h) | MCU 프로젝트 코드 | 시작·속도 대기·SOS 동기·라인 진행·정지·오류 상태 제어 · 헤더: 선언·자료형·상수/inline 코드 |
| [spi24_tx.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/spi24_tx.h) | MCU 프로젝트 코드 | 24-bit SPI 전송, CS 제어, timeout 및 오류 상태 관리 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_conf.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/stm32h7xx_hal_conf.h) | MCU 프로젝트 코드 | 프로젝트에서 사용할 HAL 모듈과 설정 상수 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_it.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/stm32h7xx_it.h) | MCU 프로젝트 코드 | MCU interrupt handler와 주변장치 interrupt 처리 연결 · 헤더: 선언·자료형·상수/inline 코드 |
| [trigger_pa9.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/trigger_pa9.h) | MCU 프로젝트 코드 | TIM4와 DMA를 사용해 SOS 기준 지연 후 PA9에 B-trigger 출력 · 헤더: 선언·자료형·상수/inline 코드 |
| [uart_cmd.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Inc/uart_cmd.h) | MCU 프로젝트 코드 | UART4 수신 버퍼, 파형 데이터 해석, STOP 우선 처리와 응답 전송 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-56"></a>
## `src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [ad5664.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/ad5664.c) | MCU 프로젝트 코드 | AD5664 DAC 명령 word와 A/B/C/D 채널 전송 word 구성 · C 구현 |
| [board_h750.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/board_h750.c) | MCU 프로젝트 코드 | Gecko 전원·속도 감시, SOS 동기 DAC 갱신과 MEMS 복귀 제어 · C 구현 |
| [board_profile.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/board_profile.c) | MCU 프로젝트 코드 | 24개 Y 위치, 25개 슬롯, YAMP 적용 시점과 차동 DAC 코드 계산 · C 구현 |
| [firmware_app.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/firmware_app.c) | MCU 프로젝트 코드 | WAVEFORM·GECKO 모드 선택, 명령·상태 응답과 정지 요청 처리 · C 구현 |
| [frame_player.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/frame_player.c) | MCU 프로젝트 코드 | 업로드 파형 buffer·재생 상태와 timer tick에 따른 DAC word·marker 출력 · C 구현 |
| [main.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/main.c) | MCU 프로젝트 코드 | MCU 핀 정의·주변장치 초기화·부팅과 메인 루프 · C 구현 |
| [mirrorcle_drv.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/mirrorcle_drv.c) | MCU 프로젝트 코드 | 미러 구동 DAC 초기화·bias·출력 enable/disable 제어 · C 구현 |
| [scan_commands.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/scan_commands.c) | MCU 프로젝트 코드 | GECKO 모드의 DELAY·YAMP 명령 해석과 입력 범위 검증 · C 구현 |
| [scan_controller.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/scan_controller.c) | MCU 프로젝트 코드 | 시작·속도 대기·SOS 동기·라인 진행·정지·오류 상태 제어 · C 구현 |
| [spi24_tx.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/spi24_tx.c) | MCU 프로젝트 코드 | 24-bit SPI 전송, CS 제어, timeout 및 오류 상태 관리 · C 구현 |
| [stm32h7xx_hal_msp.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/stm32h7xx_hal_msp.c) | MCU 프로젝트 코드 | HAL 초기화에 필요한 pin·clock·interrupt 등의 보드 설정 · C 구현 |
| [stm32h7xx_it.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/stm32h7xx_it.c) | MCU 프로젝트 코드 | MCU interrupt handler와 주변장치 interrupt 처리 연결 · C 구현 |
| [syscalls.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/syscalls.c) | MCU 프로젝트 코드 | C runtime의 시스템 함수 연결을 위한 기본 구현 · C 구현 |
| [sysmem.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/sysmem.c) | MCU 프로젝트 코드 | C runtime에서 사용할 heap 메모리 할당 지원 · C 구현 |
| [system_stm32h7xx.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/system_stm32h7xx.c) | MCU 프로젝트 코드 | MCU system 초기화와 clock 관련 기반 코드 · C 구현 |
| [trigger_pa9.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/trigger_pa9.c) | MCU 프로젝트 코드 | TIM4와 DMA를 사용해 SOS 기준 지연 후 PA9에 B-trigger 출력 · C 구현 |
| [uart_cmd.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/uart_cmd.c) | MCU 프로젝트 코드 | UART4 수신 버퍼, 파형 데이터 해석, STOP 우선 처리와 응답 전송 · C 구현 |

<a id="folder-57"></a>
## `src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Startup/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [startup_stm32h750vbtx.s](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Startup/startup_stm32h750vbtx.s) | MCU 시작 코드 | 리셋 후 실행 시작과 STM32H750 interrupt vector 정의 |

<a id="folder-58"></a>
## `src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-59"></a>
## `src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32H7xx/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32H7xx/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-60"></a>
## `src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32H7xx/Include/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32h750xx.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32H7xx/Include/stm32h750xx.h) | ARM/ST 제공 CMSIS | STM32H750의 register·주변장치·interrupt 정의 · 헤더 |
| [stm32h7xx.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32H7xx/Include/stm32h7xx.h) | ARM/ST 제공 CMSIS | 선택한 STM32H7 장치 정의와 HAL 연결을 위한 공통 include · 헤더 |
| [system_stm32h7xx.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32H7xx/Include/system_stm32h7xx.h) | ARM/ST 제공 CMSIS | SystemInit·SystemCoreClock 등의 선언 · 헤더 |

<a id="folder-61"></a>
## `src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [cmsis_armcc.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/cmsis_armcc.h) | ARM/ST 제공 CMSIS | Arm Compiler용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_armclang.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/cmsis_armclang.h) | ARM/ST 제공 CMSIS | Arm Clang용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_armclang_ltm.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/cmsis_armclang_ltm.h) | ARM/ST 제공 CMSIS | Arm Clang LTM용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_compiler.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/cmsis_compiler.h) | ARM/ST 제공 CMSIS | compiler별 CMSIS 지원 헤더 선택 · 헤더 |
| [cmsis_gcc.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/cmsis_gcc.h) | ARM/ST 제공 CMSIS | GCC용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_iccarm.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/cmsis_iccarm.h) | ARM/ST 제공 CMSIS | IAR용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_version.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/cmsis_version.h) | ARM/ST 제공 CMSIS | CMSIS 버전 상수 · 헤더 |
| [core_armv81mml.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/core_armv81mml.h) | ARM/ST 제공 CMSIS | armv81mml CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_armv8mbl.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/core_armv8mbl.h) | ARM/ST 제공 CMSIS | armv8mbl CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_armv8mml.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/core_armv8mml.h) | ARM/ST 제공 CMSIS | armv8mml CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm0.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/core_cm0.h) | ARM/ST 제공 CMSIS | cm0 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm0plus.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/core_cm0plus.h) | ARM/ST 제공 CMSIS | cm0plus CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm1.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/core_cm1.h) | ARM/ST 제공 CMSIS | cm1 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm23.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/core_cm23.h) | ARM/ST 제공 CMSIS | cm23 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm3.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/core_cm3.h) | ARM/ST 제공 CMSIS | cm3 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm33.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/core_cm33.h) | ARM/ST 제공 CMSIS | cm33 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm35p.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/core_cm35p.h) | ARM/ST 제공 CMSIS | cm35p CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm4.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/core_cm4.h) | ARM/ST 제공 CMSIS | cm4 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm7.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/core_cm7.h) | ARM/ST 제공 CMSIS | cm7 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_sc000.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/core_sc000.h) | ARM/ST 제공 CMSIS | sc000 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_sc300.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/core_sc300.h) | ARM/ST 제공 CMSIS | sc300 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [mpu_armv7.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/mpu_armv7.h) | ARM/ST 제공 CMSIS | armv7 계열 MPU 메모리 보호 설정 지원 · 헤더 |
| [mpu_armv8.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/mpu_armv8.h) | ARM/ST 제공 CMSIS | armv8 계열 MPU 메모리 보호 설정 지원 · 헤더 |
| [tz_context.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/CMSIS/Include/tz_context.h) | ARM/ST 제공 CMSIS | TrustZone context 관리 인터페이스 (공급 패키지에 함께 포함) · 헤더 |

<a id="folder-62"></a>
## `src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-63"></a>
## `src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32h7xx_hal.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal.h) | ST 제공 HAL/LL | HAL 공통 초기화·tick 등 기반 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_cortex.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_cortex.h) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_def.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_def.h) | ST 제공 HAL/LL | 공통 HAL 자료형·상수·매크로의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_dma.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_dma.h) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_dma_ex.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_dma_ex.h) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_exti.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_exti.h) | ST 제공 HAL/LL | 외부 interrupt/event의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_flash.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_flash.h) | ST 제공 HAL/LL | Flash 메모리의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_flash_ex.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_flash_ex.h) | ST 제공 HAL/LL | Flash 메모리의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_gpio.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_gpio.h) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_gpio_ex.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_gpio_ex.h) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_hsem.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_hsem.h) | ST 제공 HAL/LL | hardware semaphore의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_i2c.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_i2c.h) | ST 제공 HAL/LL | I2C 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_i2c_ex.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_i2c_ex.h) | ST 제공 HAL/LL | I2C 통신의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_iwdg.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_iwdg.h) | ST 제공 HAL/LL | 독립 watchdog의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_mdma.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_mdma.h) | ST 제공 HAL/LL | MDMA 데이터 전송의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_pwr.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_pwr.h) | ST 제공 HAL/LL | 전원 관리의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_pwr_ex.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_pwr_ex.h) | ST 제공 HAL/LL | 전원 관리의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_rcc.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_rcc.h) | ST 제공 HAL/LL | clock·reset의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_rcc_ex.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_rcc_ex.h) | ST 제공 HAL/LL | clock·reset의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_spi.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_spi.h) | ST 제공 HAL/LL | SPI 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_spi_ex.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_spi_ex.h) | ST 제공 HAL/LL | SPI 통신의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_tim.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_tim.h) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_tim_ex.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_tim_ex.h) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_uart.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_uart.h) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_uart_ex.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_uart_ex.h) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_bus.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_bus.h) | ST 제공 HAL/LL | bus와 주변장치 clock의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_cortex.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_cortex.h) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_crs.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_crs.h) | ST 제공 HAL/LL | clock 복구·동기화의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_dma.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_dma.h) | ST 제공 HAL/LL | DMA 데이터 전송의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_dmamux.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_dmamux.h) | ST 제공 HAL/LL | DMA 요청 연결의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_exti.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_exti.h) | ST 제공 HAL/LL | 외부 interrupt/event의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_gpio.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_gpio.h) | ST 제공 HAL/LL | GPIO pin 입출력의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_hsem.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_hsem.h) | ST 제공 HAL/LL | hardware semaphore의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_iwdg.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_iwdg.h) | ST 제공 HAL/LL | 독립 watchdog의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_lpuart.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_lpuart.h) | ST 제공 HAL/LL | 저전력 UART의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_pwr.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_pwr.h) | ST 제공 HAL/LL | 전원 관리의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_rcc.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_rcc.h) | ST 제공 HAL/LL | clock·reset의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_spi.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_spi.h) | ST 제공 HAL/LL | SPI 통신의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_system.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_system.h) | ST 제공 HAL/LL | system 제어의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_tim.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_tim.h) | ST 제공 HAL/LL | timer·PWM·capture의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_usart.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_usart.h) | ST 제공 HAL/LL | USART 직렬 통신의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_utils.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_utils.h) | ST 제공 HAL/LL | 저수준 초기화·시간·clock 지원의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-64"></a>
## `src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/Legacy/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32_hal_legacy.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Inc/Legacy/stm32_hal_legacy.h) | ST 제공 HAL/LL | 이전 HAL 이름과의 호환 매크로·정의 |

<a id="folder-65"></a>
## `src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32h7xx_hal.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal.c) | ST 제공 HAL/LL | HAL 공통 초기화·tick 등 기반 기능 · C 구현 |
| [stm32h7xx_hal_cortex.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_cortex.c) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 HAL API · C 구현 |
| [stm32h7xx_hal_dma.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_dma.c) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API · C 구현 |
| [stm32h7xx_hal_dma_ex.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_dma_ex.c) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_exti.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_exti.c) | ST 제공 HAL/LL | 외부 interrupt/event의 HAL API · C 구현 |
| [stm32h7xx_hal_flash.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_flash.c) | ST 제공 HAL/LL | Flash 메모리의 HAL API · C 구현 |
| [stm32h7xx_hal_flash_ex.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_flash_ex.c) | ST 제공 HAL/LL | Flash 메모리의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_gpio.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_gpio.c) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API · C 구현 |
| [stm32h7xx_hal_hsem.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_hsem.c) | ST 제공 HAL/LL | hardware semaphore의 HAL API · C 구현 |
| [stm32h7xx_hal_i2c.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_i2c.c) | ST 제공 HAL/LL | I2C 통신의 HAL API · C 구현 |
| [stm32h7xx_hal_i2c_ex.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_i2c_ex.c) | ST 제공 HAL/LL | I2C 통신의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_iwdg.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_iwdg.c) | ST 제공 HAL/LL | 독립 watchdog의 HAL API · C 구현 |
| [stm32h7xx_hal_mdma.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_mdma.c) | ST 제공 HAL/LL | MDMA 데이터 전송의 HAL API · C 구현 |
| [stm32h7xx_hal_pwr.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_pwr.c) | ST 제공 HAL/LL | 전원 관리의 HAL API · C 구현 |
| [stm32h7xx_hal_pwr_ex.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_pwr_ex.c) | ST 제공 HAL/LL | 전원 관리의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_rcc.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_rcc.c) | ST 제공 HAL/LL | clock·reset의 HAL API · C 구현 |
| [stm32h7xx_hal_rcc_ex.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_rcc_ex.c) | ST 제공 HAL/LL | clock·reset의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_spi.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_spi.c) | ST 제공 HAL/LL | SPI 통신의 HAL API · C 구현 |
| [stm32h7xx_hal_spi_ex.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_spi_ex.c) | ST 제공 HAL/LL | SPI 통신의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_tim.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_tim.c) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API · C 구현 |
| [stm32h7xx_hal_tim_ex.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_tim_ex.c) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_uart.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_uart.c) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API · C 구현 |
| [stm32h7xx_hal_uart_ex.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_uart_ex.c) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API 확장 기능 · C 구현 |

<a id="folder-66"></a>
## `src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [board_gpio_arm_test.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/board_gpio_arm_test.c) | Gecko MCU 설정/테스트 | H750 GPIO·타이머·DMA 모델에서 수행할 스캔 시나리오 |
| [check_board_gpio_arm.py](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/check_board_gpio_arm.py) | Gecko MCU 설정/테스트 | Arm 모델에서 H750 보드 초기화·출력·트리거 순서 검증 |
| [check_frame_player_arm.py](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/check_frame_player_arm.py) | Gecko MCU 설정/테스트 | Arm 모델에서 100 kS/s 파형 재생과 오류·정지 처리 검사 |
| [firmware_protocol_tests.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/firmware_protocol_tests.c) | Gecko MCU 설정/테스트 | 모드 전환, 펌웨어 명령 처리와 응답 검증 |
| [frame_player_arm_test.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/frame_player_arm_test.c) | Gecko MCU 설정/테스트 | Arm 모델에서 수행할 파형 재생·정지 시나리오 |
| [mems_only_tests.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/mems_only_tests.c) | Gecko MCU 설정/테스트 | Gecko·SOS·B-trigger 없이 MEMS만 시작·반복·정지하는 상태 테스트 |
| [scan_controller_tests.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/scan_controller_tests.c) | Gecko MCU 설정/테스트 | 스캔 상태·프레임·지연·오류 제어 호스트 테스트 |
| [test_h750_configuration.py](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/test_h750_configuration.py) | Gecko MCU 설정/테스트 | CubeMX 핀·타이머·SPI·DMA 설정과 생성 코드 대조 |
| [test_h750_gecko_gui.py](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/test_h750_gecko_gui.py) | Gecko MCU 설정/테스트 | GECKO 제어창의 버튼, 상태 표시와 종료 처리 검사 |
| [test_h750_gecko_uart.py](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/test_h750_gecko_uart.py) | Gecko MCU 설정/테스트 | UART 포트 탐색, 명령·응답과 Y 범위 해석 검사 |
| [test_h750_mode_launcher.py](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/test_h750_mode_launcher.py) | Gecko MCU 설정/테스트 | 모드별 제어창 실행·종료, 중복 실행 방지와 재생 오류 검사 |
| [test_h750_modes.py](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/test_h750_modes.py) | Gecko MCU 설정/테스트 | 두 모드의 전환 응답, 정지 수량과 구형 펌웨어 호환성 검사 |
| [test_h750_waveform.py](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/test_h750_waveform.py) | Gecko MCU 설정/테스트 | 차동 DAC 변환과 파형 업로드·재생·재부팅·오류 처리 검사 |
| [uart_ring_tests.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/uart_ring_tests.c) | Gecko MCU 설정/테스트 | UART 수신 링 버퍼와 STOP·오류 처리 검사 |

<a id="folder-67"></a>
## `src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/support/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [h750_test_hal.h](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tests/support/h750_test_hal.h) | Gecko MCU 설정/테스트 | 호스트 테스트용 H750 HAL 선언 |

<a id="folder-68"></a>
## `src/firmware/mcu/FMCW_H750_GeckoMEMS/tools/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [h750_control.py](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tools/h750_control.py) | Gecko MCU 설정/테스트 | X/Y/M 파형을 DAC 명령으로 변환하고 업로드·재생·정지를 제어 |
| [h750_gecko_test.py](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tools/h750_gecko_test.py) | Gecko MCU 설정/테스트 | GECKO 모드의 Polygon·MEMS 단독 운전, 지연·Y 범위 조절용 GUI와 CLI |
| [h750_gecko_uart.py](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tools/h750_gecko_uart.py) | Gecko MCU 설정/테스트 | GECKO 명령 송수신, 상태·응답 해석과 모의 UART |
| [h750_gui.py](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tools/h750_gui.py) | Gecko MCU 설정/테스트 | WAVEFORM 또는 GECKO 제어창을 선택해 실행 |
| [mems_xym_100ksps.txt](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tools/mems_xym_100ksps.txt) | Gecko MCU 설정/테스트 | WAVEFORM 업로드용 100 kS/s X/Y 위치와 M 마커 데이터 |
| [requirements.txt](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tools/requirements.txt) | Gecko MCU 설정/테스트 | Python UART 테스트 프로그램의 의존성 |
| [run_gecko_gui.cmd](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tools/run_gecko_gui.cmd) | Gecko MCU 설정/테스트 | H750 GECKO 제어창 실행 |
| [run_h750_gui.cmd](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tools/run_h750_gui.cmd) | Gecko MCU 설정/테스트 | H750 모드 선택창 실행 |
| [run_waveform_gui.cmd](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/tools/run_waveform_gui.cmd) | Gecko MCU 설정/테스트 | H750 WAVEFORM 제어창 실행 |

<a id="folder-69"></a>
## `src/firmware/mcu/FMCW_LiDAR_MCU/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [.cproject](../../src/firmware/mcu/FMCW_LiDAR_MCU/.cproject) | MCU 설정/문서 | CubeIDE C/C++ compiler·linker·빌드 구성 |
| [.mxproject](../../src/firmware/mcu/FMCW_LiDAR_MCU/.mxproject) | MCU 설정/문서 | CubeMX 프로젝트와 생성 코드 관련 메타데이터 |
| [.project](../../src/firmware/mcu/FMCW_LiDAR_MCU/.project) | MCU 설정/문서 | Eclipse/CubeIDE 프로젝트 이름·성격·builder 등록 |
| [FMCW_LiDAR_MCU Debug.launch](../../src/firmware/mcu/FMCW_LiDAR_MCU/FMCW_LiDAR_MCU%20Debug.launch) | MCU 설정/문서 | CubeIDE debugger·다운로드·실행 설정 |
| [FMCW_LiDAR_MCU.ioc](../../src/firmware/mcu/FMCW_LiDAR_MCU/FMCW_LiDAR_MCU.ioc) | MCU 설정/문서 | CubeMX pin·clock·주변장치 설정과 코드 생성 입력 |
| [README.md](../../src/firmware/mcu/FMCW_LiDAR_MCU/README.md) | MCU 설정/문서 | MCU 프로젝트 여는 법, 타이머·파형 protocol·동작 설명 |
| [STM32H750VBTX_FLASH.ld](../../src/firmware/mcu/FMCW_LiDAR_MCU/STM32H750VBTX_FLASH.ld) | MCU 설정/문서 | Flash 실행을 위한 코드·데이터·메모리 배치 |
| [STM32H750VBTX_RAM.ld](../../src/firmware/mcu/FMCW_LiDAR_MCU/STM32H750VBTX_RAM.ld) | MCU 설정/문서 | RAM 실행을 위한 코드·데이터·메모리 배치 |

<a id="folder-70"></a>
## `src/firmware/mcu/FMCW_LiDAR_MCU/.settings/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [com.st.stm32cube.ide.mcu.sfrview.prefs](../../src/firmware/mcu/FMCW_LiDAR_MCU/.settings/com.st.stm32cube.ide.mcu.sfrview.prefs) | MCU 설정/문서 | MCU register 보기 기능의 IDE 설정 |
| [org.eclipse.core.resources.prefs](../../src/firmware/mcu/FMCW_LiDAR_MCU/.settings/org.eclipse.core.resources.prefs) | MCU 설정/문서 | IDE 리소스·문자 인코딩 설정 |
| [stm32cubeide.project.prefs](../../src/firmware/mcu/FMCW_LiDAR_MCU/.settings/stm32cubeide.project.prefs) | MCU 설정/문서 | STM32CubeIDE 프로젝트 설정 |

<a id="folder-71"></a>
## `src/firmware/mcu/FMCW_LiDAR_MCU/Core/Inc/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [ad5664.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Inc/ad5664.h) | MCU 프로젝트 코드 | AD5664 DAC 명령 word와 A/B/C/D 채널 전송 word 구성 · 헤더: 선언·자료형·상수/inline 코드 |
| [frame_player.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Inc/frame_player.h) | MCU 프로젝트 코드 | 업로드 파형 buffer·재생 상태와 timer tick에 따른 DAC word·marker 출력 · 헤더: 선언·자료형·상수/inline 코드 |
| [main.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Inc/main.h) | MCU 프로젝트 코드 | MCU 핀 정의·주변장치 초기화·부팅과 메인 루프 · 헤더: 선언·자료형·상수/inline 코드 |
| [mirrorcle_drv.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Inc/mirrorcle_drv.h) | MCU 프로젝트 코드 | 미러 구동 DAC 초기화·bias·출력 enable/disable 제어 · 헤더: 선언·자료형·상수/inline 코드 |
| [spi24_tx.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Inc/spi24_tx.h) | MCU 프로젝트 코드 | 24-bit SPI 전송, CS 제어, timeout 및 오류 상태 관리 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_conf.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Inc/stm32h7xx_hal_conf.h) | MCU 프로젝트 코드 | 프로젝트에서 사용할 HAL 모듈과 설정 상수 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_it.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Inc/stm32h7xx_it.h) | MCU 프로젝트 코드 | MCU interrupt handler와 주변장치 interrupt 처리 연결 · 헤더: 선언·자료형·상수/inline 코드 |
| [uart_cmd.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Inc/uart_cmd.h) | MCU 프로젝트 코드 | UART 수신 명령을 처리하고 파형 업로드·시작·정지와 ACK/오류 응답 연결 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-72"></a>
## `src/firmware/mcu/FMCW_LiDAR_MCU/Core/Src/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [ad5664.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Src/ad5664.c) | MCU 프로젝트 코드 | AD5664 DAC 명령 word와 A/B/C/D 채널 전송 word 구성 · C 구현 |
| [frame_player.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Src/frame_player.c) | MCU 프로젝트 코드 | 업로드 파형 buffer·재생 상태와 timer tick에 따른 DAC word·marker 출력 · C 구현 |
| [main.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Src/main.c) | MCU 프로젝트 코드 | MCU 핀 정의·주변장치 초기화·부팅과 메인 루프 · C 구현 |
| [mirrorcle_drv.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Src/mirrorcle_drv.c) | MCU 프로젝트 코드 | 미러 구동 DAC 초기화·bias·출력 enable/disable 제어 · C 구현 |
| [spi24_tx.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Src/spi24_tx.c) | MCU 프로젝트 코드 | 24-bit SPI 전송, CS 제어, timeout 및 오류 상태 관리 · C 구현 |
| [stm32h7xx_hal_msp.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Src/stm32h7xx_hal_msp.c) | MCU 프로젝트 코드 | HAL 초기화에 필요한 pin·clock·interrupt 등의 보드 설정 · C 구현 |
| [stm32h7xx_it.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Src/stm32h7xx_it.c) | MCU 프로젝트 코드 | MCU interrupt handler와 주변장치 interrupt 처리 연결 · C 구현 |
| [syscalls.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Src/syscalls.c) | MCU 프로젝트 코드 | C runtime의 시스템 함수 연결을 위한 기본 구현 · C 구현 |
| [sysmem.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Src/sysmem.c) | MCU 프로젝트 코드 | C runtime에서 사용할 heap 메모리 할당 지원 · C 구현 |
| [system_stm32h7xx.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Src/system_stm32h7xx.c) | MCU 프로젝트 코드 | MCU system 초기화와 clock 관련 기반 코드 · C 구현 |
| [uart_cmd.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Src/uart_cmd.c) | MCU 프로젝트 코드 | UART 수신 명령을 처리하고 파형 업로드·시작·정지와 ACK/오류 응답 연결 · C 구현 |

<a id="folder-73"></a>
## `src/firmware/mcu/FMCW_LiDAR_MCU/Core/Startup/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [startup_stm32h750vbtx.s](../../src/firmware/mcu/FMCW_LiDAR_MCU/Core/Startup/startup_stm32h750vbtx.s) | MCU 시작 코드 | 리셋 후 실행 시작과 STM32H750 interrupt vector 정의 |

<a id="folder-74"></a>
## `src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-75"></a>
## `src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Device/ST/STM32H7xx/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Device/ST/STM32H7xx/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-76"></a>
## `src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Device/ST/STM32H7xx/Include/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32h750xx.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Device/ST/STM32H7xx/Include/stm32h750xx.h) | ARM/ST 제공 CMSIS | STM32H750의 register·주변장치·interrupt 정의 · 헤더 |
| [stm32h7xx.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Device/ST/STM32H7xx/Include/stm32h7xx.h) | ARM/ST 제공 CMSIS | 선택한 STM32H7 장치 정의와 HAL 연결을 위한 공통 include · 헤더 |
| [system_stm32h7xx.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Device/ST/STM32H7xx/Include/system_stm32h7xx.h) | ARM/ST 제공 CMSIS | SystemInit·SystemCoreClock 등의 선언 · 헤더 |

<a id="folder-77"></a>
## `src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [cmsis_armcc.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/cmsis_armcc.h) | ARM/ST 제공 CMSIS | Arm Compiler용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_armclang.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/cmsis_armclang.h) | ARM/ST 제공 CMSIS | Arm Clang용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_armclang_ltm.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/cmsis_armclang_ltm.h) | ARM/ST 제공 CMSIS | Arm Clang LTM용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_compiler.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/cmsis_compiler.h) | ARM/ST 제공 CMSIS | compiler별 CMSIS 지원 헤더 선택 · 헤더 |
| [cmsis_gcc.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/cmsis_gcc.h) | ARM/ST 제공 CMSIS | GCC용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_iccarm.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/cmsis_iccarm.h) | ARM/ST 제공 CMSIS | IAR용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_version.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/cmsis_version.h) | ARM/ST 제공 CMSIS | CMSIS 버전 상수 · 헤더 |
| [core_armv81mml.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_armv81mml.h) | ARM/ST 제공 CMSIS | armv81mml CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_armv8mbl.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_armv8mbl.h) | ARM/ST 제공 CMSIS | armv8mbl CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_armv8mml.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_armv8mml.h) | ARM/ST 제공 CMSIS | armv8mml CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm0.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm0.h) | ARM/ST 제공 CMSIS | cm0 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm0plus.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm0plus.h) | ARM/ST 제공 CMSIS | cm0plus CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm1.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm1.h) | ARM/ST 제공 CMSIS | cm1 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm23.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm23.h) | ARM/ST 제공 CMSIS | cm23 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm3.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm3.h) | ARM/ST 제공 CMSIS | cm3 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm33.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm33.h) | ARM/ST 제공 CMSIS | cm33 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm35p.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm35p.h) | ARM/ST 제공 CMSIS | cm35p CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm4.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm4.h) | ARM/ST 제공 CMSIS | cm4 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm7.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm7.h) | ARM/ST 제공 CMSIS | cm7 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_sc000.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_sc000.h) | ARM/ST 제공 CMSIS | sc000 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_sc300.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_sc300.h) | ARM/ST 제공 CMSIS | sc300 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [mpu_armv7.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/mpu_armv7.h) | ARM/ST 제공 CMSIS | armv7 계열 MPU 메모리 보호 설정 지원 · 헤더 |
| [mpu_armv8.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/mpu_armv8.h) | ARM/ST 제공 CMSIS | armv8 계열 MPU 메모리 보호 설정 지원 · 헤더 |
| [tz_context.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/tz_context.h) | ARM/ST 제공 CMSIS | TrustZone context 관리 인터페이스 (공급 패키지에 함께 포함) · 헤더 |

<a id="folder-78"></a>
## `src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-79"></a>
## `src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32h7xx_hal.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal.h) | ST 제공 HAL/LL | HAL 공통 초기화·tick 등 기반 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_cortex.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_cortex.h) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_def.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_def.h) | ST 제공 HAL/LL | 공통 HAL 자료형·상수·매크로의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_dma.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_dma.h) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_dma_ex.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_dma_ex.h) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_exti.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_exti.h) | ST 제공 HAL/LL | 외부 interrupt/event의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_flash.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_flash.h) | ST 제공 HAL/LL | Flash 메모리의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_flash_ex.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_flash_ex.h) | ST 제공 HAL/LL | Flash 메모리의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_gpio.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_gpio.h) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_gpio_ex.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_gpio_ex.h) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_hsem.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_hsem.h) | ST 제공 HAL/LL | hardware semaphore의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_i2c.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_i2c.h) | ST 제공 HAL/LL | I2C 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_i2c_ex.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_i2c_ex.h) | ST 제공 HAL/LL | I2C 통신의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_mdma.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_mdma.h) | ST 제공 HAL/LL | MDMA 데이터 전송의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_pwr.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_pwr.h) | ST 제공 HAL/LL | 전원 관리의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_pwr_ex.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_pwr_ex.h) | ST 제공 HAL/LL | 전원 관리의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_rcc.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_rcc.h) | ST 제공 HAL/LL | clock·reset의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_rcc_ex.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_rcc_ex.h) | ST 제공 HAL/LL | clock·reset의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_spi.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_spi.h) | ST 제공 HAL/LL | SPI 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_spi_ex.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_spi_ex.h) | ST 제공 HAL/LL | SPI 통신의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_tim.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_tim.h) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_tim_ex.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_tim_ex.h) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_uart.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_uart.h) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_uart_ex.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_uart_ex.h) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_bus.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_bus.h) | ST 제공 HAL/LL | bus와 주변장치 clock의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_cortex.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_cortex.h) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_crs.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_crs.h) | ST 제공 HAL/LL | clock 복구·동기화의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_dma.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_dma.h) | ST 제공 HAL/LL | DMA 데이터 전송의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_dmamux.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_dmamux.h) | ST 제공 HAL/LL | DMA 요청 연결의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_exti.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_exti.h) | ST 제공 HAL/LL | 외부 interrupt/event의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_gpio.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_gpio.h) | ST 제공 HAL/LL | GPIO pin 입출력의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_hsem.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_hsem.h) | ST 제공 HAL/LL | hardware semaphore의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_lpuart.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_lpuart.h) | ST 제공 HAL/LL | 저전력 UART의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_pwr.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_pwr.h) | ST 제공 HAL/LL | 전원 관리의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_rcc.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_rcc.h) | ST 제공 HAL/LL | clock·reset의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_spi.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_spi.h) | ST 제공 HAL/LL | SPI 통신의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_system.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_system.h) | ST 제공 HAL/LL | system 제어의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_tim.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_tim.h) | ST 제공 HAL/LL | timer·PWM·capture의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_usart.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_usart.h) | ST 제공 HAL/LL | USART 직렬 통신의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_utils.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_utils.h) | ST 제공 HAL/LL | 저수준 초기화·시간·clock 지원의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-80"></a>
## `src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/Legacy/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32_hal_legacy.h](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/Legacy/stm32_hal_legacy.h) | ST 제공 HAL/LL | 이전 HAL 이름과의 호환 매크로·정의 |

<a id="folder-81"></a>
## `src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32h7xx_hal.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal.c) | ST 제공 HAL/LL | HAL 공통 초기화·tick 등 기반 기능 · C 구현 |
| [stm32h7xx_hal_cortex.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_cortex.c) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 HAL API · C 구현 |
| [stm32h7xx_hal_dma.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_dma.c) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API · C 구현 |
| [stm32h7xx_hal_dma_ex.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_dma_ex.c) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_exti.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_exti.c) | ST 제공 HAL/LL | 외부 interrupt/event의 HAL API · C 구현 |
| [stm32h7xx_hal_flash.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_flash.c) | ST 제공 HAL/LL | Flash 메모리의 HAL API · C 구현 |
| [stm32h7xx_hal_flash_ex.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_flash_ex.c) | ST 제공 HAL/LL | Flash 메모리의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_gpio.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_gpio.c) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API · C 구현 |
| [stm32h7xx_hal_hsem.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_hsem.c) | ST 제공 HAL/LL | hardware semaphore의 HAL API · C 구현 |
| [stm32h7xx_hal_i2c.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_i2c.c) | ST 제공 HAL/LL | I2C 통신의 HAL API · C 구현 |
| [stm32h7xx_hal_i2c_ex.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_i2c_ex.c) | ST 제공 HAL/LL | I2C 통신의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_mdma.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_mdma.c) | ST 제공 HAL/LL | MDMA 데이터 전송의 HAL API · C 구현 |
| [stm32h7xx_hal_pwr.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_pwr.c) | ST 제공 HAL/LL | 전원 관리의 HAL API · C 구현 |
| [stm32h7xx_hal_pwr_ex.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_pwr_ex.c) | ST 제공 HAL/LL | 전원 관리의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_rcc.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_rcc.c) | ST 제공 HAL/LL | clock·reset의 HAL API · C 구현 |
| [stm32h7xx_hal_rcc_ex.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_rcc_ex.c) | ST 제공 HAL/LL | clock·reset의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_spi.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_spi.c) | ST 제공 HAL/LL | SPI 통신의 HAL API · C 구현 |
| [stm32h7xx_hal_spi_ex.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_spi_ex.c) | ST 제공 HAL/LL | SPI 통신의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_tim.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_tim.c) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API · C 구현 |
| [stm32h7xx_hal_tim_ex.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_tim_ex.c) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_uart.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_uart.c) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API · C 구현 |
| [stm32h7xx_hal_uart_ex.c](../../src/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_uart_ex.c) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API 확장 기능 · C 구현 |

<a id="folder-82"></a>
## `src/firmware/mcu/docs/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [F411_배선도_정리본.pdf](../../src/firmware/mcu/docs/F411_%EB%B0%B0%EC%84%A0%EB%8F%84_%EC%A0%95%EB%A6%AC%EB%B3%B8.pdf) | MCU 배선 자료 | F411·Gecko·릴레이·MEMS·UART/SWD 배선과 핀 목록을 정리한 열람용 PDF |
| [F411_배선도_정리본.pptx](../../src/firmware/mcu/docs/F411_%EB%B0%B0%EC%84%A0%EB%8F%84_%EC%A0%95%EB%A6%AC%EB%B3%B8.pptx) | MCU 배선 자료 | F411 전체 배선·전원·MEMS J1·신호·핀 목록을 정리한 편집용 슬라이드 |
| [F411_전체배선도.png](../../src/firmware/mcu/docs/F411_%EC%A0%84%EC%B2%B4%EB%B0%B0%EC%84%A0%EB%8F%84.png) | MCU 배선 자료 | F411과 Gecko·릴레이·SOS·MEMS·Digitizer·USB-UART의 전체 연결 그림 |
| [배선도.pptx](../../src/firmware/mcu/docs/%EB%B0%B0%EC%84%A0%EB%8F%84.pptx) | MCU 배선 자료 | 전원·Polygon·릴레이·SOS·MEMS·UART 연결을 기록한 원본 배선 슬라이드 |

<a id="folder-83"></a>
## `src/network/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [udp_point_protocol.cpp](../../src/network/udp_point_protocol.cpp) | PC/Jetson 제품 코드 | 점군 frame을 packet으로 분할·인코딩하고 수신 packet을 해석하는 전송 규격 · C++ 구현 |
| [udp_point_protocol.h](../../src/network/udp_point_protocol.h) | PC/Jetson 제품 코드 | 점군 frame을 packet으로 분할·인코딩하고 수신 packet을 해석하는 전송 규격 · 헤더: 선언·자료형·상수/inline 코드 |
| [udp_sender_service.cpp](../../src/network/udp_sender_service.cpp) | PC/Jetson 제품 코드 | UDP socket, 송신 대기열·worker와 전송·정지 상태 관리 · C++ 구현 |
| [udp_sender_service.h](../../src/network/udp_sender_service.h) | PC/Jetson 제품 코드 | UDP socket, 송신 대기열·worker와 전송·정지 상태 관리 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-84"></a>
## `src/processing/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [fft_backend.h](../../src/processing/fft_backend.h) | PC/Jetson 제품 코드 | FFT 길이·배치 plan과 CPU/GPU 구현이 따르는 IFftBackend 인터페이스 · 헤더: 선언·자료형·상수/inline 코드 |
| [fft_backends.cpp](../../src/processing/fft_backends.cpp) | PC/Jetson 제품 코드 | FFTW/CUDA 구현 선언과 선택 factory, 빌드하지 않은 backend의 사용 불가 처리 · C++ 구현 |
| [fft_backends.h](../../src/processing/fft_backends.h) | PC/Jetson 제품 코드 | FFTW/CUDA 구현 선언과 선택 factory, 빌드하지 않은 backend의 사용 불가 처리 · 헤더: 선언·자료형·상수/inline 코드 |
| [point_cloud_postprocessor.cpp](../../src/processing/point_cloud_postprocessor.cpp) | PC/Jetson 제품 코드 | 화면 표시용 점군 누적·수직 보간. 저장·UDP의 원본 점 계약은 유지 · C++ 구현 |
| [point_cloud_postprocessor.h](../../src/processing/point_cloud_postprocessor.h) | PC/Jetson 제품 코드 | 화면 표시용 점군 누적·수직 보간. 저장·UDP의 원본 점 계약은 유지 · 헤더: 선언·자료형·상수/inline 코드 |
| [processing_service.cpp](../../src/processing/processing_service.cpp) | PC/Jetson 제품 코드 | 신호 처리 대기열·worker·설정 변경·지연 통계와 결과 callback 관리 · C++ 구현 |
| [processing_service.h](../../src/processing/processing_service.h) | PC/Jetson 제품 코드 | 신호 처리 대기열·worker·설정 변경·지연 통계와 결과 callback 관리 · 헤더: 선언·자료형·상수/inline 코드 |
| [processing_snapshots.cpp](../../src/processing/processing_snapshots.cpp) | PC/Jetson 제품 코드 | 파형·FFT·라인·B-scan·점군 결과를 모아 화면 등에서 읽는 snapshot 제공 · C++ 구현 |
| [processing_snapshots.h](../../src/processing/processing_snapshots.h) | PC/Jetson 제품 코드 | 파형·FFT·라인·B-scan·점군 결과를 모아 화면 등에서 읽는 snapshot 제공 · 헤더: 선언·자료형·상수/inline 코드 |
| [signal_processor.cpp](../../src/processing/signal_processor.cpp) | PC/Jetson 제품 코드 | RAW 전처리·window·FFT·피크·거리·속도·좌표 계산과 GPU 배치 처리 연결 · C++ 구현 |
| [signal_processor.h](../../src/processing/signal_processor.h) | PC/Jetson 제품 코드 | RAW 전처리·window·FFT·피크·거리·속도·좌표 계산과 GPU 배치 처리 연결 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-85"></a>
## `src/processing/cpu/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [fftw_backend.cpp](../../src/processing/cpu/fftw_backend.cpp) | PC/Jetson 제품 코드 | FFTW plan 생성·메모리 관리·FFT 실행을 연결하는 CPU 구현 · C++ 구현 |

<a id="folder-86"></a>
## `src/processing/cuda/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [cuda_fft_backend.cu](../../src/processing/cuda/cuda_fft_backend.cu) | PC/Jetson 제품 코드 | cuFFT plan·GPU 메모리·FFT 실행을 연결하는 CUDA 구현 · CUDA 구현 |
| [cuda_module_policy.h](../../src/processing/cuda/cuda_module_policy.h) | PC/Jetson 제품 코드 | CUDA_MODULE_LOADING을 EAGER로 설정하는 inline 지원 함수 · 헤더: 선언·자료형·상수/inline 코드 |
| [cuda_signal_pipeline.cu](../../src/processing/cuda/cuda_signal_pipeline.cu) | PC/Jetson 제품 코드 | GPU에서 배치 전처리·FFT·피크·거리·속도 계산을 수행하고 비동기 결과 회수 · CUDA 구현 |
| [cuda_signal_pipeline.h](../../src/processing/cuda/cuda_signal_pipeline.h) | PC/Jetson 제품 코드 | GPU에서 배치 전처리·FFT·피크·거리·속도 계산을 수행하고 비동기 결과 회수 · 헤더: 선언·자료형·상수/inline 코드 |
| [cuda_signal_pipeline_stub.cpp](../../src/processing/cuda/cuda_signal_pipeline_stub.cpp) | PC/Jetson 제품 코드 | CUDA를 빌드하지 않을 때 GPU 처리 사용 불가를 반환하는 대체 구현 · C++ 구현 |

<a id="folder-87"></a>
## `src/storage/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [async_storage_service.cpp](../../src/storage/async_storage_service.cpp) | PC/Jetson 제품 코드 | 저장 대기열·writer 작업·flush·종료·오류 상태 관리 · C++ 구현 |
| [async_storage_service.h](../../src/storage/async_storage_service.h) | PC/Jetson 제품 코드 | 저장 대기열·writer 작업·flush·종료·오류 상태 관리 · 헤더: 선언·자료형·상수/inline 코드 |
| [binary_storage.cpp](../../src/storage/binary_storage.cpp) | PC/Jetson 제품 코드 | RAW·점군 바이너리 기록, RAW 파일을 읽는 RawReplayReader · C++ 구현 |
| [binary_storage.h](../../src/storage/binary_storage.h) | PC/Jetson 제품 코드 | RAW·점군 바이너리 기록, RAW 파일을 읽는 RawReplayReader · 헤더: 선언·자료형·상수/inline 코드 |
| [processing_history.cpp](../../src/storage/processing_history.cpp) | PC/Jetson 제품 코드 | 처리 설정 변경 시점·설정값 기록 및 RAW 재생용 처리 이력 읽기 · C++ 구현 |
| [processing_history.h](../../src/storage/processing_history.h) | PC/Jetson 제품 코드 | 처리 설정 변경 시점·설정값 기록 및 RAW 재생용 처리 이력 읽기 · 헤더: 선언·자료형·상수/inline 코드 |
| [writer_interfaces.h](../../src/storage/writer_interfaces.h) | PC/Jetson 제품 코드 | RAW/점군 writer 인터페이스, 세션·열기·종료 옵션, 저장 대기열 결과·상태 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-88"></a>
## `src/ui/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [main_window.cpp](../../src/ui/main_window.cpp) | PC/Jetson 제품 코드 | 전체 창·페이지·버튼·입력칸·상태 표시 구성 및 controller와의 연결 · C++ 구현 |
| [main_window.h](../../src/ui/main_window.h) | PC/Jetson 제품 코드 | 전체 창·페이지·버튼·입력칸·상태 표시 구성 및 controller와의 연결 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-89"></a>
## `src/ui/plots/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [plot_widgets.cpp](../../src/ui/plots/plot_widgets.cpp) | PC/Jetson 제품 코드 | 선 그래프·B-scan heatmap·up/down 구간 표시와 축·범위·갱신 통계 처리 · C++ 구현 |
| [plot_widgets.h](../../src/ui/plots/plot_widgets.h) | PC/Jetson 제품 코드 | 선 그래프·B-scan heatmap·up/down 구간 표시와 축·범위·갱신 통계 처리 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-90"></a>
## `src/ui/point_cloud/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [point_cloud_camera.h](../../src/ui/point_cloud/point_cloud_camera.h) | PC/Jetson 제품 코드 | 3D 카메라의 회전·이동·확대와 투영·화면 좌표 계산. 헤더 안에 구현 포함 · 헤더: 선언·자료형·상수/inline 코드 |
| [point_cloud_grid.h](../../src/ui/point_cloud/point_cloud_grid.h) | PC/Jetson 제품 코드 | 미터 단위 고정 격자 좌표·표시 범위 계산. 확대·Fit View와 관계없이 한 칸 간격을 유지 · 헤더: 선언·자료형·상수/inline 코드 |
| [point_cloud_widget.cpp](../../src/ui/point_cloud/point_cloud_widget.cpp) | PC/Jetson 제품 코드 | 3D 점군 위젯, OpenGL/대체 표시 경로와 마우스 조작 처리 · C++ 구현 |
| [point_cloud_widget.h](../../src/ui/point_cloud/point_cloud_widget.h) | PC/Jetson 제품 코드 | 3D 점군 위젯, OpenGL/대체 표시 경로와 마우스 조작 처리 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-91"></a>
## `src/ui/resources/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [README.md](../../src/ui/resources/README.md) | 시작 화면 리소스 | 로고 원본 출처와 화면 표시·배포 방법 |
| [branding.qrc](../../src/ui/resources/branding.qrc) | 시작 화면 리소스 | KOPTI 로고를 Qt 실행 파일에 포함하는 리소스 목록 |
| [kopti_logo.png](../../src/ui/resources/kopti_logo.png) | 시작 화면 리소스 | KOPTI 공식 홈페이지에서 가져온 원본 컬러 로고 |

## 목록 갱신

다음 명령은 Git 작업 공간에서 사용합니다. Jetson 소스 배포 ZIP에서는 생성된 문서를 읽으면 됩니다.
파일을 추가·이동했다면 `tools/generate_source_index.py`의 역할 설명을 먼저 갱신한 다음 실행합니다.
설명이 없는 새 파일은 오류로 표시하므로 자동으로 누락되지 않습니다.

```powershell
python tools/generate_source_index.py
python tools/generate_source_index.py --check
```

`--check`는 파일 누락·설명 누락과 생성 결과의 일치 여부를 확인하며 파일을 수정하지 않습니다.
