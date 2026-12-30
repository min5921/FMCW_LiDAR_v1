# Legacy MCU 파일별 역할 목록

[보드별 프로젝트와 등록 방법](README.md) · [Basic 소스 목록](../../../docs/source/source_file_index_ko.md)

**`legacy/firmware/mcu/` 파일 459개**를 각각 설명합니다.

파일명은 클릭하면 해당 소스로 이동합니다. `Ctrl+F`로 파일명이나 역할을 찾을 수 있습니다.
제품 코드와 MCU 코드, ST/ARM 제공 코드를 구분했습니다. 제공 파일의 존재가 실제 기능 사용을 뜻하지는 않습니다.
Git 대상 소스를 기준으로 하며 삭제된 옛 경로·빌드 산출물·개인 indexer 설정은 제외합니다.

| 분류 | 파일 수 |
|---|---:|
| ARM/ST 제공 CMSIS | 87 |
| Gecko MCU 설정/테스트 | 79 |
| MCU 배선 자료 | 4 |
| MCU 설정/문서 | 11 |
| MCU 시작 코드 | 3 |
| MCU 프로젝트 코드 | 89 |
| ST 제공 HAL/LL | 174 |
| 안내 문서 | 1 |
| 제공 코드의 라이선스 | 11 |

## 폴더 바로가기

- [legacy/firmware/mcu](#folder-1)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS](#folder-2)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/.settings](#folder-3)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc](#folder-4)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src](#folder-5)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Startup](#folder-6)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS](#folder-7)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx](#folder-8)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx/Include](#folder-9)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include](#folder-10)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver](#folder-11)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc](#folder-12)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/Legacy](#folder-13)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src](#folder-14)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/diagnostics/vref_compare](#folder-15)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/docs](#folder-16)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/tests](#folder-17)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/tests/support](#folder-18)
- [legacy/firmware/mcu/FMCW_F411_GeckoMEMS/tools](#folder-19)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS](#folder-20)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS/.settings](#folder-21)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc](#folder-22)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src](#folder-23)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Startup](#folder-24)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS](#folder-25)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32G4xx](#folder-26)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32G4xx/Include](#folder-27)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include](#folder-28)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver](#folder-29)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc](#folder-30)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/Legacy](#folder-31)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src](#folder-32)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS/docs](#folder-33)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS/tests](#folder-34)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS/tests/support](#folder-35)
- [legacy/firmware/mcu/FMCW_G474_GeckoMEMS/tools](#folder-36)
- [legacy/firmware/mcu/FMCW_LiDAR_MCU](#folder-37)
- [legacy/firmware/mcu/FMCW_LiDAR_MCU/.settings](#folder-38)
- [legacy/firmware/mcu/FMCW_LiDAR_MCU/Core/Inc](#folder-39)
- [legacy/firmware/mcu/FMCW_LiDAR_MCU/Core/Src](#folder-40)
- [legacy/firmware/mcu/FMCW_LiDAR_MCU/Core/Startup](#folder-41)
- [legacy/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS](#folder-42)
- [legacy/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Device/ST/STM32H7xx](#folder-43)
- [legacy/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Device/ST/STM32H7xx/Include](#folder-44)
- [legacy/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include](#folder-45)
- [legacy/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver](#folder-46)
- [legacy/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc](#folder-47)
- [legacy/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/Legacy](#folder-48)
- [legacy/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src](#folder-49)
- [legacy/firmware/mcu/docs](#folder-50)

<a id="folder-1"></a>
## `legacy/firmware/mcu/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [README.md](README.md) | 안내 문서 | Legacy 보드별 프로젝트와 CubeIDE 등록, 태그 조회 안내 |

<a id="folder-2"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [.cproject](FMCW_F411_GeckoMEMS/.cproject) | Gecko MCU 설정/테스트 | CubeIDE compiler·linker·빌드 구성 |
| [.gitignore](FMCW_F411_GeckoMEMS/.gitignore) | Gecko MCU 설정/테스트 | F411 빌드 산출물·Python cache·IDE 개인 설정의 Git 제외 규칙 |
| [.mxproject](FMCW_F411_GeckoMEMS/.mxproject) | Gecko MCU 설정/테스트 | CubeMX 생성 프로젝트 메타데이터 |
| [.project](FMCW_F411_GeckoMEMS/.project) | Gecko MCU 설정/테스트 | CubeIDE 프로젝트 등록 |
| [CMakeLists.txt](FMCW_F411_GeckoMEMS/CMakeLists.txt) | Gecko MCU 설정/테스트 | F411 fast/slow·MEMS 단독 호스트 테스트와 Arm firmware 빌드 구성 |
| [FMCW_F411_GeckoMEMS Debug.launch](FMCW_F411_GeckoMEMS/FMCW_F411_GeckoMEMS%20Debug.launch) | Gecko MCU 설정/테스트 | CubeIDE F411 ST-LINK 디버그 실행 구성 |
| [FMCW_F411_GeckoMEMS.ioc](FMCW_F411_GeckoMEMS/FMCW_F411_GeckoMEMS.ioc) | Gecko MCU 설정/테스트 | WeAct F411 CubeMX 핀·96 MHz 클록·주변장치 설정 |
| [README.md](FMCW_F411_GeckoMEMS/README.md) | Gecko MCU 설정/테스트 | WeAct F411 프로젝트 열기·기록·UART·fast/slow 운전 및 테스트 안내 |
| [STM32F411CEUX_FLASH.ld](FMCW_F411_GeckoMEMS/STM32F411CEUX_FLASH.ld) | Gecko MCU 설정/테스트 | F411 512 KiB Flash·128 KiB RAM 코드·데이터 배치 |
| [STM32F411CEUX_RAM.ld](FMCW_F411_GeckoMEMS/STM32F411CEUX_RAM.ld) | Gecko MCU 설정/테스트 | F411 RAM 실행 메모리 배치 |
| [build.ps1](FMCW_F411_GeckoMEMS/build.ps1) | Gecko MCU 설정/테스트 | F411 fast/slow 프로파일의 호스트 테스트·Arm 빌드 도구 |

<a id="folder-3"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/.settings/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [org.eclipse.core.resources.prefs](FMCW_F411_GeckoMEMS/.settings/org.eclipse.core.resources.prefs) | Gecko MCU 설정/테스트 | IDE 리소스 인코딩 설정 |
| [stm32cubeide.project.prefs](FMCW_F411_GeckoMEMS/.settings/stm32cubeide.project.prefs) | Gecko MCU 설정/테스트 | CubeIDE 프로젝트 설정 |

<a id="folder-4"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Inc/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [app.h](FMCW_F411_GeckoMEMS/Core/Inc/app.h) | MCU 프로젝트 코드 | UART 명령·STATUS 응답과 스캔 상태를 연결하는 주 루프 · 헤더: 선언·자료형·상수/inline 코드 |
| [board_f411.h](FMCW_F411_GeckoMEMS/Core/Inc/board_f411.h) | MCU 프로젝트 코드 | Gecko·SOS·B-trigger와 MEMS DAC·DMA·램프를 WeAct F411 GPIO·타이머에 연결 · 헤더: 선언·자료형·상수/inline 코드 |
| [board_profile.h](FMCW_F411_GeckoMEMS/Core/Inc/board_profile.h) | MCU 프로젝트 코드 | 24개 Y 위치, 25 SOS 슬롯, 속도·지연·전원 제어 프로파일 · 헤더: 선언·자료형·상수/inline 코드 |
| [console_queue.h](FMCW_F411_GeckoMEMS/Core/Inc/console_queue.h) | MCU 프로젝트 코드 | UART 비동기 송수신 큐와 수신 오류 복구 · 헤더: 선언·자료형·상수/inline 코드 |
| [dma.h](FMCW_F411_GeckoMEMS/Core/Inc/dma.h) | MCU 프로젝트 코드 | SPI1 24-bit DAC 전송용 DMA2 Stream3·Channel3 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [gpio.h](FMCW_F411_GeckoMEMS/Core/Inc/gpio.h) | MCU 프로젝트 코드 | CubeMX 생성 GPIO 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [iwdg.h](FMCW_F411_GeckoMEMS/Core/Inc/iwdg.h) | MCU 프로젝트 코드 | 독립 watchdog 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [main.h](FMCW_F411_GeckoMEMS/Core/Inc/main.h) | MCU 프로젝트 코드 | F411 보드·96 MHz 클록·주변장치 초기화 후 App_Init/App_Poll 실행 · 헤더: 선언·자료형·상수/inline 코드 |
| [scan_commands.h](FMCW_F411_GeckoMEMS/Core/Inc/scan_commands.h) | MCU 프로젝트 코드 | DELAY 명령과 절대값·상대값 파싱 · 헤더: 선언·자료형·상수/inline 코드 |
| [scan_controller.h](FMCW_F411_GeckoMEMS/Core/Inc/scan_controller.h) | MCU 프로젝트 코드 | 시작·속도 대기·SOS 동기·라인 진행·정지·오류 상태 제어 · 헤더: 선언·자료형·상수/inline 코드 |
| [spi.h](FMCW_F411_GeckoMEMS/Core/Inc/spi.h) | MCU 프로젝트 코드 | MEMS DAC용 SPI 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_conf.h](FMCW_F411_GeckoMEMS/Core/Inc/stm32f4xx_hal_conf.h) | MCU 프로젝트 코드 | 사용할 F4 HAL 모듈과 25 MHz HSE 등 보드 상수 설정 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_it.h](FMCW_F411_GeckoMEMS/Core/Inc/stm32f4xx_it.h) | MCU 프로젝트 코드 | F4 UART·SOS·감시·MEMS 램프 interrupt 연결 · 헤더: 선언·자료형·상수/inline 코드 |
| [tim.h](FMCW_F411_GeckoMEMS/Core/Inc/tim.h) | MCU 프로젝트 코드 | 기준 PWM·SOS/B-trigger·FCLK·1 us 시각·감시·50 us 램프 타이머 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [uart_console.h](FMCW_F411_GeckoMEMS/Core/Inc/uart_console.h) | MCU 프로젝트 코드 | USART1 명령 수신·응답 전송과 UART 오류 처리 · 헤더: 선언·자료형·상수/inline 코드 |
| [usart.h](FMCW_F411_GeckoMEMS/Core/Inc/usart.h) | MCU 프로젝트 코드 | PA9/PA10 USART1 115200 8-N-1 초기화 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-5"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Src/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [app.c](FMCW_F411_GeckoMEMS/Core/Src/app.c) | MCU 프로젝트 코드 | UART 명령·STATUS 응답과 스캔 상태를 연결하는 주 루프 · C 구현 |
| [board_f411.c](FMCW_F411_GeckoMEMS/Core/Src/board_f411.c) | MCU 프로젝트 코드 | Gecko·SOS·B-trigger와 MEMS DAC·DMA·램프를 WeAct F411 GPIO·타이머에 연결 · C 구현 |
| [board_profile.c](FMCW_F411_GeckoMEMS/Core/Src/board_profile.c) | MCU 프로젝트 코드 | 24개 Y 위치, 25 SOS 슬롯, 속도·지연·전원 제어 프로파일 · C 구현 |
| [console_queue.c](FMCW_F411_GeckoMEMS/Core/Src/console_queue.c) | MCU 프로젝트 코드 | UART 비동기 송수신 큐와 수신 오류 복구 · C 구현 |
| [dma.c](FMCW_F411_GeckoMEMS/Core/Src/dma.c) | MCU 프로젝트 코드 | SPI1 24-bit DAC 전송용 DMA2 Stream3·Channel3 초기화 · C 구현 |
| [gpio.c](FMCW_F411_GeckoMEMS/Core/Src/gpio.c) | MCU 프로젝트 코드 | CubeMX 생성 GPIO 초기화 · C 구현 |
| [iwdg.c](FMCW_F411_GeckoMEMS/Core/Src/iwdg.c) | MCU 프로젝트 코드 | 독립 watchdog 초기화 · C 구현 |
| [main.c](FMCW_F411_GeckoMEMS/Core/Src/main.c) | MCU 프로젝트 코드 | F411 보드·96 MHz 클록·주변장치 초기화 후 App_Init/App_Poll 실행 · C 구현 |
| [scan_commands.c](FMCW_F411_GeckoMEMS/Core/Src/scan_commands.c) | MCU 프로젝트 코드 | DELAY 명령과 절대값·상대값 파싱 · C 구현 |
| [scan_controller.c](FMCW_F411_GeckoMEMS/Core/Src/scan_controller.c) | MCU 프로젝트 코드 | 시작·속도 대기·SOS 동기·라인 진행·정지·오류 상태 제어 · C 구현 |
| [spi.c](FMCW_F411_GeckoMEMS/Core/Src/spi.c) | MCU 프로젝트 코드 | MEMS DAC용 SPI 초기화 · C 구현 |
| [stm32f4xx_hal_msp.c](FMCW_F411_GeckoMEMS/Core/Src/stm32f4xx_hal_msp.c) | MCU 프로젝트 코드 | F4 주변장치의 핀·클록·interrupt 초기화 연결 · C 구현 |
| [stm32f4xx_it.c](FMCW_F411_GeckoMEMS/Core/Src/stm32f4xx_it.c) | MCU 프로젝트 코드 | F4 UART·SOS·감시·MEMS 램프 interrupt 연결 · C 구현 |
| [syscalls.c](FMCW_F411_GeckoMEMS/Core/Src/syscalls.c) | MCU 프로젝트 코드 | C runtime 시스템 함수 연결 · C 구현 |
| [sysmem.c](FMCW_F411_GeckoMEMS/Core/Src/sysmem.c) | MCU 프로젝트 코드 | C runtime heap 메모리 지원 · C 구현 |
| [system_stm32f4xx.c](FMCW_F411_GeckoMEMS/Core/Src/system_stm32f4xx.c) | MCU 프로젝트 코드 | F411 시스템 초기화와 클록 정보 · C 구현 |
| [tim.c](FMCW_F411_GeckoMEMS/Core/Src/tim.c) | MCU 프로젝트 코드 | 기준 PWM·SOS/B-trigger·FCLK·1 us 시각·감시·50 us 램프 타이머 초기화 · C 구현 |
| [uart_console.c](FMCW_F411_GeckoMEMS/Core/Src/uart_console.c) | MCU 프로젝트 코드 | USART1 명령 수신·응답 전송과 UART 오류 처리 · C 구현 |
| [usart.c](FMCW_F411_GeckoMEMS/Core/Src/usart.c) | MCU 프로젝트 코드 | PA9/PA10 USART1 115200 8-N-1 초기화 · C 구현 |

<a id="folder-6"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Core/Startup/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [startup_stm32f411ceux.s](FMCW_F411_GeckoMEMS/Core/Startup/startup_stm32f411ceux.s) | MCU 시작 코드 | 리셋 후 실행 시작과 STM32F411 interrupt vector 정의 |

<a id="folder-7"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](FMCW_F411_GeckoMEMS/Drivers/CMSIS/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-8"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.md](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx/LICENSE.md) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |
| [LICENSE.txt](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-9"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx/Include/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32f411xe.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx/Include/stm32f411xe.h) | ARM/ST 제공 CMSIS | STM32F411xE register·주변장치·interrupt 정의 · 헤더 |
| [stm32f4xx.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx/Include/stm32f4xx.h) | ARM/ST 제공 CMSIS | STM32F4 장치 정의와 HAL 연결 · 헤더 |
| [system_stm32f4xx.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32F4xx/Include/system_stm32f4xx.h) | ARM/ST 제공 CMSIS | F4 SystemInit·SystemCoreClock 선언 · 헤더 |

<a id="folder-10"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [cachel1_armv7.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/cachel1_armv7.h) | ARM/ST 제공 CMSIS | Armv7 L1 cache 제어 지원 (공급 패키지에 함께 포함) · 헤더 |
| [cmsis_armcc.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/cmsis_armcc.h) | ARM/ST 제공 CMSIS | Arm Compiler용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_armclang.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/cmsis_armclang.h) | ARM/ST 제공 CMSIS | Arm Clang용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_armclang_ltm.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/cmsis_armclang_ltm.h) | ARM/ST 제공 CMSIS | Arm Clang LTM용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_compiler.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/cmsis_compiler.h) | ARM/ST 제공 CMSIS | compiler별 CMSIS 지원 헤더 선택 · 헤더 |
| [cmsis_gcc.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/cmsis_gcc.h) | ARM/ST 제공 CMSIS | GCC용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_iccarm.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/cmsis_iccarm.h) | ARM/ST 제공 CMSIS | IAR용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_version.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/cmsis_version.h) | ARM/ST 제공 CMSIS | CMSIS 버전 상수 · 헤더 |
| [core_armv81mml.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_armv81mml.h) | ARM/ST 제공 CMSIS | armv81mml CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_armv8mbl.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_armv8mbl.h) | ARM/ST 제공 CMSIS | armv8mbl CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_armv8mml.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_armv8mml.h) | ARM/ST 제공 CMSIS | armv8mml CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm0.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm0.h) | ARM/ST 제공 CMSIS | cm0 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm0plus.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm0plus.h) | ARM/ST 제공 CMSIS | cm0plus CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm1.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm1.h) | ARM/ST 제공 CMSIS | cm1 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm23.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm23.h) | ARM/ST 제공 CMSIS | cm23 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm3.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm3.h) | ARM/ST 제공 CMSIS | cm3 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm33.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm33.h) | ARM/ST 제공 CMSIS | cm33 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm35p.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm35p.h) | ARM/ST 제공 CMSIS | cm35p CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm4.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm4.h) | ARM/ST 제공 CMSIS | cm4 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm55.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm55.h) | ARM/ST 제공 CMSIS | cm55 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm7.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm7.h) | ARM/ST 제공 CMSIS | cm7 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm85.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_cm85.h) | ARM/ST 제공 CMSIS | cm85 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_sc000.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_sc000.h) | ARM/ST 제공 CMSIS | sc000 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_sc300.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_sc300.h) | ARM/ST 제공 CMSIS | sc300 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_starmc1.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/core_starmc1.h) | ARM/ST 제공 CMSIS | starmc1 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [mpu_armv7.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/mpu_armv7.h) | ARM/ST 제공 CMSIS | armv7 계열 MPU 메모리 보호 설정 지원 · 헤더 |
| [mpu_armv8.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/mpu_armv8.h) | ARM/ST 제공 CMSIS | armv8 계열 MPU 메모리 보호 설정 지원 · 헤더 |
| [pac_armv81.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/pac_armv81.h) | ARM/ST 제공 CMSIS | Armv8.1 pointer authentication 제어 지원 (공급 패키지에 함께 포함) · 헤더 |
| [pmu_armv8.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/pmu_armv8.h) | ARM/ST 제공 CMSIS | Armv8 성능 계수기 제어 지원 (공급 패키지에 함께 포함) · 헤더 |
| [tz_context.h](FMCW_F411_GeckoMEMS/Drivers/CMSIS/Include/tz_context.h) | ARM/ST 제공 CMSIS | TrustZone context 관리 인터페이스 (공급 패키지에 함께 포함) · 헤더 |

<a id="folder-11"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.md](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/LICENSE.md) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |
| [LICENSE.txt](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-12"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32f4xx_hal.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal.h) | ST 제공 HAL/LL | HAL 공통 초기화·tick 등 기반 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_cortex.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_cortex.h) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_def.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_def.h) | ST 제공 HAL/LL | 공통 HAL 자료형·상수·매크로의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_dma.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_dma.h) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_dma_ex.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_dma_ex.h) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_exti.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_exti.h) | ST 제공 HAL/LL | 외부 interrupt/event의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_flash.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_flash.h) | ST 제공 HAL/LL | Flash 메모리의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_flash_ex.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_flash_ex.h) | ST 제공 HAL/LL | Flash 메모리의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_flash_ramfunc.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_flash_ramfunc.h) | ST 제공 HAL/LL | Flash 관련 RAM 실행 함수의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_gpio.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_gpio.h) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_gpio_ex.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_gpio_ex.h) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_iwdg.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_iwdg.h) | ST 제공 HAL/LL | 독립 watchdog의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_pwr.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_pwr.h) | ST 제공 HAL/LL | 전원 관리의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_pwr_ex.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_pwr_ex.h) | ST 제공 HAL/LL | 전원 관리의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_rcc.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_rcc.h) | ST 제공 HAL/LL | clock·reset의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_rcc_ex.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_rcc_ex.h) | ST 제공 HAL/LL | clock·reset의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_spi.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_spi.h) | ST 제공 HAL/LL | SPI 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_tim.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_tim.h) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_tim_ex.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_tim_ex.h) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_hal_uart.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal_uart.h) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_bus.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_bus.h) | ST 제공 HAL/LL | bus와 주변장치 clock의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_cortex.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_cortex.h) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_dma.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_dma.h) | ST 제공 HAL/LL | DMA 데이터 전송의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_exti.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_exti.h) | ST 제공 HAL/LL | 외부 interrupt/event의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_gpio.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_gpio.h) | ST 제공 HAL/LL | GPIO pin 입출력의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_iwdg.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_iwdg.h) | ST 제공 HAL/LL | 독립 watchdog의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_pwr.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_pwr.h) | ST 제공 HAL/LL | 전원 관리의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_rcc.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_rcc.h) | ST 제공 HAL/LL | clock·reset의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_spi.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_spi.h) | ST 제공 HAL/LL | SPI 통신의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_system.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_system.h) | ST 제공 HAL/LL | system 제어의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_tim.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_tim.h) | ST 제공 HAL/LL | timer·PWM·capture의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_usart.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_usart.h) | ST 제공 HAL/LL | USART 직렬 통신의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32f4xx_ll_utils.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_ll_utils.h) | ST 제공 HAL/LL | 저수준 초기화·시간·clock 지원의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-13"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/Legacy/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32_hal_legacy.h](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Inc/Legacy/stm32_hal_legacy.h) | ST 제공 HAL/LL | 이전 HAL 이름과의 호환 매크로·정의 |

<a id="folder-14"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32f4xx_hal.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal.c) | ST 제공 HAL/LL | HAL 공통 초기화·tick 등 기반 기능 · C 구현 |
| [stm32f4xx_hal_cortex.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_cortex.c) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 HAL API · C 구현 |
| [stm32f4xx_hal_dma.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_dma.c) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API · C 구현 |
| [stm32f4xx_hal_dma_ex.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_dma_ex.c) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API 확장 기능 · C 구현 |
| [stm32f4xx_hal_exti.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_exti.c) | ST 제공 HAL/LL | 외부 interrupt/event의 HAL API · C 구현 |
| [stm32f4xx_hal_flash.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash.c) | ST 제공 HAL/LL | Flash 메모리의 HAL API · C 구현 |
| [stm32f4xx_hal_flash_ex.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash_ex.c) | ST 제공 HAL/LL | Flash 메모리의 HAL API 확장 기능 · C 구현 |
| [stm32f4xx_hal_flash_ramfunc.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash_ramfunc.c) | ST 제공 HAL/LL | Flash 관련 RAM 실행 함수의 HAL API · C 구현 |
| [stm32f4xx_hal_gpio.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_gpio.c) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API · C 구현 |
| [stm32f4xx_hal_iwdg.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_iwdg.c) | ST 제공 HAL/LL | 독립 watchdog의 HAL API · C 구현 |
| [stm32f4xx_hal_pwr.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_pwr.c) | ST 제공 HAL/LL | 전원 관리의 HAL API · C 구현 |
| [stm32f4xx_hal_pwr_ex.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_pwr_ex.c) | ST 제공 HAL/LL | 전원 관리의 HAL API 확장 기능 · C 구현 |
| [stm32f4xx_hal_rcc.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_rcc.c) | ST 제공 HAL/LL | clock·reset의 HAL API · C 구현 |
| [stm32f4xx_hal_rcc_ex.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_rcc_ex.c) | ST 제공 HAL/LL | clock·reset의 HAL API 확장 기능 · C 구현 |
| [stm32f4xx_hal_spi.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_spi.c) | ST 제공 HAL/LL | SPI 통신의 HAL API · C 구현 |
| [stm32f4xx_hal_tim.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_tim.c) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API · C 구현 |
| [stm32f4xx_hal_tim_ex.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_tim_ex.c) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API 확장 기능 · C 구현 |
| [stm32f4xx_hal_uart.c](FMCW_F411_GeckoMEMS/Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_uart.c) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API · C 구현 |

<a id="folder-15"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/diagnostics/vref_compare/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [CMakeLists.txt](FMCW_F411_GeckoMEMS/diagnostics/vref_compare/CMakeLists.txt) | Gecko MCU 설정/테스트 | F411 QUIET·REPEAT 진단용 호스트 테스트 빌드 설정 |
| [README_ko.md](FMCW_F411_GeckoMEMS/diagnostics/vref_compare/README_ko.md) | Gecko MCU 설정/테스트 | 중앙 고정 상태에서 SPI 반복 전송 여부에 따른 Vref 변화를 비교하는 방법 |
| [build.py](FMCW_F411_GeckoMEMS/diagnostics/vref_compare/build.py) | Gecko MCU 설정/테스트 | 준비한 두 진단용 소스를 검증하고 ELF·BIN·HEX 빌드 |
| [check.py](FMCW_F411_GeckoMEMS/diagnostics/vref_compare/check.py) | Gecko MCU 설정/테스트 | Cortex-M4 모델에서 고정 바이어스, SPI 전송 횟수와 출력 활성화 순서 검증 |
| [prepare.py](FMCW_F411_GeckoMEMS/diagnostics/vref_compare/prepare.py) | Gecko MCU 설정/테스트 | 원본을 보존하고 QUIET·REPEAT 소스 복사본과 변경 명세 생성 |
| [vref_app_test.c](FMCW_F411_GeckoMEMS/diagnostics/vref_compare/vref_app_test.c) | Gecko MCU 설정/테스트 | UART 진단 식별자, Y 범위 제한, 시작·정지·오류 복구 검사 |
| [vref_sequence_test.c](FMCW_F411_GeckoMEMS/diagnostics/vref_compare/vref_sequence_test.c) | Gecko MCU 설정/테스트 | Cortex-M4 모델에서 실행하는 Gecko 및 MEMS 단독 진단 시나리오 |

<a id="folder-16"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/docs/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [sos_commit_ko.md](FMCW_F411_GeckoMEMS/docs/sos_commit_ko.md) | Gecko MCU 설정/테스트 | MEMS 다음 위치 사전 기록·SOS 출력 갱신 순서와 SPI·B-trigger 실측 방법 |
| [wiring_ko.md](FMCW_F411_GeckoMEMS/docs/wiring_ko.md) | Gecko MCU 설정/테스트 | WeAct F411의 전원·UART·Gecko·MEMS 배선과 G474 대비 핀 변경 안내 |
| [y_range_ko.md](FMCW_F411_GeckoMEMS/docs/y_range_ko.md) | Gecko MCU 설정/테스트 | F411 YAMP UART 명령·GUI 범위 조절과 프레임 복귀 시 적용 규약 |

<a id="folder-17"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/tests/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [check_mems_sequence.py](FMCW_F411_GeckoMEMS/tests/check_mems_sequence.py) | Gecko MCU 설정/테스트 | MEMS SPI·Enable·filter clock·램프 이동 순서를 Cortex-M4에서 검사 |
| [check_sos_blanking.py](FMCW_F411_GeckoMEMS/tests/check_sos_blanking.py) | Gecko MCU 설정/테스트 | SOS 차단·재준비 타이밍 레지스터 회귀 검증 |
| [mems_only_sequence_test.c](FMCW_F411_GeckoMEMS/tests/mems_only_sequence_test.c) | Gecko MCU 설정/테스트 | 실제 F411 MEMS 단독 모드의 GPIO·DAC·내부 tick 레지스터 검사 |
| [mems_only_tests.c](FMCW_F411_GeckoMEMS/tests/mems_only_tests.c) | Gecko MCU 설정/테스트 | Gecko·SOS·B-trigger 없이 MEMS만 시작·반복·정지하는 상태 테스트 |
| [mems_sequence_test.c](FMCW_F411_GeckoMEMS/tests/mems_sequence_test.c) | Gecko MCU 설정/테스트 | 실제 MEMS 보드 코드와 상태 단계의 레지스터 검사 fixture |
| [preload_sequence_test.c](FMCW_F411_GeckoMEMS/tests/preload_sequence_test.c) | Gecko MCU 설정/테스트 | F411 DAC 사전 기록·SOS 동시 갱신·STOP 복귀와 오류 전송 검사 |
| [range_sequence_test.c](FMCW_F411_GeckoMEMS/tests/range_sequence_test.c) | Gecko MCU 설정/테스트 | 실제 F411 사전 기록·SOS·복귀 경로에서 Y 범위 변경 시점과 DAC 출력 검사 |
| [scan_controller_tests.c](FMCW_F411_GeckoMEMS/tests/scan_controller_tests.c) | Gecko MCU 설정/테스트 | 스캔 상태·프레임·지연·오류 제어 호스트 테스트 |
| [slow_mems_sequence_test.c](FMCW_F411_GeckoMEMS/tests/slow_mems_sequence_test.c) | Gecko MCU 설정/테스트 | 100 ms/슬롯·80 ms 램프의 F411 slow 프로파일 레지스터 검사 |
| [sos_blanking_test.c](FMCW_F411_GeckoMEMS/tests/sos_blanking_test.c) | Gecko MCU 설정/테스트 | SOS 차단·재준비 호스트 테스트 |
| [test_f411_gui.py](FMCW_F411_GeckoMEMS/tests/test_f411_gui.py) | Gecko MCU 설정/테스트 | F411 테스트 GUI의 작업 요청·상태 표시 검증 |
| [test_f411_uart.py](FMCW_F411_GeckoMEMS/tests/test_f411_uart.py) | Gecko MCU 설정/테스트 | F411 UART 응답·명령 큐·MEMS 단독 모드 검증 |
| [uart_console_tests.c](FMCW_F411_GeckoMEMS/tests/uart_console_tests.c) | Gecko MCU 설정/테스트 | UART 명령·응답·오류 복구 호스트 테스트 |

<a id="folder-18"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/tests/support/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [main.h](FMCW_F411_GeckoMEMS/tests/support/main.h) | Gecko MCU 설정/테스트 | 호스트 보드 테스트용 HAL 선언 |
| [usart.h](FMCW_F411_GeckoMEMS/tests/support/usart.h) | Gecko MCU 설정/테스트 | 호스트 UART 테스트용 USART 선언 |

<a id="folder-19"></a>
## `legacy/firmware/mcu/FMCW_F411_GeckoMEMS/tools/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [f411_test.py](FMCW_F411_GeckoMEMS/tools/f411_test.py) | Gecko MCU 설정/테스트 | F411 UART 테스트 GUI·CLI와 가상 MCU 실행 |
| [f411_uart.py](FMCW_F411_GeckoMEMS/tools/f411_uart.py) | Gecko MCU 설정/테스트 | F411 UART 명령·상태 해석, 연결과 가상 MCU·MEMS 단독 모드 |
| [requirements.txt](FMCW_F411_GeckoMEMS/tools/requirements.txt) | Gecko MCU 설정/테스트 | Python UART 테스트 프로그램의 의존성 |
| [run_test_gui.cmd](FMCW_F411_GeckoMEMS/tools/run_test_gui.cmd) | Gecko MCU 설정/테스트 | F411 UART 테스트 GUI 실행 |

<a id="folder-20"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [.cproject](FMCW_G474_GeckoMEMS/.cproject) | Gecko MCU 설정/테스트 | CubeIDE compiler·linker·빌드 구성 |
| [.mxproject](FMCW_G474_GeckoMEMS/.mxproject) | Gecko MCU 설정/테스트 | CubeMX 생성 프로젝트 메타데이터 |
| [.project](FMCW_G474_GeckoMEMS/.project) | Gecko MCU 설정/테스트 | CubeIDE 프로젝트 등록 |
| [CMakeLists.txt](FMCW_G474_GeckoMEMS/CMakeLists.txt) | Gecko MCU 설정/테스트 | 호스트 스캔 상태 테스트와 Arm firmware 빌드 구성 |
| [FMCW_G474_GeckoMEMS Debug.cfg](FMCW_G474_GeckoMEMS/FMCW_G474_GeckoMEMS%20Debug.cfg) | Gecko MCU 설정/테스트 | G474 디버거 연결 설정 |
| [FMCW_G474_GeckoMEMS Debug.launch](FMCW_G474_GeckoMEMS/FMCW_G474_GeckoMEMS%20Debug.launch) | Gecko MCU 설정/테스트 | CubeIDE G474 디버그 실행 구성 |
| [FMCW_G474_GeckoMEMS.ioc](FMCW_G474_GeckoMEMS/FMCW_G474_GeckoMEMS.ioc) | Gecko MCU 설정/테스트 | G474 CubeMX 핀·클록·주변장치 설정 |
| [README.md](FMCW_G474_GeckoMEMS/README.md) | Gecko MCU 설정/테스트 | Gecko MCU 핀·타이밍·UART·테스트 프로그램 사용 안내 |
| [STM32G474CEUX_FLASH.ld](FMCW_G474_GeckoMEMS/STM32G474CEUX_FLASH.ld) | Gecko MCU 설정/테스트 | G474 Flash 코드·데이터 메모리 배치 |
| [STM32G474CEUX_RAM.ld](FMCW_G474_GeckoMEMS/STM32G474CEUX_RAM.ld) | Gecko MCU 설정/테스트 | G474 RAM 실행 메모리 배치 |
| [build.ps1](FMCW_G474_GeckoMEMS/build.ps1) | Gecko MCU 설정/테스트 | G474 호스트 테스트·Arm 빌드를 실행하는 PowerShell 도구 |

<a id="folder-21"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/.settings/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [org.eclipse.core.resources.prefs](FMCW_G474_GeckoMEMS/.settings/org.eclipse.core.resources.prefs) | Gecko MCU 설정/테스트 | IDE 리소스 인코딩 설정 |
| [stm32cubeide.project.prefs](FMCW_G474_GeckoMEMS/.settings/stm32cubeide.project.prefs) | Gecko MCU 설정/테스트 | CubeIDE 프로젝트 설정 |

<a id="folder-22"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Inc/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [app.h](FMCW_G474_GeckoMEMS/Core/Inc/app.h) | MCU 프로젝트 코드 | UART 명령·STATUS 응답과 스캔 상태를 연결하는 주 루프 · 헤더: 선언·자료형·상수/inline 코드 |
| [board_g474.h](FMCW_G474_GeckoMEMS/Core/Inc/board_g474.h) | MCU 프로젝트 코드 | Gecko 전원·Enable·SOS·B-trigger·MEMS DAC를 실제 G474 GPIO와 타이머에 연결 · 헤더: 선언·자료형·상수/inline 코드 |
| [board_profile.h](FMCW_G474_GeckoMEMS/Core/Inc/board_profile.h) | MCU 프로젝트 코드 | 24개 Y 위치, 25 SOS 슬롯, 속도·지연·전원 제어 프로파일 · 헤더: 선언·자료형·상수/inline 코드 |
| [console_queue.h](FMCW_G474_GeckoMEMS/Core/Inc/console_queue.h) | MCU 프로젝트 코드 | UART 비동기 송수신 큐와 수신 오류 복구 · 헤더: 선언·자료형·상수/inline 코드 |
| [dma.h](FMCW_G474_GeckoMEMS/Core/Inc/dma.h) | MCU 프로젝트 코드 | MEMS SPI 전송용 DMA1·DMAMUX 클록 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [gpio.h](FMCW_G474_GeckoMEMS/Core/Inc/gpio.h) | MCU 프로젝트 코드 | CubeMX 생성 GPIO 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [iwdg.h](FMCW_G474_GeckoMEMS/Core/Inc/iwdg.h) | MCU 프로젝트 코드 | 독립 watchdog 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [main.h](FMCW_G474_GeckoMEMS/Core/Inc/main.h) | MCU 프로젝트 코드 | G474 보드 초기화 후 App_Init/App_Poll 실행 · 헤더: 선언·자료형·상수/inline 코드 |
| [scan_commands.h](FMCW_G474_GeckoMEMS/Core/Inc/scan_commands.h) | MCU 프로젝트 코드 | DELAY 명령과 절대값·상대값 파싱 · 헤더: 선언·자료형·상수/inline 코드 |
| [scan_controller.h](FMCW_G474_GeckoMEMS/Core/Inc/scan_controller.h) | MCU 프로젝트 코드 | 시작·속도 대기·SOS 동기·라인 진행·정지·오류 상태 제어 · 헤더: 선언·자료형·상수/inline 코드 |
| [spi.h](FMCW_G474_GeckoMEMS/Core/Inc/spi.h) | MCU 프로젝트 코드 | MEMS DAC용 SPI 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_conf.h](FMCW_G474_GeckoMEMS/Core/Inc/stm32g4xx_hal_conf.h) | MCU 프로젝트 코드 | 사용할 G4 HAL 모듈 설정 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_it.h](FMCW_G474_GeckoMEMS/Core/Inc/stm32g4xx_it.h) | MCU 프로젝트 코드 | G4 UART·타이머·SOS interrupt 연결 · 헤더: 선언·자료형·상수/inline 코드 |
| [tim.h](FMCW_G474_GeckoMEMS/Core/Inc/tim.h) | MCU 프로젝트 코드 | PWM·SOS 입력·지연 B-trigger·감시 타이머 초기화 · 헤더: 선언·자료형·상수/inline 코드 |
| [uart_console.h](FMCW_G474_GeckoMEMS/Core/Inc/uart_console.h) | MCU 프로젝트 코드 | USART1 명령 수신·응답 전송과 UART 오류 처리 · 헤더: 선언·자료형·상수/inline 코드 |
| [usart.h](FMCW_G474_GeckoMEMS/Core/Inc/usart.h) | MCU 프로젝트 코드 | PA9/PA10 USART1 115200 8-N-1 초기화 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-23"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Src/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [app.c](FMCW_G474_GeckoMEMS/Core/Src/app.c) | MCU 프로젝트 코드 | UART 명령·STATUS 응답과 스캔 상태를 연결하는 주 루프 · C 구현 |
| [board_g474.c](FMCW_G474_GeckoMEMS/Core/Src/board_g474.c) | MCU 프로젝트 코드 | Gecko 전원·Enable·SOS·B-trigger·MEMS DAC를 실제 G474 GPIO와 타이머에 연결 · C 구현 |
| [board_profile.c](FMCW_G474_GeckoMEMS/Core/Src/board_profile.c) | MCU 프로젝트 코드 | 24개 Y 위치, 25 SOS 슬롯, 속도·지연·전원 제어 프로파일 · C 구현 |
| [console_queue.c](FMCW_G474_GeckoMEMS/Core/Src/console_queue.c) | MCU 프로젝트 코드 | UART 비동기 송수신 큐와 수신 오류 복구 · C 구현 |
| [dma.c](FMCW_G474_GeckoMEMS/Core/Src/dma.c) | MCU 프로젝트 코드 | MEMS SPI 전송용 DMA1·DMAMUX 클록 초기화 · C 구현 |
| [gpio.c](FMCW_G474_GeckoMEMS/Core/Src/gpio.c) | MCU 프로젝트 코드 | CubeMX 생성 GPIO 초기화 · C 구현 |
| [iwdg.c](FMCW_G474_GeckoMEMS/Core/Src/iwdg.c) | MCU 프로젝트 코드 | 독립 watchdog 초기화 · C 구현 |
| [main.c](FMCW_G474_GeckoMEMS/Core/Src/main.c) | MCU 프로젝트 코드 | G474 보드 초기화 후 App_Init/App_Poll 실행 · C 구현 |
| [scan_commands.c](FMCW_G474_GeckoMEMS/Core/Src/scan_commands.c) | MCU 프로젝트 코드 | DELAY 명령과 절대값·상대값 파싱 · C 구현 |
| [scan_controller.c](FMCW_G474_GeckoMEMS/Core/Src/scan_controller.c) | MCU 프로젝트 코드 | 시작·속도 대기·SOS 동기·라인 진행·정지·오류 상태 제어 · C 구현 |
| [spi.c](FMCW_G474_GeckoMEMS/Core/Src/spi.c) | MCU 프로젝트 코드 | MEMS DAC용 SPI 초기화 · C 구현 |
| [stm32g4xx_hal_msp.c](FMCW_G474_GeckoMEMS/Core/Src/stm32g4xx_hal_msp.c) | MCU 프로젝트 코드 | G4 주변장치의 핀·클록·interrupt 초기화 연결 · C 구현 |
| [stm32g4xx_it.c](FMCW_G474_GeckoMEMS/Core/Src/stm32g4xx_it.c) | MCU 프로젝트 코드 | G4 UART·타이머·SOS interrupt 연결 · C 구현 |
| [syscalls.c](FMCW_G474_GeckoMEMS/Core/Src/syscalls.c) | MCU 프로젝트 코드 | C runtime 시스템 함수 연결 · C 구현 |
| [sysmem.c](FMCW_G474_GeckoMEMS/Core/Src/sysmem.c) | MCU 프로젝트 코드 | C runtime heap 메모리 지원 · C 구현 |
| [system_stm32g4xx.c](FMCW_G474_GeckoMEMS/Core/Src/system_stm32g4xx.c) | MCU 프로젝트 코드 | G474 시스템 초기화와 클록 정보 · C 구현 |
| [tim.c](FMCW_G474_GeckoMEMS/Core/Src/tim.c) | MCU 프로젝트 코드 | PWM·SOS 입력·지연 B-trigger·감시 타이머 초기화 · C 구현 |
| [uart_console.c](FMCW_G474_GeckoMEMS/Core/Src/uart_console.c) | MCU 프로젝트 코드 | USART1 명령 수신·응답 전송과 UART 오류 처리 · C 구현 |
| [usart.c](FMCW_G474_GeckoMEMS/Core/Src/usart.c) | MCU 프로젝트 코드 | PA9/PA10 USART1 115200 8-N-1 초기화 · C 구현 |

<a id="folder-24"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Core/Startup/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [startup_stm32g474ceux.s](FMCW_G474_GeckoMEMS/Core/Startup/startup_stm32g474ceux.s) | MCU 시작 코드 | 리셋 후 실행 시작과 STM32G474 interrupt vector 정의 |

<a id="folder-25"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](FMCW_G474_GeckoMEMS/Drivers/CMSIS/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-26"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32G4xx/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32G4xx/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-27"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32G4xx/Include/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32g474xx.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32G4xx/Include/stm32g474xx.h) | ARM/ST 제공 CMSIS | STM32G474 register·주변장치·interrupt 정의 · 헤더 |
| [stm32g4xx.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32G4xx/Include/stm32g4xx.h) | ARM/ST 제공 CMSIS | STM32G4 장치 정의와 HAL 연결 · 헤더 |
| [system_stm32g4xx.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Device/ST/STM32G4xx/Include/system_stm32g4xx.h) | ARM/ST 제공 CMSIS | G4 SystemInit·SystemCoreClock 선언 · 헤더 |

<a id="folder-28"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [cmsis_armcc.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/cmsis_armcc.h) | ARM/ST 제공 CMSIS | Arm Compiler용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_armclang.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/cmsis_armclang.h) | ARM/ST 제공 CMSIS | Arm Clang용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_armclang_ltm.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/cmsis_armclang_ltm.h) | ARM/ST 제공 CMSIS | Arm Clang LTM용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_compiler.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/cmsis_compiler.h) | ARM/ST 제공 CMSIS | compiler별 CMSIS 지원 헤더 선택 · 헤더 |
| [cmsis_gcc.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/cmsis_gcc.h) | ARM/ST 제공 CMSIS | GCC용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_iccarm.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/cmsis_iccarm.h) | ARM/ST 제공 CMSIS | IAR용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_version.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/cmsis_version.h) | ARM/ST 제공 CMSIS | CMSIS 버전 상수 · 헤더 |
| [core_armv81mml.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_armv81mml.h) | ARM/ST 제공 CMSIS | armv81mml CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_armv8mbl.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_armv8mbl.h) | ARM/ST 제공 CMSIS | armv8mbl CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_armv8mml.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_armv8mml.h) | ARM/ST 제공 CMSIS | armv8mml CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm0.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm0.h) | ARM/ST 제공 CMSIS | cm0 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm0plus.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm0plus.h) | ARM/ST 제공 CMSIS | cm0plus CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm1.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm1.h) | ARM/ST 제공 CMSIS | cm1 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm23.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm23.h) | ARM/ST 제공 CMSIS | cm23 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm3.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm3.h) | ARM/ST 제공 CMSIS | cm3 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm33.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm33.h) | ARM/ST 제공 CMSIS | cm33 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm35p.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm35p.h) | ARM/ST 제공 CMSIS | cm35p CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm4.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm4.h) | ARM/ST 제공 CMSIS | cm4 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm7.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_cm7.h) | ARM/ST 제공 CMSIS | cm7 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_sc000.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_sc000.h) | ARM/ST 제공 CMSIS | sc000 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_sc300.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/core_sc300.h) | ARM/ST 제공 CMSIS | sc300 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [mpu_armv7.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/mpu_armv7.h) | ARM/ST 제공 CMSIS | armv7 계열 MPU 메모리 보호 설정 지원 · 헤더 |
| [mpu_armv8.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/mpu_armv8.h) | ARM/ST 제공 CMSIS | armv8 계열 MPU 메모리 보호 설정 지원 · 헤더 |
| [tz_context.h](FMCW_G474_GeckoMEMS/Drivers/CMSIS/Include/tz_context.h) | ARM/ST 제공 CMSIS | TrustZone context 관리 인터페이스 (공급 패키지에 함께 포함) · 헤더 |

<a id="folder-29"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-30"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32g4xx_hal.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal.h) | ST 제공 HAL/LL | HAL 공통 초기화·tick 등 기반 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_cortex.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_cortex.h) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_def.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_def.h) | ST 제공 HAL/LL | 공통 HAL 자료형·상수·매크로의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_dma.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_dma.h) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_dma_ex.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_dma_ex.h) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_exti.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_exti.h) | ST 제공 HAL/LL | 외부 interrupt/event의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_flash.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_flash.h) | ST 제공 HAL/LL | Flash 메모리의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_flash_ex.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_flash_ex.h) | ST 제공 HAL/LL | Flash 메모리의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_flash_ramfunc.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_flash_ramfunc.h) | ST 제공 HAL/LL | Flash 관련 RAM 실행 함수의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_gpio.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_gpio.h) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_gpio_ex.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_gpio_ex.h) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_iwdg.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_iwdg.h) | ST 제공 HAL/LL | 독립 watchdog의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_pwr.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_pwr.h) | ST 제공 HAL/LL | 전원 관리의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_pwr_ex.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_pwr_ex.h) | ST 제공 HAL/LL | 전원 관리의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_rcc.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_rcc.h) | ST 제공 HAL/LL | clock·reset의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_rcc_ex.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_rcc_ex.h) | ST 제공 HAL/LL | clock·reset의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_spi.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_spi.h) | ST 제공 HAL/LL | SPI 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_spi_ex.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_spi_ex.h) | ST 제공 HAL/LL | SPI 통신의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_tim.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_tim.h) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_tim_ex.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_tim_ex.h) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_uart.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_uart.h) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_hal_uart_ex.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_hal_uart_ex.h) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_bus.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_bus.h) | ST 제공 HAL/LL | bus와 주변장치 clock의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_cortex.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_cortex.h) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_crs.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_crs.h) | ST 제공 HAL/LL | clock 복구·동기화의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_dma.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_dma.h) | ST 제공 HAL/LL | DMA 데이터 전송의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_dmamux.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_dmamux.h) | ST 제공 HAL/LL | DMA 요청 연결의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_exti.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_exti.h) | ST 제공 HAL/LL | 외부 interrupt/event의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_gpio.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_gpio.h) | ST 제공 HAL/LL | GPIO pin 입출력의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_iwdg.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_iwdg.h) | ST 제공 HAL/LL | 독립 watchdog의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_lpuart.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_lpuart.h) | ST 제공 HAL/LL | 저전력 UART의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_pwr.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_pwr.h) | ST 제공 HAL/LL | 전원 관리의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_rcc.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_rcc.h) | ST 제공 HAL/LL | clock·reset의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_spi.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_spi.h) | ST 제공 HAL/LL | SPI 통신의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_system.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_system.h) | ST 제공 HAL/LL | system 제어의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_tim.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_tim.h) | ST 제공 HAL/LL | timer·PWM·capture의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_usart.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_usart.h) | ST 제공 HAL/LL | USART 직렬 통신의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32g4xx_ll_utils.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/stm32g4xx_ll_utils.h) | ST 제공 HAL/LL | 저수준 초기화·시간·clock 지원의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-31"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/Legacy/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32_hal_legacy.h](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Inc/Legacy/stm32_hal_legacy.h) | ST 제공 HAL/LL | 이전 HAL 이름과의 호환 매크로·정의 |

<a id="folder-32"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32g4xx_hal.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal.c) | ST 제공 HAL/LL | HAL 공통 초기화·tick 등 기반 기능 · C 구현 |
| [stm32g4xx_hal_cortex.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_cortex.c) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 HAL API · C 구현 |
| [stm32g4xx_hal_dma.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_dma.c) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API · C 구현 |
| [stm32g4xx_hal_dma_ex.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_dma_ex.c) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API 확장 기능 · C 구현 |
| [stm32g4xx_hal_exti.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_exti.c) | ST 제공 HAL/LL | 외부 interrupt/event의 HAL API · C 구현 |
| [stm32g4xx_hal_flash.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_flash.c) | ST 제공 HAL/LL | Flash 메모리의 HAL API · C 구현 |
| [stm32g4xx_hal_flash_ex.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_flash_ex.c) | ST 제공 HAL/LL | Flash 메모리의 HAL API 확장 기능 · C 구현 |
| [stm32g4xx_hal_flash_ramfunc.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_flash_ramfunc.c) | ST 제공 HAL/LL | Flash 관련 RAM 실행 함수의 HAL API · C 구현 |
| [stm32g4xx_hal_gpio.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_gpio.c) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API · C 구현 |
| [stm32g4xx_hal_iwdg.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_iwdg.c) | ST 제공 HAL/LL | 독립 watchdog의 HAL API · C 구현 |
| [stm32g4xx_hal_pwr.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_pwr.c) | ST 제공 HAL/LL | 전원 관리의 HAL API · C 구현 |
| [stm32g4xx_hal_pwr_ex.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_pwr_ex.c) | ST 제공 HAL/LL | 전원 관리의 HAL API 확장 기능 · C 구현 |
| [stm32g4xx_hal_rcc.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_rcc.c) | ST 제공 HAL/LL | clock·reset의 HAL API · C 구현 |
| [stm32g4xx_hal_rcc_ex.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_rcc_ex.c) | ST 제공 HAL/LL | clock·reset의 HAL API 확장 기능 · C 구현 |
| [stm32g4xx_hal_spi.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_spi.c) | ST 제공 HAL/LL | SPI 통신의 HAL API · C 구현 |
| [stm32g4xx_hal_spi_ex.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_spi_ex.c) | ST 제공 HAL/LL | SPI 통신의 HAL API 확장 기능 · C 구현 |
| [stm32g4xx_hal_tim.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_tim.c) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API · C 구현 |
| [stm32g4xx_hal_tim_ex.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_tim_ex.c) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API 확장 기능 · C 구현 |
| [stm32g4xx_hal_uart.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_uart.c) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API · C 구현 |
| [stm32g4xx_hal_uart_ex.c](FMCW_G474_GeckoMEMS/Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_uart_ex.c) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API 확장 기능 · C 구현 |

<a id="folder-33"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/docs/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [requirements_ko.md](FMCW_G474_GeckoMEMS/docs/requirements_ko.md) | Gecko MCU 설정/테스트 | Gecko X/MEMS Y 동기화와 MCU 타이밍 요구사항 |

<a id="folder-34"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/tests/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [check_mems_sequence.py](FMCW_G474_GeckoMEMS/tests/check_mems_sequence.py) | Gecko MCU 설정/테스트 | MEMS SPI·Enable·filter clock·램프 이동 순서를 Cortex-M4에서 검사 |
| [check_power_gpio.py](FMCW_G474_GeckoMEMS/tests/check_power_gpio.py) | Gecko MCU 설정/테스트 | 전원 릴레이 GPIO 레지스터 회귀 검증 |
| [check_sos_blanking.py](FMCW_G474_GeckoMEMS/tests/check_sos_blanking.py) | Gecko MCU 설정/테스트 | SOS 차단·재준비 타이밍 레지스터 회귀 검증 |
| [check_tim2_registers.py](FMCW_G474_GeckoMEMS/tests/check_tim2_registers.py) | Gecko MCU 설정/테스트 | SOS 입력과 지연 트리거 TIM2 레지스터 회귀 검증 |
| [check_uart_registers.py](FMCW_G474_GeckoMEMS/tests/check_uart_registers.py) | Gecko MCU 설정/테스트 | USART1 설정과 RX/TX interrupt 회귀 검증 |
| [mems_only_sequence_test.c](FMCW_G474_GeckoMEMS/tests/mems_only_sequence_test.c) | Gecko MCU 설정/테스트 | 실제 G474 MEMS 단독 모드의 GPIO·DAC·내부 tick 레지스터 검사 |
| [mems_only_tests.c](FMCW_G474_GeckoMEMS/tests/mems_only_tests.c) | Gecko MCU 설정/테스트 | Gecko·SOS·B-trigger 없이 MEMS만 시작·반복·정지하는 상태 테스트 |
| [mems_sequence_test.c](FMCW_G474_GeckoMEMS/tests/mems_sequence_test.c) | Gecko MCU 설정/테스트 | 실제 MEMS 보드 코드와 상태 단계의 레지스터 검사 fixture |
| [power_gpio_test.c](FMCW_G474_GeckoMEMS/tests/power_gpio_test.c) | Gecko MCU 설정/테스트 | 전원·Enable GPIO 동작 테스트 |
| [scan_controller_tests.c](FMCW_G474_GeckoMEMS/tests/scan_controller_tests.c) | Gecko MCU 설정/테스트 | 스캔 상태·프레임·지연·오류 제어 호스트 테스트 |
| [slow_mems_sequence_test.c](FMCW_G474_GeckoMEMS/tests/slow_mems_sequence_test.c) | Gecko MCU 설정/테스트 | 100 ms/슬롯·80 ms 램프의 G474 slow 프로파일 레지스터 검사 |
| [sos_blanking_test.c](FMCW_G474_GeckoMEMS/tests/sos_blanking_test.c) | Gecko MCU 설정/테스트 | SOS 차단·재준비 호스트 테스트 |
| [test_g474_gui.py](FMCW_G474_GeckoMEMS/tests/test_g474_gui.py) | Gecko MCU 설정/테스트 | Python 테스트 GUI·작업 요청 검증 |
| [test_g474_uart.py](FMCW_G474_GeckoMEMS/tests/test_g474_uart.py) | Gecko MCU 설정/테스트 | Python UART 응답·명령 큐 검증 |
| [tim2_register_test.c](FMCW_G474_GeckoMEMS/tests/tim2_register_test.c) | Gecko MCU 설정/테스트 | 실제 TIM2 초기화 레지스터 검사 fixture |
| [uart_console_tests.c](FMCW_G474_GeckoMEMS/tests/uart_console_tests.c) | Gecko MCU 설정/테스트 | UART 명령·응답·오류 복구 호스트 테스트 |
| [uart_register_test.c](FMCW_G474_GeckoMEMS/tests/uart_register_test.c) | Gecko MCU 설정/테스트 | 실제 USART1 초기화·IRQ 레지스터 검사 fixture |

<a id="folder-35"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/tests/support/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [main.h](FMCW_G474_GeckoMEMS/tests/support/main.h) | Gecko MCU 설정/테스트 | 호스트 보드 테스트용 HAL 선언 |
| [usart.h](FMCW_G474_GeckoMEMS/tests/support/usart.h) | Gecko MCU 설정/테스트 | 호스트 UART 테스트용 USART 선언 |

<a id="folder-36"></a>
## `legacy/firmware/mcu/FMCW_G474_GeckoMEMS/tools/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [g474_test.py](FMCW_G474_GeckoMEMS/tools/g474_test.py) | Gecko MCU 설정/테스트 | G474 UART 테스트 GUI·CLI와 가상 MCU 실행 |
| [g474_uart.py](FMCW_G474_GeckoMEMS/tools/g474_uart.py) | Gecko MCU 설정/테스트 | Python UART 명령·응답 해석, 연결과 가상 MCU |
| [requirements.txt](FMCW_G474_GeckoMEMS/tools/requirements.txt) | Gecko MCU 설정/테스트 | Python UART 테스트 프로그램의 의존성 |
| [run_test_gui.cmd](FMCW_G474_GeckoMEMS/tools/run_test_gui.cmd) | Gecko MCU 설정/테스트 | G474 UART 테스트 GUI 실행 |

<a id="folder-37"></a>
## `legacy/firmware/mcu/FMCW_LiDAR_MCU/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [.cproject](FMCW_LiDAR_MCU/.cproject) | MCU 설정/문서 | CubeIDE C/C++ compiler·linker·빌드 구성 |
| [.mxproject](FMCW_LiDAR_MCU/.mxproject) | MCU 설정/문서 | CubeMX 프로젝트와 생성 코드 관련 메타데이터 |
| [.project](FMCW_LiDAR_MCU/.project) | MCU 설정/문서 | Eclipse/CubeIDE 프로젝트 이름·성격·builder 등록 |
| [FMCW_LiDAR_MCU Debug.launch](FMCW_LiDAR_MCU/FMCW_LiDAR_MCU%20Debug.launch) | MCU 설정/문서 | CubeIDE debugger·다운로드·실행 설정 |
| [FMCW_LiDAR_MCU.ioc](FMCW_LiDAR_MCU/FMCW_LiDAR_MCU.ioc) | MCU 설정/문서 | CubeMX pin·clock·주변장치 설정과 코드 생성 입력 |
| [README.md](FMCW_LiDAR_MCU/README.md) | MCU 설정/문서 | MCU 프로젝트 여는 법, 타이머·파형 protocol·동작 설명 |
| [STM32H750VBTX_FLASH.ld](FMCW_LiDAR_MCU/STM32H750VBTX_FLASH.ld) | MCU 설정/문서 | Flash 실행을 위한 코드·데이터·메모리 배치 |
| [STM32H750VBTX_RAM.ld](FMCW_LiDAR_MCU/STM32H750VBTX_RAM.ld) | MCU 설정/문서 | RAM 실행을 위한 코드·데이터·메모리 배치 |

<a id="folder-38"></a>
## `legacy/firmware/mcu/FMCW_LiDAR_MCU/.settings/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [com.st.stm32cube.ide.mcu.sfrview.prefs](FMCW_LiDAR_MCU/.settings/com.st.stm32cube.ide.mcu.sfrview.prefs) | MCU 설정/문서 | MCU register 보기 기능의 IDE 설정 |
| [org.eclipse.core.resources.prefs](FMCW_LiDAR_MCU/.settings/org.eclipse.core.resources.prefs) | MCU 설정/문서 | IDE 리소스·문자 인코딩 설정 |
| [stm32cubeide.project.prefs](FMCW_LiDAR_MCU/.settings/stm32cubeide.project.prefs) | MCU 설정/문서 | STM32CubeIDE 프로젝트 설정 |

<a id="folder-39"></a>
## `legacy/firmware/mcu/FMCW_LiDAR_MCU/Core/Inc/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [ad5664.h](FMCW_LiDAR_MCU/Core/Inc/ad5664.h) | MCU 프로젝트 코드 | AD5664 DAC 명령 word와 A/B/C/D 채널 전송 word 구성 · 헤더: 선언·자료형·상수/inline 코드 |
| [frame_player.h](FMCW_LiDAR_MCU/Core/Inc/frame_player.h) | MCU 프로젝트 코드 | 업로드 파형 buffer·재생 상태와 timer tick에 따른 DAC word·marker 출력 · 헤더: 선언·자료형·상수/inline 코드 |
| [main.h](FMCW_LiDAR_MCU/Core/Inc/main.h) | MCU 프로젝트 코드 | MCU 핀 정의·주변장치 초기화·부팅과 메인 루프 · 헤더: 선언·자료형·상수/inline 코드 |
| [mirrorcle_drv.h](FMCW_LiDAR_MCU/Core/Inc/mirrorcle_drv.h) | MCU 프로젝트 코드 | 미러 구동 DAC 초기화·bias·출력 enable/disable 제어 · 헤더: 선언·자료형·상수/inline 코드 |
| [spi24_tx.h](FMCW_LiDAR_MCU/Core/Inc/spi24_tx.h) | MCU 프로젝트 코드 | 24-bit SPI 전송, CS 제어, timeout 및 오류 상태 관리 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_conf.h](FMCW_LiDAR_MCU/Core/Inc/stm32h7xx_hal_conf.h) | MCU 프로젝트 코드 | 프로젝트에서 사용할 HAL 모듈과 설정 상수 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_it.h](FMCW_LiDAR_MCU/Core/Inc/stm32h7xx_it.h) | MCU 프로젝트 코드 | MCU interrupt handler와 주변장치 interrupt 처리 연결 · 헤더: 선언·자료형·상수/inline 코드 |
| [uart_cmd.h](FMCW_LiDAR_MCU/Core/Inc/uart_cmd.h) | MCU 프로젝트 코드 | UART 수신 명령을 처리하고 파형 업로드·시작·정지와 ACK/오류 응답 연결 · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-40"></a>
## `legacy/firmware/mcu/FMCW_LiDAR_MCU/Core/Src/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [ad5664.c](FMCW_LiDAR_MCU/Core/Src/ad5664.c) | MCU 프로젝트 코드 | AD5664 DAC 명령 word와 A/B/C/D 채널 전송 word 구성 · C 구현 |
| [frame_player.c](FMCW_LiDAR_MCU/Core/Src/frame_player.c) | MCU 프로젝트 코드 | 업로드 파형 buffer·재생 상태와 timer tick에 따른 DAC word·marker 출력 · C 구현 |
| [main.c](FMCW_LiDAR_MCU/Core/Src/main.c) | MCU 프로젝트 코드 | MCU 핀 정의·주변장치 초기화·부팅과 메인 루프 · C 구현 |
| [mirrorcle_drv.c](FMCW_LiDAR_MCU/Core/Src/mirrorcle_drv.c) | MCU 프로젝트 코드 | 미러 구동 DAC 초기화·bias·출력 enable/disable 제어 · C 구현 |
| [spi24_tx.c](FMCW_LiDAR_MCU/Core/Src/spi24_tx.c) | MCU 프로젝트 코드 | 24-bit SPI 전송, CS 제어, timeout 및 오류 상태 관리 · C 구현 |
| [stm32h7xx_hal_msp.c](FMCW_LiDAR_MCU/Core/Src/stm32h7xx_hal_msp.c) | MCU 프로젝트 코드 | HAL 초기화에 필요한 pin·clock·interrupt 등의 보드 설정 · C 구현 |
| [stm32h7xx_it.c](FMCW_LiDAR_MCU/Core/Src/stm32h7xx_it.c) | MCU 프로젝트 코드 | MCU interrupt handler와 주변장치 interrupt 처리 연결 · C 구현 |
| [syscalls.c](FMCW_LiDAR_MCU/Core/Src/syscalls.c) | MCU 프로젝트 코드 | C runtime의 시스템 함수 연결을 위한 기본 구현 · C 구현 |
| [sysmem.c](FMCW_LiDAR_MCU/Core/Src/sysmem.c) | MCU 프로젝트 코드 | C runtime에서 사용할 heap 메모리 할당 지원 · C 구현 |
| [system_stm32h7xx.c](FMCW_LiDAR_MCU/Core/Src/system_stm32h7xx.c) | MCU 프로젝트 코드 | MCU system 초기화와 clock 관련 기반 코드 · C 구현 |
| [uart_cmd.c](FMCW_LiDAR_MCU/Core/Src/uart_cmd.c) | MCU 프로젝트 코드 | UART 수신 명령을 처리하고 파형 업로드·시작·정지와 ACK/오류 응답 연결 · C 구현 |

<a id="folder-41"></a>
## `legacy/firmware/mcu/FMCW_LiDAR_MCU/Core/Startup/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [startup_stm32h750vbtx.s](FMCW_LiDAR_MCU/Core/Startup/startup_stm32h750vbtx.s) | MCU 시작 코드 | 리셋 후 실행 시작과 STM32H750 interrupt vector 정의 |

<a id="folder-42"></a>
## `legacy/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](FMCW_LiDAR_MCU/Drivers/CMSIS/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-43"></a>
## `legacy/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Device/ST/STM32H7xx/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](FMCW_LiDAR_MCU/Drivers/CMSIS/Device/ST/STM32H7xx/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-44"></a>
## `legacy/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Device/ST/STM32H7xx/Include/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32h750xx.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Device/ST/STM32H7xx/Include/stm32h750xx.h) | ARM/ST 제공 CMSIS | STM32H750의 register·주변장치·interrupt 정의 · 헤더 |
| [stm32h7xx.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Device/ST/STM32H7xx/Include/stm32h7xx.h) | ARM/ST 제공 CMSIS | 선택한 STM32H7 장치 정의와 HAL 연결을 위한 공통 include · 헤더 |
| [system_stm32h7xx.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Device/ST/STM32H7xx/Include/system_stm32h7xx.h) | ARM/ST 제공 CMSIS | SystemInit·SystemCoreClock 등의 선언 · 헤더 |

<a id="folder-45"></a>
## `legacy/firmware/mcu/FMCW_LiDAR_MCU/Drivers/CMSIS/Include/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [cmsis_armcc.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/cmsis_armcc.h) | ARM/ST 제공 CMSIS | Arm Compiler용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_armclang.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/cmsis_armclang.h) | ARM/ST 제공 CMSIS | Arm Clang용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_armclang_ltm.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/cmsis_armclang_ltm.h) | ARM/ST 제공 CMSIS | Arm Clang LTM용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_compiler.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/cmsis_compiler.h) | ARM/ST 제공 CMSIS | compiler별 CMSIS 지원 헤더 선택 · 헤더 |
| [cmsis_gcc.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/cmsis_gcc.h) | ARM/ST 제공 CMSIS | GCC용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_iccarm.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/cmsis_iccarm.h) | ARM/ST 제공 CMSIS | IAR용 CMSIS 명령·compiler 지원 · 헤더 |
| [cmsis_version.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/cmsis_version.h) | ARM/ST 제공 CMSIS | CMSIS 버전 상수 · 헤더 |
| [core_armv81mml.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_armv81mml.h) | ARM/ST 제공 CMSIS | armv81mml CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_armv8mbl.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_armv8mbl.h) | ARM/ST 제공 CMSIS | armv8mbl CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_armv8mml.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_armv8mml.h) | ARM/ST 제공 CMSIS | armv8mml CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm0.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm0.h) | ARM/ST 제공 CMSIS | cm0 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm0plus.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm0plus.h) | ARM/ST 제공 CMSIS | cm0plus CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm1.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm1.h) | ARM/ST 제공 CMSIS | cm1 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm23.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm23.h) | ARM/ST 제공 CMSIS | cm23 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm3.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm3.h) | ARM/ST 제공 CMSIS | cm3 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm33.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm33.h) | ARM/ST 제공 CMSIS | cm33 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm35p.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm35p.h) | ARM/ST 제공 CMSIS | cm35p CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm4.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm4.h) | ARM/ST 제공 CMSIS | cm4 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_cm7.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_cm7.h) | ARM/ST 제공 CMSIS | cm7 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_sc000.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_sc000.h) | ARM/ST 제공 CMSIS | sc000 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [core_sc300.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/core_sc300.h) | ARM/ST 제공 CMSIS | sc300 CPU/아키텍처용 CMSIS register·core 기능 정의 (공급 패키지에 함께 포함) · 헤더 |
| [mpu_armv7.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/mpu_armv7.h) | ARM/ST 제공 CMSIS | armv7 계열 MPU 메모리 보호 설정 지원 · 헤더 |
| [mpu_armv8.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/mpu_armv8.h) | ARM/ST 제공 CMSIS | armv8 계열 MPU 메모리 보호 설정 지원 · 헤더 |
| [tz_context.h](FMCW_LiDAR_MCU/Drivers/CMSIS/Include/tz_context.h) | ARM/ST 제공 CMSIS | TrustZone context 관리 인터페이스 (공급 패키지에 함께 포함) · 헤더 |

<a id="folder-46"></a>
## `legacy/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [LICENSE.txt](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/LICENSE.txt) | 제공 코드의 라이선스 | 해당 ARM/ST 제공 코드의 이용 조건 |

<a id="folder-47"></a>
## `legacy/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32h7xx_hal.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal.h) | ST 제공 HAL/LL | HAL 공통 초기화·tick 등 기반 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_cortex.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_cortex.h) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_def.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_def.h) | ST 제공 HAL/LL | 공통 HAL 자료형·상수·매크로의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_dma.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_dma.h) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_dma_ex.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_dma_ex.h) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_exti.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_exti.h) | ST 제공 HAL/LL | 외부 interrupt/event의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_flash.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_flash.h) | ST 제공 HAL/LL | Flash 메모리의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_flash_ex.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_flash_ex.h) | ST 제공 HAL/LL | Flash 메모리의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_gpio.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_gpio.h) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_gpio_ex.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_gpio_ex.h) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_hsem.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_hsem.h) | ST 제공 HAL/LL | hardware semaphore의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_i2c.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_i2c.h) | ST 제공 HAL/LL | I2C 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_i2c_ex.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_i2c_ex.h) | ST 제공 HAL/LL | I2C 통신의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_mdma.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_mdma.h) | ST 제공 HAL/LL | MDMA 데이터 전송의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_pwr.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_pwr.h) | ST 제공 HAL/LL | 전원 관리의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_pwr_ex.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_pwr_ex.h) | ST 제공 HAL/LL | 전원 관리의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_rcc.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_rcc.h) | ST 제공 HAL/LL | clock·reset의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_rcc_ex.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_rcc_ex.h) | ST 제공 HAL/LL | clock·reset의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_spi.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_spi.h) | ST 제공 HAL/LL | SPI 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_spi_ex.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_spi_ex.h) | ST 제공 HAL/LL | SPI 통신의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_tim.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_tim.h) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_tim_ex.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_tim_ex.h) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_uart.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_uart.h) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_hal_uart_ex.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_uart_ex.h) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API 확장 기능 · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_bus.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_bus.h) | ST 제공 HAL/LL | bus와 주변장치 clock의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_cortex.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_cortex.h) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_crs.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_crs.h) | ST 제공 HAL/LL | clock 복구·동기화의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_dma.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_dma.h) | ST 제공 HAL/LL | DMA 데이터 전송의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_dmamux.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_dmamux.h) | ST 제공 HAL/LL | DMA 요청 연결의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_exti.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_exti.h) | ST 제공 HAL/LL | 외부 interrupt/event의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_gpio.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_gpio.h) | ST 제공 HAL/LL | GPIO pin 입출력의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_hsem.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_hsem.h) | ST 제공 HAL/LL | hardware semaphore의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_lpuart.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_lpuart.h) | ST 제공 HAL/LL | 저전력 UART의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_pwr.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_pwr.h) | ST 제공 HAL/LL | 전원 관리의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_rcc.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_rcc.h) | ST 제공 HAL/LL | clock·reset의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_spi.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_spi.h) | ST 제공 HAL/LL | SPI 통신의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_system.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_system.h) | ST 제공 HAL/LL | system 제어의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_tim.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_tim.h) | ST 제공 HAL/LL | timer·PWM·capture의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_usart.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_usart.h) | ST 제공 HAL/LL | USART 직렬 통신의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |
| [stm32h7xx_ll_utils.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_ll_utils.h) | ST 제공 HAL/LL | 저수준 초기화·시간·clock 지원의 LL 저수준 API · 헤더: 선언·자료형·상수/inline 코드 |

<a id="folder-48"></a>
## `legacy/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/Legacy/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32_hal_legacy.h](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Inc/Legacy/stm32_hal_legacy.h) | ST 제공 HAL/LL | 이전 HAL 이름과의 호환 매크로·정의 |

<a id="folder-49"></a>
## `legacy/firmware/mcu/FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [stm32h7xx_hal.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal.c) | ST 제공 HAL/LL | HAL 공통 초기화·tick 등 기반 기능 · C 구현 |
| [stm32h7xx_hal_cortex.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_cortex.c) | ST 제공 HAL/LL | Cortex CPU·interrupt 제어의 HAL API · C 구현 |
| [stm32h7xx_hal_dma.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_dma.c) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API · C 구현 |
| [stm32h7xx_hal_dma_ex.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_dma_ex.c) | ST 제공 HAL/LL | DMA 데이터 전송의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_exti.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_exti.c) | ST 제공 HAL/LL | 외부 interrupt/event의 HAL API · C 구현 |
| [stm32h7xx_hal_flash.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_flash.c) | ST 제공 HAL/LL | Flash 메모리의 HAL API · C 구현 |
| [stm32h7xx_hal_flash_ex.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_flash_ex.c) | ST 제공 HAL/LL | Flash 메모리의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_gpio.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_gpio.c) | ST 제공 HAL/LL | GPIO pin 입출력의 HAL API · C 구현 |
| [stm32h7xx_hal_hsem.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_hsem.c) | ST 제공 HAL/LL | hardware semaphore의 HAL API · C 구현 |
| [stm32h7xx_hal_i2c.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_i2c.c) | ST 제공 HAL/LL | I2C 통신의 HAL API · C 구현 |
| [stm32h7xx_hal_i2c_ex.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_i2c_ex.c) | ST 제공 HAL/LL | I2C 통신의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_mdma.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_mdma.c) | ST 제공 HAL/LL | MDMA 데이터 전송의 HAL API · C 구현 |
| [stm32h7xx_hal_pwr.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_pwr.c) | ST 제공 HAL/LL | 전원 관리의 HAL API · C 구현 |
| [stm32h7xx_hal_pwr_ex.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_pwr_ex.c) | ST 제공 HAL/LL | 전원 관리의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_rcc.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_rcc.c) | ST 제공 HAL/LL | clock·reset의 HAL API · C 구현 |
| [stm32h7xx_hal_rcc_ex.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_rcc_ex.c) | ST 제공 HAL/LL | clock·reset의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_spi.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_spi.c) | ST 제공 HAL/LL | SPI 통신의 HAL API · C 구현 |
| [stm32h7xx_hal_spi_ex.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_spi_ex.c) | ST 제공 HAL/LL | SPI 통신의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_tim.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_tim.c) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API · C 구현 |
| [stm32h7xx_hal_tim_ex.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_tim_ex.c) | ST 제공 HAL/LL | timer·PWM·capture의 HAL API 확장 기능 · C 구현 |
| [stm32h7xx_hal_uart.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_uart.c) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API · C 구현 |
| [stm32h7xx_hal_uart_ex.c](FMCW_LiDAR_MCU/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_uart_ex.c) | ST 제공 HAL/LL | UART 비동기 직렬 통신의 HAL API 확장 기능 · C 구현 |

<a id="folder-50"></a>
## `legacy/firmware/mcu/docs/`

| 파일 | 구분 | 하는 일 |
|---|---|---|
| [F411_배선도_정리본.pdf](docs/F411_%EB%B0%B0%EC%84%A0%EB%8F%84_%EC%A0%95%EB%A6%AC%EB%B3%B8.pdf) | MCU 배선 자료 | F411·Gecko·릴레이·MEMS·UART/SWD 배선과 핀 목록을 정리한 열람용 PDF |
| [F411_배선도_정리본.pptx](docs/F411_%EB%B0%B0%EC%84%A0%EB%8F%84_%EC%A0%95%EB%A6%AC%EB%B3%B8.pptx) | MCU 배선 자료 | F411 전체 배선·전원·MEMS J1·신호·핀 목록을 정리한 편집용 슬라이드 |
| [F411_전체배선도.png](docs/F411_%EC%A0%84%EC%B2%B4%EB%B0%B0%EC%84%A0%EB%8F%84.png) | MCU 배선 자료 | F411과 Gecko·릴레이·SOS·MEMS·Digitizer·USB-UART의 전체 연결 그림 |
| [배선도.pptx](docs/%EB%B0%B0%EC%84%A0%EB%8F%84.pptx) | MCU 배선 자료 | 전원·Polygon·릴레이·SOS·MEMS·UART 연결을 기록한 원본 배선 슬라이드 |

## 목록 갱신

저장소 루트에서 실행하면 Basic과 Legacy MCU의 목록을 각각 갱신합니다.
파일을 추가·이동했다면 `tools/generate_source_index.py`의 역할 설명을 먼저 갱신한 다음 실행합니다.
설명이 없는 새 파일은 오류로 표시하므로 자동으로 누락되지 않습니다.

```powershell
python tools/generate_source_index.py
python tools/generate_source_index.py --check
```

`--check`는 파일 누락·설명 누락과 생성 결과의 일치 여부를 확인하며 파일을 수정하지 않습니다.
