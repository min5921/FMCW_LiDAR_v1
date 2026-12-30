# WeAct STM32F411CEU6 · Gecko / MEMS

25 MHz HSE를 탑재한 WeAct MiniSTM32F411CEU6 / UFQFPN48용 독립 CubeMX·CubeIDE 프로젝트다.
기존 G474 프로젝트는 보존했다. CPU 96 MHz, APB1 48 MHz, APB2 96 MHz이며 타이머는 96 MHz다.
SPI1은 Mode 0 / 6 MHz / MSB first, CS Low 동안 3-byte DMA 버퍼로 24클록을 보낸다.
FCLK 두 개는 약 18.461538 kHz·50% duty로 부팅 초기화 후 계속 출력한다.

**G474 배선에서 바뀐 두 신호: MEMS CS PA4 → PB0, FCLK1 PC6 → PB4.**
PA4는 WeAct 옵션 SPI Flash CS라 High로 유지한다. PA5/PA7의 SPI 배선은 유지한다.

- [배선표](docs/wiring_ko.md)
- [SOS 동기 갱신과 로직 애널라이저 측정](docs/sos_commit_ko.md)
- [Y축 범위 조절](docs/y_range_ko.md)
- [Vref 정지 원인 비교용 QUIET·REPEAT](diagnostics/vref_compare/README_ko.md) · 두 진단 빌드는 Y를 중앙에 고정한다.
- [CubeMX 설정](FMCW_F411_GeckoMEMS.ioc)
- 시작점: `Core/Src/main.c`, `Core/Src/app.c`, `Core/Src/board_f411.c`
- 프로파일: `Core/Inc/board_profile.h`, `Core/Src/board_profile.c`
- Python 실행: `tools/run_test_gui.cmd`

## 바로 시작

1. CubeIDE의 **File → Import → Existing Projects into Workspace**에서 이 폴더를 선택한다.
   프로젝트 이름은 `FMCW_F411_GeckoMEMS`다. 기존 G474 프로젝트와 구분된다.
2. Refresh → Clean → Build 후 `Debug/FMCW_F411_GeckoMEMS.elf`를 ST-LINK로 기록한다.
   SWD는 PA13(SWDIO), PA14(SWCLK), GND, 필요시 NRST를 사용한다.
   Debug가 main에서 멈추면 Resume/F8을 누른다.
3. MCU 전원은 우선 보드 USB-C로 공급한다. USB-UART는 **3.3 V TX/RX/GND만 연결**한다.
   USB-UART VCC를 보드 전원과 함께 연결하지 않는다. MEMS 드라이버와 릴레이에는 별도 정격 전원을 공급하고 GND를 공통으로 둔다.
4. `tools/run_test_gui.cmd`를 실행해 USB-UART COM 포트에 연결한다. 보드 USB-C에는 명령용 CDC를 구현하지 않았다.
5. 첫 비교는 `MEMS_START (단독)` 버튼으로 한다. Gecko 전원·ENABLE·기준 PWM과 B-trigger는 OFF다.
   `MODE=MEMS_ONLY POWER_CMD=0 MEMS_EN=1 INTERNAL_PERIOD_US=4000`을 확인한다.
   `MEMS_SLOTS`/`MEMS_FRAMES`가 증가하고 `SOS`/`LINES`/`FRAMES`는 0이다.
6. STOP과 ACK:STOP을 확인한다. FAULT이면 종료 시퀀스 완료 후 CLEAR한다.
   일반 `START`는 기존 Gecko + SOS + MEMS 동기 스캔을 시작한다.

부팅 태그: `BOOT:FMCW_F411_GECKO_V3_FAST_YAMP_SOS_COMMIT_MODE0`.
GUI를 종료하고 F411 폴더의 실행 파일로 다시 실행하면 새 대상 이름을 확인할 수 있다.
GUI용 pyserial이 없는 다른 PC에서는 `python -m pip install -r tools/requirements.txt` 후 실행한다.

## 운전 설정

- 기본: SOS 250 Hz/4 ms, 24개 측정 위치 + 복귀 1슬롯 = 100 ms/프레임, 10 fps.
- MEMS는 회전 장착을 반영해 A/B를 시스템 Y로 사용한다. 기본 +0.5 → −0.5, 양 끝 포함 24개 위치다.
- GUI의 **Y축 스캔 범위 ±**에서 `0.000~1.000`을 설정한다. `0`은 중앙 고정, `1`은 +1~−1이다.
  정규화 명령값이며 실제 각도 단위는 아니다. 정지 중에는 즉시, 동작 중에는 다음 복귀 슬롯 시작에 적용한다.
  적용값과 요청값을 별도로 표시하며, 펌웨어를 재부팅하면 기본값 0.500으로 돌아온다.
- 200 V full scale, bias 90 V. 기본 ±0.5에서 A/B 각각 60~120 V, 최대 ±1에서 30~150 V를 명령한다.
  A/B는 반대 방향으로 변하고 C/D는 90 V로 유지한다.
- 일반 라인은 step, 프레임 복귀는 10단계 × 50 us = 명목 500 us 램프다.
- 기본 Gecko 동기 모드는 다음 위치의 A/B/C/D 입력 레지스터를 미리 기록하고 출력을 유지한다.
  유효한 측정 SOS에서 `0x0F0000` 한 명령으로 네 출력을 함께 갱신한다.
  다음 위치 준비는 SOS 재허용 전에 끝낸다. 25번째 복귀 슬롯은 기존 램프를 사용한다.
- 시작: DAC 초기화·bias → EN → 20 ms 유지 → 200 ms 첫 위치 이동 → 20 ms 유지.
- STOP: 마지막으로 실제 갱신한 DAC tuple → 200 ms 중앙 복귀 → 20 ms 유지 → EN OFF.
  다음 위치를 미리 기록한 값은 복귀 시작점으로 사용하지 않는다.
  SPI/DAC 실패는 추가 복귀 명령 없이 즉시 EN을 해제한다.
- Gecko: 전원 릴레이 ON → 500 ms → 기준 PWM/ENABLE → At Speed Low 연속 100 ms → MEMS 시작.
  정지는 Gecko Disable 후 MEMS 종료 및 최소 100 ms를 만족하면 릴레이 OFF, 이후 100 ms 대기한다.
- At Speed High 20 ms 허용, SOS 1~2 ms 입력 차단, 하드웨어 필터 약 83 ns.
- B-trigger delay 1~3739 us, 기본 500 us, 폭 10 us. SOS 하드웨어 트리거이므로 DAC 작업과 독립이다.
  1 us 설정에서는 B-trigger가 DAC 갱신보다 먼저 나갈 수 있다.
  업데이트 명령은 6 MHz에서 24클록, 전송 구간만 약 4 us이며 인터럽트 진입·준비 시간이 더해진다.
  실제 미러 정착과 Alazar 수집 길이는 실측으로 맞춘다.
- MEMS 단독 모드는 TIM4 supervisor의 내부 타이밍을 사용한다. 명목 약 4 ms/슬롯이며
  지연된 tick을 몰아서 실행하지 않으므로 부하에 따라 길어질 수 있다. 수집 동기화용이 아니다.
- `BOARD_MEMS_SLOW_TEST=1`로 재빌드하면 100 ms/슬롯, 80 ms 램프의 느린 비교 모드도 유지된다.
  MEMS 단독 모드와 이 느린 비교 모드는 기존 tuple 기록·갱신 순서를 사용한다.
  느린 비교 모드의 부팅 태그는 `BOOT:FMCW_F411_GECKO_V3_SLOW100_YAMP_MODE0`다.

명령은 USART1 PA9 TX / PA10 RX, **115200 8-N-1**, ASCII + LF다.
`START`, `MEMS_START`, `STOP`, `CLEAR`, `STATUS`, `REF_ON`, `REF_OFF`, `DELAY 500`, `DELAY +10`, `DELAY -1`, `YAMP 0.500`.
REF_ON/OFF는 IDLE에서 Gecko PA8 기준 클록만 시험하며 MEMS Vref/FCLK 제어와 별개다.

## F411 주변장치

| 기능 | 자원 |
|---|---|
| Gecko 1.5 kHz·50% | TIM1 CH1 / PA8, PSC 1 / ARR 31999 / CCR 16000 |
| SOS / B-trigger | TIM2 CH1 PA0 / CH2 PA1, PSC 95, 하드웨어 one-pulse |
| FCLK 1/2 | TIM3 CH1 PB4 / CH2 PB5, PSC 0 / ARR 5199 / CCR 2600 |
| 32비트 1 us 시각 | TIM5, PSC 95 |
| 1 ms 감시·MEMS 단독 tick | TIM4, PSC 95 / ARR 999 |
| 50 us 램프 | TIM9, PSC 95 / ARR 49, TIM1_BRK_TIM9 IRQ |
| SPI1 TX | DMA2 Stream3 / Channel3, byte/byte, MINC, Very High, polled |

F411의 DMA stream 종료 및 SPI TXE/BSY를 모두 확인한 뒤 CS를 올린다.
DMA/SPI timeout은 TIM5 기준 100 us다. 느린 시험의 TIM9 ARR은 시작 시 7999로 전환된다.

## 재생성과 빌드

ST STM32CubeF4 **V1.28.3**의 필요한 CMSIS/HAL 파일과 라이선스를 Drivers에 포함했다.
CubeIDE 빌드는 외부 SDK 경로 없이 가능하다. CubeMX 재생성에는 해당 MCU Package 설치가 필요하다.
USER CODE 영역은 유지하며 TIM2_Init 2의 직접 TI1 캡처 설정도 보존한다.

```powershell
.\build.ps1 -ToolchainBin <Arm GCC bin 경로>
cmake -S . -B build/host-tests -G "Visual Studio 17 2022" -A x64
cmake --build build/host-tests --config Debug
ctest --test-dir build/host-tests -C Debug --output-on-failure
python -m unittest discover -s tests -p "test_f411_*.py" -v
```

CLI 기본 산출물은 `build/arm-fast`의 ELF/BIN/HEX다. `-SlowTest 1`은 `build/arm`에 생성한다.
펌웨어·호스트·ARM 모델 검증은 실제 미러 전압/응답, 전원 안정성, 광학 동기화의 인증이 아니다.
이식 및 빌드 기록은 저장소 루트의 `build/reports/f411-gecko/port-20261015`에 있다.
V2 SOS 사전 저장·갱신 검증과 펌웨어 사본은 `build/reports/f411-gecko/sos-commit-20261016`에 있다.
V3 범위 조절 검증과 펌웨어 사본은 `build/reports/f411-gecko/y-amplitude-20261016`에 있다.

공식 근거: [WeAct 보드](https://github.com/WeActStudio/WeActStudio.MiniSTM32F4x1),
[WeAct SPI Flash 핀](https://github.com/WeActStudio/WeActStudio.MiniSTM32F4x1/blob/master/SDK/STM32F411CEU6/MicroPython/README.md),
[ST STM32F411 데이터시트](https://www.st.com/resource/en/datasheet/stm32f411ce.pdf).
