# STM32G474CEU6 · Gecko X / MEMS Y

새 X축 polygon scanner와 기존 Y축 MEMS를 위한 독립 CubeMX / CubeIDE 프로젝트다.
기존 H750 프로젝트와 Basic PC 프로그램의 동작은 변경하지 않는다.

- 먼저 읽기: [요구사항과 타이밍 설계](docs/requirements_ko.md)
- 핀·클록·주변장치: [FMCW_G474_GeckoMEMS.ioc](FMCW_G474_GeckoMEMS.ioc)
- Y 위치와 스캔 프로파일: `Core/Inc/board_profile.h`, `Core/Src/board_profile.c`
- UART 명령과 주 루프: `Core/Src/app.c`
- UART 비동기 송수신: `Core/Src/uart_console.c`, `Core/Src/console_queue.c`
- 스캔 상태와 프레임 진행: `Core/Src/scan_controller.c`
- STM32 핀, PWM, SOS, 지연 트리거, SPI: `Core/Src/board_g474.c`
- 명령: USART1 PA9(TX)/PA10(RX), 115200 8-N-1, `STATUS`, `START`, `MEMS_START`, `STOP`, `CLEAR`, `REF_ON`, `REF_OFF`, `DELAY` + LF

대상은 **STM32G474CEU6 / UFQFPN48**이다. RE 패키지를 선택하지 않는다.
Gecko-Four의 기준 입력은 1.5 kHz, 50%이며 목표는 3750 RPM / SOS 250 Hz다.
현재 V13 기본 빌드는 **24 Y라인 + 복귀 슬롯 1개 = 10 fps**다. 100 ms/슬롯 느린 비교 모드는 선택 옵션으로 보존한다.
At Speed는 active Low, Gecko Enable은 open-drain active Low다.
Gecko 24 V 전원은 **PA3 → Low-trigger 릴레이 모듈 IN**으로 제어한다.
부팅 시 PA3 High(전원 OFF), PB12 open(ENABLE 해제)이며 START 후 전원을 먼저 켠다.
현재 비교 범위는 사용자가 2026-10-14에 선택한 **-0.5~+0.5**를 양 끝 포함 24개 위치로 나눈다.
기존 변환(90 V bias / 120 V differential span / 200 V full scale)을 이어받아
현재 장착 방향에서는 드라이버의 X 채널 **A/B를 시스템 Y 스캔에 사용**하고,
C/D는 중앙 코드 29491에 고정한다. 스캔 순서는 +0.5→-0.5이며 23개 간격이다. 측정 라인은 24개이고 마지막 복귀를 포함해 총 25개 Y 슬롯이다. 기본 빠른 모드는 슬롯당 SOS 1회, 선택 가능한 느린 모드는 25회다.
`board_profile.h`의 `BOARD_MEMS_Y_USE_AB=1`이 현재 설정이며, 0으로 바꾸면 기존 C/D
스캔으로 돌아간다. 축 선택에 따라 허용 DAC 범위도 함께 바뀐다. START 초기 bias는
항상 네 채널 모두 중앙이다. 수직 이동 방향이 반대라면 `BOARD_Y_START_PERMILLE`과
`BOARD_Y_END_PERMILLE`을 서로 바꾼 뒤 빌드한다. Gecko X축, SOS, B-trigger timing,
24라인+1blank 구조와 두 FCLK 배선은 동일하다.
이는 기존 명령 범위의 균등 분할이며 새로운 각도 보정/물리적 최대 각도 인증은 아니다.

초기 **실험 프로파일**은 `profile_ready = true`, delay 500 us, pulse 10 us다.
부팅 시에는 IDLE이며 `START` 명령을 받아야 움직인다. 독립적인 MEMS 정착 시간과
Alazar record 길이는 MCU 시작 조건에서 제외했다. 정착과 광학 시작점은 데이터를 보며
하나의 GPIO delay로 맞춘다. 라인 수집 길이·샘플 수는 Alazar에서 설정한다.
SOS edge/전압, trigger pulse 요구사항, 배선은 실제 장비에서 확인해야 한다.

`REF_ON`/`REF_OFF`는 IDLE에서 기준 클럭만 출력/정지하며 Gecko Enable과 MEMS는
해제 상태, 릴레이는 OFF를 유지한다. 이를 이용해 MCU PA8의 0~3.3 V / 1.5 kHz를 먼저 측정한다.

## V13: Polygon을 끈 MEMS 단독 시험 (2026-10-15)

일반 `START`는 기존 Gecko + MEMS 스캔이다. `MEMS_START`는 IDLE에서만 시작하는
별도 진단 명령이며 Python GUI에 `MEMS_START (단독)` 버튼이 있다.
기존 운전을 STOP하고 `ACK:STOP`을 받은 뒤, FAULT이면 CLEAR 후 사용한다.
새 펌웨어를 기록하고 GUI를 종료한 다음 `tools/run_test_gui.cmd`로 다시 실행한다.

| 항목 | MEMS_START 동작 |
|---|---|
| Polygon 전원 / ENABLE / 기준 | PA3 High(릴레이 OFF), PB12 open(Disable), PA8 Low |
| MEMS 시작 | DAC reset/reference/power-up/LDAC 초기화와 bias → EN High → 기존 20/200/20 ms 시작 순서 |
| 스캔 기준 | SOS와 At Speed 대신 TIM6 supervisor의 내부 타이밍 사용 |
| 기본 이동 | 4 ms/슬롯, 24개 위치 + 복귀 1슬롯, 약 10 fps |
| 범위 / 이동 | A/B 차동, +0.5→−0.5, 일반 step / 프레임 복귀 0.5 ms 램프 |
| 디지타이저 | B-trigger Low, 물리 SOS 캡처·재무장과 속도 감시 비활성 |
| STOP | 마지막 성공 DAC tuple에서 200 ms 중앙 복귀 → 20 ms 유지 → MEMS EN OFF |
| FCLK / MEMS 전원 | 두 FCLK 연속 출력. MEMS 5 V는 별도 전원으로 계속 공급 |

`STATUS`에 `MODE=MEMS_ONLY INTERNAL_PERIOD_US=4000`이 표시된다.
`MEMS_SLOTS`와 `MEMS_FRAMES`는 내부 슬롯/프레임 **명령 수**이며, 실제 미러 위치나
출력 전압의 측정값이 아니다. `SOS`, `LINES`, `FRAMES`는 물리 입력·수집 카운터라 이 모드에서는 0이다.
정지 후에도 마지막 MODE와 진단 카운터는 남고, 다음 일반 START가 GECKO 모드로 전환한다.
두 START는 실행 중 서로 전환할 수 없으며 STOP이 먼저 완료되어야 한다.

내부 슬롯은 1 ms supervisor에서 TIM5 경과 시간으로 판정한다. 지연된 tick을 몰아서
실행하지 않으므로 부하가 크면 슬롯이 길어질 수 있다. 광학/수집 동기화 기준으로 사용하지 않는다.
`BOARD_MEMS_SLOW_TEST=1` 빌드는 같은 명령으로 100 ms/슬롯 시험도 가능하다.
DAC/SPI 오류의 즉시 EN OFF, 시작·복귀 실패 처리, watchdog은 유지한다.
이 모드로 Polygon 동작 여부와 Vref 소실을 비교할 수 있지만 소프트웨어는 Vref를 측정하지 않는다.

## Gecko 전원 릴레이와 ENABLE (2026-10-14)

사용자 모듈은 Songle **SRD-05VDC-SL-C** 릴레이가 실장된 IN/VCC/GND 보드다.
사용자 실측은 **Low에서 ON, 3.3 V 또는 open에서 OFF**다. 이전 High-trigger 설정을 정정했다.
PA3는 push-pull active Low, 내부 pull-up, 초기 High(OFF)로 설정한다. open에서도 OFF인 현상은
모듈 내부에 해제 바이어스가 있음을 시사하지만, open 상태의 전압을 측정한 것은 아니다.
Gecko 24 V를 연결하기 전에 무부하 COM–NO 접점으로 PA3 Low에서 붙고 High에서 열리는지 확인한다.
PA3는 TT_a 핀이므로 5 V를 인가하지 않는다. 모듈에 5 V를 공급하고 MCU에서 IN을 분리한 상태에서
IN의 전압도 확인한다. 5 V가 나오는 모듈은 직접 연결하지 않고 적절한 버퍼로 연결한다
([ST 데이터시트의 핀 정의/입력 전압 제한](https://www.st.com/resource/en/datasheet/stm32g474ce.pdf)).

| 연결 | 배선 |
|---|---|
| 전원 제어 | 3.3 V 인터페이스 호환 확인 후 MCU **PA3 → 릴레이 IN**, 10 kΩ를 PA3–**3.3 V**에 외부 pull-up |
| 릴레이 공급 | **별도 5 V → VCC**, GND → MCU 공통 GND. GPIO로 코일을 직접 구동하지 않음 |
| Gecko 전원 | 24 V 공급 + → **COM**, **NO → Gecko 1번**, NC는 사용하지 않음 |
| 공통 기준 | 24 V 공급 − / Gecko 2·5번 / MCU GND 연결 |
| Gecko ENABLE | **PB12 → Gecko 4번**, 수동 3.3 V/GND 연결 제거 |
| 속도/검출 | PA8 → Gecko 8번, Gecko 3번 → PB7. SOS/PA0, B-trigger/PA1은 기존 연결 |

Gecko 매뉴얼은 **전원을 켠 후 Enable**, **전원을 끄기 전에 Disable**을 요구한다.
PB12는 open-drain이라 해제 시 적극적으로 High를 출력하지 않고 **open**이 된다.
매뉴얼은 open도 Disable로 허용한다. 로직 애널라이저에서 해제 상태를 High로 보려면
필요에 따라 PB12에 3.3 V/10 kΩ pull-up을 둔다.

```text
BOOT/IDLE: PA3 High, PB12 open, PA8 Low, MEMS EN/B-trigger OFF, FCLK 1/2 ON
START:
  ENABLE/MEMS/B-trigger 해제 → PA3 Low → WAIT_POWER 500 ms
  → DAC 초기화/1.5 kHz 기준 PWM → PB12 Low → WAIT_SPEED
  → At Speed Low 100 ms 연속 확인
  → 네 채널 bias 기록 → MEMS EN High (FCLK는 부팅 후 계속 출력) → WAIT_MEMS
  → bias에서 20 ms 유지 → 200 ms 동안 첫 Y로 이동 → 20 ms 유지
  → SOS 수신 허용 → WAIT_SYNC → RUNNING
STOP 또는 오류:
  B-trigger/SOS/라인 램프 차단 → PB12 open → 기준 PWM OFF
  → MEMS EN/FCLK 유지, 현재 DAC 값에서 중앙 bias로 약 200 ms 복귀
  → 중앙에서 20 ms 유지 → MEMS EN Low (FCLK는 계속 출력)
  → Gecko Disable 후 최소 100 ms 및 MEMS OFF 확인 → PA3 High
  → 릴레이 OFF 대기 100 ms
  → STOP이면 IDLE / 오류이면 FAULT 유지
```

**500 ms / 100 ms / 100 ms는 초기 실험값**이며 매뉴얼의 지정 지연값이 아니다.
`board_profile.h`의 `BOARD_GECKO_POWER_ON_WAIT_US`, `BOARD_GECKO_DISABLE_HOLD_US`,
`BOARD_GECKO_POWER_OFF_WAIT_US`에서 조정한다. 24 V 또는 접점을 읽는 power-good 입력은 없으며
`POWER_CMD`는 PA3의 **명령 상태**다. 실제 24 V 상승/하강과 릴레이 동작은 별도로 측정한다.
로직 애널라이저의 3.3 V 채널에 24 V를 직접 넣지 않는다.

전원 OFF 중에는 STOPPING이고 START/DELAY/CLEAR/REF_ON을 거부한다. FAULT에서도
`SHUTDOWN_PENDING=1` 동안 CLEAR를 거부한다. 반복 STOP은 전원 차단 대기를 연장하지 않는다.
`ACK:START`는 시작 요청 수락이며 이후 오류는 STATUS로 확인한다. **`ACK:STOP`은 전원 OFF 명령과
MEMS 중앙 복귀/EN 해제와 100 ms 대기까지 완료한 뒤** 비동기로 전송한다(스캔 중 정상 STOP은 약 320 ms 이상). UART와 watchdog은 계속 실행한다.
정상 Python 연결 해제도 이 ACK를 기다린다. UART RX 오류로 부분 명령/응답 세대가 바뀌어도 전원 OFF는 끝낸다.

`STATUS ERROR`는 FAULT를 발생시킨 **첫 오류를 유지**한다. 정지 후 모터가 관성으로 회전하면서
추가 SOS/캡처 오류가 발생해도 원래 오류를 덮어쓰지 않는다. CLEAR 후 새 실행에서는 새 첫 오류를 기록한다.

Fatal 오류 경로는 ENABLE을 먼저 해제하고 CPU cycle counter로 100 ms를 기다린 뒤 PA3를 High(릴레이 OFF)로 올린다.
watchdog/전원 소실/리셋 중의 순서는 소프트웨어 지연으로 보장할 수 없으므로 외부 pull-up과
NO 접점을 사용한다. MCU·릴레이 모듈 전원은 Gecko의 스위칭된 24 V와 별도로 유지한다.
연결된 Gecko 24 V를 코드 생성/다운로드 전에 수동으로 끄고, 먼저 무부하 릴레이와 로직 파형을 확인한다.
**이전에 안내한 PA3–GND 10 kΩ pull-down은 제거한다.** Low에서 ON인 모듈을 켤 수 있다.
전원 OFF를 위한 pull-up은 MCU 3.3 V에 연결하고 5 V에는 연결하지 않는다.


## V12: 4 ms 슬롯 / 10 fps 복원 (2026-10-15)

사용자가 전원을 변경한 뒤 아직 재발하지 않는다고 보고하여 원래 속도로 복원했다.
전원 변경의 장기 효과나 순간 전류와 고장의 인과관계는 아직 계측으로 확정하지 않았다.
현재 기본 빌드는 `BOARD_MEMS_SLOW_TEST=0`이며 CubeIDE와 `build.ps1` 모두 같은 기본값이다.
현재 부팅 태그는 `BOOT:FMCW_G474_GECKO_V13_FAST_DMA24_MODE0`이다.
`START`/`STOP` 사용법은 같으며 `STATUS`에서 `SOS_PER_SLOT=1`, `LINE_RAMP_US=0`,
`FLYBACK_RAMP_US=500`을 확인한다. SOS 약 4000 us에서 FRAMES는 초당 약 10 증가한다.

| 항목 | 선택 가능한 느린 시험 (`BOARD_MEMS_SLOW_TEST=1`) | 현재 기본 빠른 모드 (`BOARD_MEMS_SLOW_TEST=0`) |
|---|---|---|
| Gecko 기준 / 실제 SOS | 1500 Hz / 약 250 Hz | 동일 |
| Y 슬롯당 SOS | 25회 (`SOS_PER_SLOT=25`) | 1회 |
| Y 슬롯 간격 | 약 100 ms | 약 4 ms |
| 일반 라인 / 복귀 | 각각 80 ms 램프 + 약 20 ms 유지 | 직접 step / 0.5 ms 램프 |
| 프레임 | 24 측정 위치 + 1 복귀, 약 2.5초 (0.4 fps) | 24 + 1, 약 0.1초 (10 fps) |
| SPI | Mode 0, 9 MHz, CS Low당 3-byte DMA/24 clocks | 동일 |
| FCLK 두 출력 | 약 18.4615 kHz, 계속 출력 | 동일 |

느린 시험을 선택하면 TIM7이 8 ms마다 총 10단계 smoothstep을 기록한다. 모든 물리 SOS는 계속 주기·유실
검사를 받으며 중간 24회에는 다음 Y 쓰기와 B-trigger를 만들지 않는다. 이동 중에도
blank SOS는 재무장할 수 있지만 다음 측정 트리거의 준비는 이동 완료 후만 허용한다.
느린 램프 deadline은 90 ms이며, 정지한 TIM7은 `MEMS_MOVE_DEADLINE`으로 검출한다.

**느린 모드는 움직임과 Vref 유지 여부를 비교하는 시험이다.** B-trigger는 각 측정 슬롯의 첫 SOS에서
기존 delay 후 발생하므로 80 ms 이동 중에도 나간다. 이동 완료 후 수집을 보장하지 않으며,
delay 범위는 실제 4 ms SOS를 기준으로 계속 1~3739 us다. 복귀 슬롯 전체에는 trigger가 없다.
시작/STOP의 bias·200 ms 이동·20 ms 유지, 전원·At Speed·SOS 감시도 유지한다.

Python GUI는 현재 빠른 프로파일과 선택 가능한 느린 프로파일을 모두 지원한다.
`tools/run_test_gui.cmd`로 실행한다. 현재 파서는 느린 시험의
`LINE_RAMP_US=80000 FLYBACK_RAMP_US=80000 SOS_PER_SLOT=25`도 받는다. 이전 GUI는
이 램프를 잘못된 상태로 판단해 STOP을 보낼 수 있다. GUI는 슬롯당 SOS 횟수와
실측 SOS 주기에서 구한 슬롯/프레임 시간을 표시한다. 예전 펌웨어도 계속 읽을 수 있다.

CubeIDE는 현재 헤더 기본값으로 빌드하면 10 fps다. CLI도
`build.ps1 -ToolchainBin <경로>`가 빠른 펌웨어를 `build/arm-fast`에 만든다.
느린 시험을 다시 하려면 헤더 값을 1로 바꾸거나 CLI에 `-SlowTest 1`을 지정한다.
CLI의 느린 펌웨어 경로는 `build/arm`이며 부팅 태그는 `BOOT:FMCW_G474_GECKO_V13_SLOW100_DMA24_MODE0`다.
이전 V11 느린 소스와 ELF는 `build/reports/g474-gecko/restore-fast10-20261015/before`와
`build/reports/g474-gecko/slow100-20261015/firmware`에 보존한다. 이전 V10 소스와 ELF는
`build/reports/g474-gecko/slow100-20261015/before` 및 기존 `spi-dma24-20261015`에 보존했다.

## D3459-X 전압 확인

[Mirrorcle 매뉴얼](https://www.mirrorcletech.com/pdf/Mirrorcle_MEMS_Drivers_5.x_-_User_Guide.pdf)
5·7·29쪽: D는 디지털 입력, 3459는 일련번호, X는 200 V 출력 범위다. 디지털형은
bias를 소프트웨어로 설정하므로 X의 표기만으로 bias 100 V를 강제하지 않는다.
현재 코드는 200 V full scale, bias 90 V, `VdifferenceMax=120 V`를 사용한다.
정규화 명령 ±0.5에서 A/B는 각각 60~120 V, A−B는 −60~+60 V이며 C/D는 90 V다.
미러 자체의 허용 전압은 별도의 미러 characterization report가 기준이다.
이 환산은 드라이버 모델과 일치하지만, 사용자 측정의 5 V 유지·Vref 1.25→0 V
현상의 원인은 아직 계측으로 확정되지 않았으며 전원 변경 후 재발 여부를 관찰 중이다.

## MEMS 시작·복귀와 라인 램프

현재 기본 부팅 태그는 `BOOT:FMCW_G474_GECKO_V13_FAST_DMA24_MODE0`다. FCLK 두 채널은
`board_init()` 완료 시 한 번 시작하며 IDLE/START/STOP/FAULT 동안 계속 출력한다.
EN 전 DAC 초기화와 네 채널 Vbias 기록을 완료하고, EN 이후 위치를 이동한다.
FCLK를 부팅부터 계속 켜는 것은 사용자가 요청한 legacy 운용 방식이다.
MEMS의 5 V 전원은 별도로 공급하며 이번 코드가 개폐하지 않는다. bias/최대 DAC 범위,
시스템 Y에 사용하는 A/B 채널과 24개 위치는 기존 값을 유지한다.

- 시작: bias에서 EN을 켜고 20 ms 유지 → 첫 위치까지 약 200 ms 이동 → 20 ms 유지.
- 정상 STOP 및 스캔 신호 오류: B-trigger/SOS/라인 이동 차단, Gecko Disable → 마지막으로
  기록한 DAC 값에서 중앙 bias까지 약 200 ms 복귀 → 중앙 20 ms 유지 → MEMS EN OFF, FCLK 유지.
  Gecko 전원 릴레이는 MEMS OFF와 기존 Disable 대기 조건을 모두 만족한 뒤 OFF한다.
- DAC 쓰기 실패/쓰기 시간 초과: 추가 램프 명령을 보내지 않고 즉시 MEMS EN OFF, FCLK 유지.
  fatal fault, clock loss, watchdog/reset도 느린 복귀를 보장할 수 없다.
- 빠른 모드(`BOARD_MEMS_SLOW_TEST=0`)의 일반 Y라인: SOS IRQ에서 **A/B/C/D tuple을 1회 직접 갱신(step)**.
  25번째 blank 프레임 복귀: TIM7의 50 us 간격 **10단계/명목 500 us** 램프.
  끝에서 기울기가 줄어드는 smoothstep을 사용하고, 마지막 단계는 목표 DAC 값을 정확히
  기록한다. 24라인+1blank/250 Hz/10 fps 구조는 유지한다.

시작·종료 이동은 1 ms마다 한 단계만 갱신한다. 감시 tick을 놓쳐도 큰 값으로 점프하거나
SPI 쓰기를 몰아서 따라잡지 않으며 시간이 늘어난다. STOP이 라인 이동 도중 들어오면
해당 램프를 취소하고 **마지막 성공 DAC 명령값**부터 중앙 복귀를 시작한다. 실제 미러
위치 피드백은 없으며 이 값은 명령값이다. 반복 STOP은 복귀나 전원 대기를 다시 시작하지 않는다.

빠른 모드의 프레임 복귀 램프 500 us는 타이머 단계 시간이다. SOS IRQ 지연과 마지막 SPI 쓰기가 더해질 수
있고 드라이버 필터/미러 정착 시간은 별도로 측정한다. B-trigger는 계속 SOS 기준으로
나가므로 작은 delay에서는 일반 라인 DAC 쓰기/미러 이동 중에도 수집을 시작할 수
있다. delay와 Alazar record 길이를 실측해 맞추고 다음 SOS 전까지 수집을 끝낸다.
활성 소프트웨어 램프가 deadline(빠른 모드 750 us / 느린 모드 90000 us)을 넘으면 `MEMS_MOVE_DEADLINE`으로 수집을 차단하고
중앙 복귀한다. 오류가 난 프레임은 수집 데이터로 사용하지 않는다.

`STATUS`는 `MEMS_EN`, `MEMS_PHASE`, `LINE_RAMP_US`, `FLYBACK_RAMP_US`를 제공한다.
기본 빠른 모드의 `LINE_RAMP_US=0`은 일반 라인 step, `FLYBACK_RAMP_US=500`은 복귀 램프를 뜻한다. 선택 가능한 느린 모드는 둘 다 80000 us다. `MEMS_PHASE`는 OFF,
BIAS_HOLD, MOVE_START, START_HOLD, SCANNING, MOVE_CENTER, CENTER_HOLD 중 하나다.
`SHUTDOWN_PENDING`은 MEMS 복귀와 전원 차단을 모두 포함하며, `ACK:STOP`은 둘 다 끝나야
나간다. 정상 스캔 중 STOP은 명목 약 320 ms 이상이며, Python의 1.5초 응답 timeout 안에
끝나도록 초기값을 정했다. MEMS EN이 켜지기 전 STOP은 기존 약 200 ms 전원 시퀀스를 사용한다.

`Core/Inc/board_profile.h`에서 bias 유지, 시작·종료 단계 수/간격과 정착 대기를 조정한다.
20/200/20 ms와 500 us는 **초기 실험값**이며 매뉴얼이나 미러 데이터시트가 정한 정착 시간이 아니다.
CubeMX TIM7의 초기값은 PSC 143 / ARR 49로 유지하고, 램프 시작 시 프로파일에 따라 ARR 49 또는 7999를 적용한다. `board_init()`는 초기값을 검사한다.

2026-10-14 이전 V5 램프 버전 검증: CubeIDE Debug/Release 오류·경고 0개, strict Arm GCC 빌드 통과,
A/B 호스트 Debug/Release 및 C/D 호스트 Debug 통과, Python/Tk 21개 테스트 통과.
Cortex-M4 에뮬레이터에서 실제 SPI 직렬화와 EN/FCLK/타이머 코드를 실행해
879회 네 채널 DAC 갱신, bias 상태의 EN 상승, 중앙 도달 후 EN 하강, 라인 중간 STOP,
1 us pulse와 동시에 진행되는 500 us 램프 및 24라인+1blank를 확인했다.
실제 미러 응답·전압·정착·수집 품질은 사용자 장비에서 확인해야 한다.

2026-10-14 FCLK 정정: legacy H750의 `240 MHz / 1000 / 13`과 동일한
18.4615 kHz를 유지하고, TIM3 CH1/CH2의 pulse를 3600에서 3900으로 바꿔
Mirrorcle 드라이버 매뉴얼의 50% duty에 맞췄다. 두 출력은 PC6/PB5이며
`board_init()`는 양쪽의 50% duty와 기존 주파수 설정을 검사한다. 이 주파수의
필터 cutoff 환산은 약 307.69 Hz다. 실제 미러의 정착 시간이나 권장값을 뜻하지 않는다.
이 변경은 SOS 4 ms, 라인/프레임 복귀 명목 500 us, 24+1 프레임 설정을 유지한다.
이전 V6 ±0.8 버전의 수정 전 CubeMX TIM3 초기화(3600)는 50% 검사 실패 bit 1024, 수정 후(3900)는
실패 bit 0임을 실제 ST HAL/ARM 레지스터 모델에서 확인했다. 재생성 후 Core 변경은
`tim.c`, `board_g474.c`, `app.c` 3개로 제한됐고 호스트 Debug/Release,
실제 SPI/시퀀스 모델, strict Arm GCC 및 CubeIDE Debug/Release 빌드를 통과했다.
CubeIDE 오류·경고는 모두 0개다. legacy UART v1과 현재 24개 DAC 위치 및 H750
패킷 생성 함수의 96개 단어도 일치했다. 사용자가 제공한 SPI 4565 tuple은
18회 flyback을 포함해 현재 25슬롯/10단계 반복 명령과 모두 일치했다.
검증 기록은 `build/reports/g474-gecko/fclk-duty-20261014/`에 있다.

2026-10-15 FCLK 연속 출력: PC6/PB5의 약 18.4615 kHz, 50% 출력을 MEMS EN 제어와
분리했다. 초기화 후 START 이전에도 출력하며, STOP/오류/재START에서 TIM3 카운터를
초기화하거나 출력 핀을 GPIO Low로 바꾸지 않는다. fatal 출력 차단도 이미 실행 중인
FCLK는 유지한다. 전원 소실, 하드웨어 reset, clock failure 중 연속성/주파수는 보장할 수 없다.
MEMS EN과 Gecko 전원/Enable, 중앙 복귀 시퀀스는 기존대로 제어한다.

2026-10-15 legacy 비교를 위해 SPI1을 Mode 0(CPOL=0, CPHA=0)으로 변경했다.
CubeMX IOC, 생성된 `spi.c`, `board_init()`의 설정 검사를 함께 맞췄다.
SCK는 9 MHz이며, 한 CS Low에서 3-byte DMA 버퍼로 24클록을 전송한다. FCLK 연속 출력은 유지한다.
로직 애널라이저도 Mode 0, MSB first, 8 bit, CS active Low로 설정한다.

현재 기본 부팅 태그는 `BOOT:FMCW_G474_GECKO_V13_FAST_DMA24_MODE0`이다. SPI 값의 정상 여부와 실제
미러/고전압 출력 응답은 구분하며, MCU에는 아날로그 출력이나 위치 피드백이 없다.

## 24클록 DMA 전송 (2026-10-15)

사용자 요청에 따라 `spi_word()`는 CPU의 8-bit DR 쓰기 반복 대신,
DMA1 Channel1 / DMAMUX SPI1_TX로 3-byte MSB-first 버퍼를 한 번 전송한다.
CubeMX IOC와 생성된 SPI/DMA 초기화도 함께 변경했다. SPI1의 NSS pulse insertion은 끈다.
CS를 내린 뒤 DMA를 시작하고, DMA TC → TX FIFO empty → BSY=0을 확인한 뒤 CS를 올린다.
DMA TC는 SPI FIFO 입력 완료이며 마지막 SCK 출력 완료와 다르다.
DMA 오류·무응답·FIFO/BSY timeout 시 DMA 요청과 채널을 정리하고 기존 DAC_FAILURE 경로로 종료한다.
TIM5 100 us timeout을 사용하므로 scan IRQ/interrupt lock 안에서도 SysTick이나 DMA IRQ를 기다리지 않는다.

G474 SPI의 하드웨어 frame 설정은 최대 16 bit이므로 내부 DataSize는 8 bit이다.
DAC에 전달하는 한 명령은 CS Low 하나에 24클록이며, A/B/C/D 한 세트는 24-bit 명령 네 개이다.
Mode 0, 9 MHz, DAC 명령·값, 두 FCLK 연속 출력, 24라인+1복귀와 시작/종료 시퀀스는 유지한다.
로직 애널라이저에서 CS Low 안에 24클록과 바이트 경계의 연속성을 실측한다.

이전 V10의 부팅 태그는 `BOOT:FMCW_G474_GECKO_V10_DMA24_MODE0`이다.
이 변경은 전송 방식 비교이며, 관측된 Vref 1.25 V→0 V 현상의 해결을 확인한 것은 아니다.
Mode 0의 하강 에지 setup/hold, 배선 신호 무결성, 드라이버 상태는 실제 장비로 검증해야 한다.
자동 DAC reset/reference 재설정으로 증상을 가리는 동작은 추가하지 않는다.

## 일반 라인 step 비교 (2026-10-14)

사용자가 정상 동작을 확인한 Mirrorcle 화면의 진폭 0.5를 기준으로 범위를
−0.5~+0.5로 줄였다. bias 90 V / differential span 120 V / full scale 200 V
변환은 유지하며, A/B 양 끝 코드는 39321/19661이다. 명령 환산 전압은
약 120/60 V이고 차동 범위는 약 ±60 V다. 24개 위치의 이동 간격은 `1 / 23`이며
측정 라인 수는 24개다. 1 LSB 미만 반올림 오차는 물리적 위치 보정과 구분한다.

`BOARD_MEMS_LINE_RAMP_ENABLED=0`으로 일반 라인은 한 번의 tuple 쓰기로 갱신한다.
`BOARD_MEMS_FLYBACK_RAMP_ENABLED=1`로 전체 범위 복귀는 기존 500 us 램프를 유지한다.
시작·종료의 200단계/명목 200 ms 이동, Gecko 시퀀스, 24+1 / 10 fps와 SOS/B-trigger
타이밍은 유지한다. 일반 라인의 로직 파형은 SOS마다 A/B/C/D 각 24 bit,
총 4회 CS 전송이어야 한다. blank flyback은 10 tuple/40회 CS 전송이고 B-trigger는 없다.
한 프레임의 DAC 갱신은 24회 일반 갱신 + 10회 복귀 갱신 = 34회다.

Python은 LINE_RAMP_US=0을 허용하고 LINE_RAMP_US / FLYBACK_RAMP_US를 각각 표시한다.
기존 실행 중인 GUI는 닫고 다시 실행한다. STEP은 DAC 명령을 직접 바꾸는 방식이고
드라이버의 하드웨어 필터가 계속 적용된다. 실제 미러 정착 시간은 SPI 시간과 다르며
하드웨어 증상이 해결됐는지는 새 펌웨어를 올린 뒤 확인한다. 일반 라인을 다시
500 us 램프로 비교하려면 `BOARD_MEMS_LINE_RAMP_ENABLED=1`로 빌드한다.
이 변경은 CubeMX 주변장치 설정을 바꾸지 않으므로 재생성 없이 CubeIDE 빌드할 수 있다.

## 실험 중 지연 조정

```text
DELAY 500     # 절대 지연 500 us
DELAY 1       # SOS 기준 1 us; DAC/MEMS 갱신 전에 trigger가 나갈 수 있음
DELAY +10     # 마지막 요청값에서 10 us 증가
DELAY -1      # 마지막 요청값에서 1 us 감소
STATUS        # 적용값 DELAY_US / 요청값 REQUESTED_DELAY_US 확인
```

실제로는 `#` 주석을 보내지 않고 각 명령 뒤 LF만 보낸다. IDLE에서는 즉시 설정하고,
명령은 하나씩 보내며 ACK/ERR(STATUS는 상태 응답)를 받은 뒤 다음 명령을 보낸다.
스캔 중에는 진행 중이거나 다음 SOS를 기다리며 이미 준비된 pulse를 유지한다. 다음
안전한 준비 구간(이전 pulse 완료 + SOS 차단 시간 경과)에서 요청을 적용하므로 요청
시점에 따라 다음 또는 그다음 SOS부터 바뀐다. 여러 delta 요청은 마지막 요청값에 누적한다.
타이머를 멈추고 입력을 차단한 상태에서만 CNT/UG/compare를 준비하며, SOS 이후 진행 중인
counter는 재시작하지 않는다. 전원 reset 시 초기 500 us로 돌아간다.

허용 범위는 **1~3739 us**, 조정 단위는 **1 us**다. TIM2 출력을 SOS 전에 준비하므로
trigger는 IRQ/DAC 쓰기와 독립적으로 SOS+D에서 발생한다. 작은 D에서는 trigger가
새 DAC 값 및 MEMS 위치가 적용되기 전에 나갈 수 있으며 사용자가 실측해 조정한다.
상한은 다음 SOS와 pulse가 겹치지 않도록 유지한다. Alazar에서는 실제 수집이 다음 Y 이동
전까지 끝나도록 delay 이후 남는 시간을 기준으로 record 길이를 설정한다.

WeAct QFN48 V1.0의 8 MHz HSE를 사용한다. HSE 실패/소실 시 출력 해제 후 멈추며
부정확한 내부 clock으로 스캔을 재개하지 않는다. 독립 watchdog도 정상 루프가
멈췄을 때 reset시키며 reset 후에는 IDLE이다. reset 중 출력 상태는 외부 pull 저항으로
정한다(Gecko Disable / MEMS Disable / B-trigger Low).

## Python 테스트 프로그램

`tools/run_test_gui.cmd`를 더블클릭하면 COM 포트 선택, 스캔 버튼, delay 조정과 상태
표시 화면을 연다. 이 PC에는 프로젝트 전용 `build/python-uart/` 환경과 pyserial을
준비했다. `START`, `STOP`, `CLEAR`, `REF_ON`, `REF_OFF`, `STATUS` 버튼과
delay 절대값 / ±1 / ±10 us 조정을 지원한다.

1. **3.3 V TTL USB-UART 어댑터**를 아래 표처럼 연결하고 어댑터를 PC에 연결한다.
   보드 USB-C는 MCU의 native USB에 연결되어 있으며 UART 변환기가 없다. 이번 UART
   펌웨어에서는 보드 USB-C를 전원 공급용으로 사용할 수 있고 CDC COM 포트를 만들지 않는다.
   Windows 장치 관리자의 `포트(COM 및 LPT)`에서 **어댑터의 COM 번호**를 확인한다.

   | MCU 보드 | USB-UART 어댑터 |
   |---|---|
   | PA9 · USART1 TX (WeAct QFN48 V1.0 회로도 P1-9) | RXD |
   | PA10 · USART1 RX (P1-10) | TXD |
   | GND | GND |

   보드가 USB-C 등으로 별도 전원을 받으면 어댑터의 VCC는 연결하지 않는다. TX/RX를
   교차 연결하고 **3.3 V 신호 레벨**을 사용한다. RS-232 전압 또는 5 V TX를 사용하지 않는다.
   보드 revision/실크의 PA9·PA10을 먼저 확인한다. PA3는 릴레이로 유지한다.
2. 프로그램에서 해당 COM 포트를 선택하고 **연결**을 누른다. 먼저 `STATUS`로
   펌웨어 응답을 확인하며 스캐너를 자동 시작하지 않는다.
3. `REF_ON`/`REF_OFF`로 기준 PWM을 확인하고, `START` 후 상태 전환을 확인한다.
4. 적용 delay / 요청 delay, At Speed, 오류, SOS 주기와 라인·프레임 counter를 보면서
   지연값을 조정한다. `POWER_CMD`와 `SHUTDOWN_PENDING`도 표시하며 상태 자동 조회는 0.5초마다 수행한다.
5. `STOP`으로 구동을 끝낸다. 정상적인 연결 해제·창 닫기도 STOP 응답을 받은 뒤
   포트를 닫는다. 통신 오류로 STOP 응답을 받지 못하면 정지 미확인으로 표시한다.

MCU의 ACK/ERR 또는 STATUS 응답이 올 때까지 다음 명령을 보내지 않는다.
STOP/연결 해제는 대기 중인 START·DELAY·상태 조회를 취소하며 이미 송신한 명령은
응답 또는 timeout까지 기다린 뒤 처리한다. 응답 timeout이나 MCU reset에서는 명령을
자동 재전송하지 않고 연결을 해제한다. MCU는 host keepalive로 자동 정지하도록
구현되어 있지 않으므로 통신 소실만으로 정지했다고 판단하지 않는다.

보드 없이 확인하려면 포트에서 **DEMO (가상 MCU)**를 선택하거나 다음을 실행한다.
데모는 화면·프로토콜 확인용이며 실제 MCU·미러 동작 검증은 아니다.

```powershell
# 프로젝트 폴더에서 실행
.\build\python-uart\Scripts\python.exe tools\g474_test.py --demo

# 터미널에서 명령을 직접 입력 (COM7은 실제 포트로 변경)
.\build\python-uart\Scripts\python.exe tools\g474_test.py --cli --port COM7
```

다른 PC에서는 Python 3.10 이상과 tkinter가 필요하며 아래처럼 전용 환경을 준비한다.

```powershell
python -m venv build\python-uart
.\build\python-uart\Scripts\python.exe -m pip install -r tools\requirements.txt
.\build\python-uart\Scripts\python.exe tools\g474_test.py
```

의존성은 pyserial 3.5 하나다. 어댑터 COM 포트를 **115200 baud / 8 data bits /
no parity / 1 stop bit**, flow control 없음으로 연다. MCU도 같은 물리 UART 속도다.
DTR/RTS는 열기 전에 비활성으로 설정하며 보드에 연결하지 않는다. 프로토콜은 ASCII
명령 + LF, 응답은 CRLF다([pyserial API](https://pyserial.readthedocs.io/en/latest/pyserial_api.html)).

테스트는 실제 COM 포트를 열지 않고 가짜 MCU, pyserial software loopback과 숨겨진
Tk 창으로 수행한다.

```powershell
.\build\python-uart\Scripts\python.exe -m unittest discover -s tests -p "test_g474_*.py" -v
```

## 코드 읽는 순서

| 순서 | 파일과 진입 함수 | 확인할 내용 |
|---|---|---|
| 1 | `Core/Src/main.c` · `main()` | 안전한 초기 출력 → CubeMX의 `MX_*` 초기화 → `App_Init()` → `App_Poll()` |
| 2 | `Core/Src/board_profile.c` · `board_scan_config`, `board_profile_init()` | 24개 Y 명령, 25슬롯, 500 us delay, 10 us pulse, qualification과 timeout 설정 |
| 3 | `Core/Src/app.c` · `App_Init()`, `App_Poll()`, `command()` | UART 명령, 상태 출력, 주 루프와 watchdog 갱신 |
| 4 | `Core/Src/scan_controller.c` · `scan_start()`, `scan_poll()`, `scan_on_sos()` | Gecko → At Speed → MEMS → SOS → Y 위치/trigger → 프레임 복귀의 상태 전환 |
| 5 | `Core/Src/board_g474.c` · `motor()`, `mems_enable()`, `write_y()`, `prepare_pulse()` | 실제 Enable 극성, 구동 PWM, AD5664 SPI, SOS 전 TIM2 compare와 출력 준비 |
| 6 | `Core/Src/stm32g4xx_it.c`와 `board_g474.c`의 `board_*_irq()` | SOS/TIM2, At Speed/EXTI7, 1 ms 감시/TIM6 interrupt의 연결 |
| 7 | `Core/Src/uart_console.c`, `console_queue.c` | UART 수신 버퍼, 비동기 전송, RX 오류 시 불완전 명령 폐기 |
| 8 | `.ioc`, `Core/Src/tim.c`, `spi.c`, `gpio.c`, `usart.c` | CubeMX 설정과 생성된 클록·핀·주변장치 초기화 |
| 9 | `tests/scan_controller_tests.c`, `tests/uart_console_tests.c` | 스캔 순서와 UART 명령·버퍼·RX 오류 검증 |

실제 라인 진행은 SOS가 발생시킨 TIM2 interrupt에서 실행한다. `App_Poll()`은 UART,
상태 감시와 watchdog 갱신을 담당한다. `scan_port_t`의 callback이 상태 제어를 실제
보드 제어 함수에 연결하므로 같은 스캔 로직을 PC에서 가짜 보드로 테스트할 수 있다.

상태 흐름은 `IDLE → WAIT_POWER → WAIT_SPEED → WAIT_MEMS → WAIT_SYNC → RUNNING`이다.
STOP은 `STOPPING → IDLE`로 전원을 차단하고, 오류는 차단 완료 후에도 FAULT로 남는다.
At Speed는 Gecko ENABLE 이후 100 ms 유지하고, 네 DAC 채널을 bias에 둔 채 이미 출력 중인 FCLK를 유지하며
MEMS EN을 켠다. bias에서 20 ms 유지한 뒤 200단계/약 200 ms로 첫 Y 위치에 이동하고
20 ms 유지한 다음 SOS를 허용한다. 이 동안 `WAIT_MEMS`이며 B-trigger는 없다. 정상 SOS 주기 3개를 확인하려면 4개 edge가 필요하며,
이를 확인한 edge까지는 blank이고 그 다음 SOS부터 첫 라인을 수집하도록 trigger를 출력한다.
첫 라인은 이미 설정한 +0.5를 유지하고, 이후 라인에서 -0.5까지 순서대로 이동한다.
24라인의 trigger가 끝난 뒤 25번째 SOS는 첫 Y로 복귀하는 blank다.

이전 pulse 완료와 입력 차단 시간이 지난 뒤 다음 SOS의 TIM2 compare/period/출력을
미리 준비한다. SOS에서는 하드웨어가 counter를 시작해 **D 뒤 B-trigger, W 뒤 Low**를
만들고, 일반 라인 SOS IRQ에서는 Y 목표 tuple을 한 번에 갱신한다. 복귀 blank에서만
TIM7이 독립적으로 0.5 ms 동안 DAC를 갱신한다. 1 us pulse가 IRQ 진입 전이나 DAC 쓰기
중 끝나도 SOS 처리 후 UIF를 확인해 라인 완료를 한 번만 센다. Qualification과 복귀
blank에는 출력을 준비하지 않는다. DAC 실패나 준비 마감 오류는 출력을 끄고 FAULT로 간다.
짧은 D에서는 오류를 감지하기 전에 이미 trigger가 나갔을 수 있으므로 해당 프레임은
유효 데이터로 사용하지 않는다.
MEMS Enable은 라인과 프레임 복귀, 종료 중앙 복귀 동안 유지한다. 정상 STOP/스캔 오류는 중앙 복귀 후 해제하고, DAC 실패 및 fatal/reset은 즉시 해제한다.

At Speed 소실은 WAIT_MEMS/WAIT_SYNC/RUNNING에서 **핀 High가 연속 20 ms** 유지될 때만
SPEED_LOST로 정지한다. `BOARD_GECKO_SPEED_LOSS_HOLD_US=20000`을 사용하며 0은
기존 즉시 정지다. 20 ms 전에 Low로 회복하면 소실 타이머를 취소하고, 서로 떨어진
짧은 High 구간은 누적하지 않는다. 감시 tick과 EXTI뿐 아니라 SOS 처리에서도 같은
기준을 적용하므로 정상 SOS가 이어지면 짧은 At Speed glitch 동안 Y/B-trigger를 계속
진행한다. 1 ms 감시 tick 기준 지속 소실의 실제 검출은 보통 약 20~21 ms이며,
deadline에 도달한 후 회복한 입력은 이미 만료된 소실을 지우지 않는다.

START의 Low 연속 100 ms 확인은 유지한다. SOS 12 ms 누락/3.8~4.2 ms 주기 범위와
DAC/trigger 마감 검사는 독립적이다. 따라서 SOS까지 끊기면 At Speed grace 중에도
먼저 SOS_TIMEOUT으로 정지할 수 있다. STATUS의 AT_SPEED는 디바운스 판정이 아닌
현재 핀의 원시 값이어서 grace 중에는 RUNNING/AT_SPEED=0이 함께 보일 수 있다.

`LINES`/`FRAMES`는 MCU가 생성한 trigger 완료를 센 값이다. Alazar의 실제 수집 성공을
읽어 확인하는 값은 아니다. Alazar를 수집 대기 상태로 준비한 뒤 `START`하고,
광학 X 시작점, Y 응답, DAC 쓰기 시간과 실제 trigger 전압/폭을 장비로 확인한다.
SPI 명령 형식은 기존 AD5664 코드의 24-bit word를 사용한다. 현재 MCU는 사용자 요청으로
legacy와 같은 Mode 0으로 송신한다. DAC의 하강 에지 수신에 대한 실제 setup/hold는
핀에서 측정한다([ADI 데이터시트](https://www.analog.com/media/en/technical-documentation/data-sheets/ad5624r_5644r_5664r.pdf)).

## CubeMX에서 열기 / CubeIDE에서 빌드

1. STM32CubeMX에서 `FMCW_G474_GeckoMEMS.ioc`를 연다.
2. MCU는 **STM32G474CEU6 / UFQFPN48**, HSE는 **8 MHz crystal**, SYSCLK는 **144 MHz**다.
3. `Project Manager → Toolchain / IDE`는 **STM32CubeIDE**, `Keep User Code when re-generating`은 켜 둔다.
4. `Generate Code`를 실행한다. STM32CubeG4 **1.6.1**을 사용한다. 필요한 HAL/CMSIS 파일은 `Drivers/`에 복사되어 있다.
5. CubeIDE에서 `File → Import → General → Existing Projects into Workspace`로 이 폴더를 선택한다.
   `.project`와 `.cproject`가 있는 **FMCW_G474_GeckoMEMS**를 가져온 뒤 Debug 또는 Release를 빌드한다.

가져오기 경로는 `legacy/firmware/mcu/FMCW_G474_GeckoMEMS` 최상위 폴더다.
`build/`의 검증본이나 백업본을 가져오지 않는다. 기존 workspace에 같은 이름의 임시
프로젝트가 등록되어 있다면 Project Explorer에서 그 프로젝트를 `Delete`하고,
**`Delete project contents on disk`는 체크하지 않아** workspace 등록만 해제한 뒤
최상위 폴더를 다시 가져온다. 임시 프로젝트 파일은 저장소의 무시되는
`build/reports/g474-gecko/cubemx/archived-projects/`에 보존하고, 검색되지 않도록
프로젝트 설정 파일 이름에 `.saved`를 붙여 두었다.

초기화 코드는 `main.c`, `gpio.c`, `tim.c`, `spi.c`, `iwdg.c`, `usart.c`다.
`main.c`의 `USER CODE`에서 초기 출력 해제, `App_Init()`, `App_Poll()`을 연결하고,
`stm32g4xx_it.c`의 `USER CODE`에서 SOS / At Speed / 주기 감시와 오류 처리를 연결한다.
스캔·명령 코드는 별도 파일에 있으므로 Generate Code로 다시 생성해도 보존된다.

| CubeMX 설정 | 초기 값 |
|---|---|
| TIM1 CH1, PWM1 | PSC 1 / ARR 47999 / pulse 24000 → 1.5 kHz, 50% |
| TIM2 CH1 trigger / CH2 PWM2 / One Pulse | falling TI1FP1, filter 3, PSC 143 / ARR 509 / pulse 500 → delay 500 us, width 10 us |
| TIM3 CH1 / CH2, PWM1 | PSC 0 / ARR 7799 / pulse 3900 → FCLK 18.4615 kHz, 50% |
| TIM5 internal | PSC 143 / ARR 4294967295 → 1 MHz timestamp |
| TIM6 internal + interrupt | PSC 143 / ARR 999 → 1 ms supervision/start/park steps |
| TIM7 internal + interrupt | PSC 143 / ARR 49 → 50 us line steps, priority 0; only runs during a line ramp |
| SPI1 Half-Duplex Master | 8 bit, mode 0(CPOL=0, CPHA=0), prescaler 16 → 9 MHz; MOSI 송신만 사용 |
| USART1 Asynchronous | PA9 TX / PA10 RX, AF7, 115200 / 8-N-1, flow control 없음, interrupt priority 5 |
| USART1 clock | PCLK2 144 MHz, oversampling 16, BRR 1250 |
| IWDG | prescaler 32 / reload 249 → nominal 250 ms |

TIM2 CH1은 `tim.c`의 `USER CODE TIM2_Init 2`에서 `HAL_TIM_IC_ConfigChannel()`로
**TI1 직접 입력 캡처(CC1S=01)**를 명시한다. G4 CubeMX의 TI1FP1 trigger-only 설정은
극성/필터만 설정하고 CC1S를 입력으로 바꾸지 않는다. CC1S=00인 채 CC1E를 켜면
PA0가 출력으로 동작할 수 있으므로 `board_init()`에서 입력 선택·필터·AF를 검사한다.
초기 안전 설정과 fatal 오류 경로에서도 PA0를 GPIO 입력으로 유지한다. 센서가 없을 때
내부 pull-up 때문에 High인 것은 정상이며, 센서의 Low pulse가 이 핀을 내려야 한다.

### SOS 잡음 차단

유효 SOS를 처리하는 IRQ에서 CH1 캡처(CC1E/CC1IE)와 slave trigger(SMS)를 함께 닫는다.
현재 B-trigger를 만드는 counter, ARR, CCR2 및 update interrupt는 그대로 유지한다.
`BOARD_SOS_BLANK_US=1000` 이후 첫 TIM6 감시 tick에서 다시 열기 때문에 정상 IRQ 처리
조건의 실제 차단 시간은 약 **1~2 ms**다. pulse가 더 길면 pulse 완료까지 차단을
연장하고 다음 SOS를 준비한다. 정상 SOS 최소 간격 3.8 ms보다 짧은지
`board_init()`에서 검사한다. 차단 중 추가 edge는 Y 위치·라인/프레임 counter·B-trigger를
진행시키지 않고, pulse가 끝난 뒤 TIM2를 다시 시작하지도 않는다. STOP/오류 때는 입력을
닫아 두고 다음 At Speed 확인 후 MEMS를 켤 때 다시 연다. 따라서 `SOS` counter는
WAIT_SYNC/RUNNING에서 받아들인 edge 수이며, 차단 중 실제 물리 edge 수는 알 수 없다.

별도로 IC1F=3은 144 MHz에서 같은 level의 연속 8 sample(약 56 ns)을 요구한다.
이 필터는 TI1FP1 trigger와 캡처 입력에 공통 적용되어 아주 짧은 spike를 줄이고,
SOS 기준 delay에 수십 ns의 입력 필터 지연을 더한다. **1~2 ms 차단은 IRQ에서 입력을
닫은 뒤부터** 적용된다. IRQ 진입 전에 발생한 CC1OF는 여전히 CAPTURE_OVERRUN으로
정지하며, 차단 밖의 잘못된 주기는 SOS_PERIOD로 정지한다. 잡음이 원인이라는 확정이나
모든 overrun을 없앤다는 보장은 아니며, 외부 신호의 0~3.3 V 전압 조건도 여전히 필요하다.

PLS mini-SOS의 정격 전원은 5 V ±5%이므로 센서 전원을 3.3 V로 낮춰서 출력 전압을
맞추는 대신 5 V 전원 + 출력 level 변환을 사용한다. PA0는 5 V tolerant 핀이 아니다.
MEMS 드라이버의 +5 V는 별도 충분한 전류의 전원으로 공급하고 MCU와 GND를 공통으로 둔다.

TIM2 compare preload 해제, 채널 시작/출력 gate, SOS 이후 delay 갱신은 런타임 제어라
`board_g474.c`에서 수행한다. 초기 클록·타이머·SPI·UART 설정은 CubeMX가 담당한다.
핀을 바꾸면 빠른 GPIO gate 코드도 함께 바꿔야 하며 불일치는 컴파일/초기화 검사에서 거부한다.
`STM32G474CEUX_FLASH.ld`는 정상 SRAM **96 KiB**를 사용하고 CCM alias를 가정하지 않는다.
기계별 SDK 절대 경로는 저장하지 않는다.

## 빌드와 검증

2026-10-14 `DELAY 1` 구현은 DAC 완료 뒤 gate를 여는 방식에서 **SOS 전 타이머 준비**로
변경했다. MCU/UART/Python은 1~3739 us를 허용하며 기본값은 500 us다. 부팅 태그
`BOOT:FMCW_G474_GECKO_V13_FAST_DMA24_MODE0`으로 현재 10 fps UART 펌웨어를 구별한다. 검사에는 1 us에서의
24+1 프레임/시간 wrap, 늦은 요청의 현재 pulse 유지, IRQ 전·DAC 중 UIF, blank 차단이 포함된다.

SOS 차단 회귀 검사는 `tests/check_sos_blanking.py`로 실제 board IRQ/캡처·trigger gate와
scan controller ARM 코드를 실행한다. 차단 전후 chatter, pulse 완료 뒤 재시작 방지,
24라인+1blank, 긴 DELAY 유지, timestamp wrap, STOP/At Speed 소실, 차단 전 overcapture,
차단 밖 주기 오류를 검사한다. register event 모델이며 실제 센서 파형/필터 효과는
로직 애널라이저로 확인해야 한다.

이전 USB 버전의 2026-10-14 전원 시퀀스 검증: CubeMX의 PA3 출력 생성 및 재생성 시 Core/USB 39개 파일 보존,
CubeIDE Debug/Release와 별도 Arm GCC 빌드, 호스트 Debug/Release 스캔·USB 테스트,
Python 17개 테스트가 통과했다.
추가 회귀 테스트는 실제 `board_early_safe_pins()`/`MX_GPIO_Init()` ARM 코드의 GPIO 초기
설정과 ENABLE 해제 → 전원 OFF 쓰기 순서, 실제 relay callback의 **ON=Low/OFF=High**를
에뮬레이션한다. 무부하 모듈/실제 Gecko 동작은
사용자 장비에서 확인해야 한다.

```powershell
.\build\python-uart\Scripts\python.exe tests\check_power_gpio.py --toolchain-bin <Arm GCC bin directory>
```

이 ARM 테스트는 선택 의존성 `unicorn==2.1.4`를 사용하며 실제 COM/MCU에 접근하지 않는다.

기본 빌드는 CubeIDE다. 같은 생성 소스를 별도로 Arm GCC로 빌드할 수도 있다.

```powershell
.\build.ps1 -ToolchainBin <Arm GCC bin directory>
cmake -S . -B build/host -G "Visual Studio 17 2022" -A x64
cmake --build build/host --config Debug
ctest --test-dir build/host -C Debug --output-on-failure
```

CubeIDE는 `Debug/` 또는 `Release/`에 ELF를 만들고, 별도 스크립트는
기본 빠른 모드는 `build/arm-fast/`에 ELF, BIN, HEX, MAP을 만든다.
`-SlowTest 1`을 지정한 느린 모드는 `build/arm/`에 만든다. 보드에 쓰는 작업은 별도다.
빌드와 호스트 테스트는 실제 광학 동기화, 회전수, MEMS 정착, 디지타이저 수집 검증을
대신하지 않는다.

2026-10-12 검증: CubeMX 6.16.1 코드 생성과 재생성 시 사용자 코드 보존 확인,
CubeIDE 2.0.0 Debug / Release 빌드 성공(경고·오류 없음), Arm GCC 13.3.1 별도 빌드 성공,
MSVC 19.44 호스트 테스트 통과. 기존 Y 코드/균등 간격, 실행 중 delay 누적과 다음 SOS
적용, 숫자 입력 오류, 24+1 슬롯의 10프레임 진행, 시간값 wrap-around, 속도 qualification,
SOS/DAC/deadline 오류 시 출력 중단을 확인했다. 실제 보드에 flash하거나 구동한 결과는 아니다.

아래는 당시 DAC 후 gate 방식의 검증 기록이며 현재는 위의 SOS 전 준비 방식으로 대체했다.
같은 날 전체 검증에서 사용자 C 파일 5개에 GCC `-fanalyzer`, `-Wformat=2`, `-Wshadow`를
적용하여 통과했다. 이전 초기 버전의 호스트 테스트는 Debug/Release 모두 통과했고, 당시 순서 테스트로
첫 Y 기록 후 MEMS Enable, 각 Y 기록 후 trigger 허용, 복귀 시 Enable 유지,
STOP 시 trigger → MEMS → Gecko 해제, DAC 실패 시 trigger 차단을 확인했다.
기본 프로파일의 delay 100/3739 us 허용과 3740 us 거부도 확인했다.

## UART로 START / STATUS 테스트

1. ST-LINK를 PA13(SWDIO), PA14(SWCLK), GND에 연결한다. NRST 연결을 권장한다.
2. CubeIDE에서 프로젝트 Refresh → Clean → Build 후 `Run As → STM32 C/C++ Application`으로
   `Debug/FMCW_G474_GeckoMEMS.elf`를 기록하고 실행한다. Debug로 기록했다면
   `main()`에서 Resume/F8을 눌러 계속 실행한다.
3. 위의 PA9/PA10/GND 표대로 USB-UART 어댑터를 연결한다. 보드 USB-C와 어댑터 COM은
   서로 다른 연결이다. 어댑터의 COM 포트를 선택한다.
4. `tools/run_test_gui.cmd` → 새로고침 → 어댑터 COM → 연결 순서로 진행한다.
   연결 시 STATUS만 요청하며 초기 상태는 IDLE / ERROR=OK / READY=1이다.
   MCU reset 순간부터 연결했다면 `BOOT:FMCW_G474_GECKO_V13_FAST_DMA24_MODE0`도 보인다.
5. Gecko·MEMS 전원과 배선을 준비하고, Alazar를 trigger 대기로 둔 뒤 START를 누른다.
   ACK:START 후 WAIT_POWER → WAIT_SPEED → WAIT_MEMS → WAIT_SYNC → RUNNING을 확인한다.
6. STATUS에서 AT_SPEED=1, SOS_PERIOD_US 약 4000, FRAMES 초당 약 10 증가를 확인한다.
   `DELAY 1`~`DELAY 3739`를 사용할 수 있다. 종료는 STOP → STATUS로 확인한다.
   FAULT는 원인을 확인하고 전원 차단 완료 후 CLEAR로 해제한다.

UART IRQ는 1 byte 수신을 RX 큐에 넣고 다음 수신을 준비한다. 명령 파싱과 스캔
상태 변경은 주 루프에서 수행한다. RX는 512 byte, TX는 1024 byte이며 STATUS는
64 byte 단위 비동기 전송으로 나눈다. 전송 중 버퍼는 마지막 stop bit까지 유지한다.
큐 보호는 USART1 IRQ만 잠시 막으므로 priority 0 SOS/At Speed/TIM6 처리를 방해하지 않는다.

RX 큐 overflow는 현재 줄을 LF까지 폐기하고 `ERR:RX_OVERFLOW`를 보낸다. UART framing,
noise, overrun 오류는 부분/대기 명령을 폐기하고 LF까지 버린 뒤 `ERR:UART_RX`를 보낸다.
오류 후에는 새 줄에서 STATUS로 확인한다. 오류가 발생해도 진행 중인 TX를 변경하지 않고,
이미 시작한 STOP 전원 차단 시퀀스는 끝낸다. RX 오류가 스캔 FAULT를 뜻하지는 않는다.
Python은 `UART_RX`/`RX_OVERFLOW`를 통신 소실로 처리하여 명령을 재전송하지 않고
연결을 해제한다. 새 줄에서 STOP을 한 번 시도하지만 ACK를 확인한 정지로 표시하지 않는다.

UART에는 USB enumeration/reset 알림이 없으며 어댑터 분리 자체를 감지해 STOP하지 않는다.
정상 종료는 STOP ACK를 확인한다. Python은 응답 timeout 시 자동 재전송하지 않고 연결을
해제하며, STOP을 확인하지 못했으면 정지 미확인으로 표시한다. MCU reset 후에는 IDLE다.

COM이 없으면 어댑터 드라이버/USB 연결을 확인한다. COM은 있는데 응답이 없으면
PA9→RXD, PA10←TXD, 공통 GND, 115200 8-N-1, MCU 실행 상태를 확인한다.
실행 중 명령 통신은 UART, 펌웨어 업로드는 ST-LINK/SWD를 사용한다.

2026-10-14 UART 변경: `.ioc`에서 USB CDC를 제거하고 USART1 PA9/PA10을 활성화했다.
릴레이 PA3, A/B를 사용하는 시스템 Y축, At Speed 20 ms grace, SOS blanking,
SOS 전 trigger 준비 및 DELAY 1~3739 us 동작을 유지한다. 실제 어댑터 통신과 파형은
새 펌웨어를 보드에 올린 뒤 확인해야 한다.

이전 UART 버전 검증 결과: CubeMX 코드 생성 후 CubeIDE Debug/Release 오류·경고 0개, strict Arm GCC
빌드 통과, 기본 A/B 호스트 Debug/Release와 C/D 호스트 Debug 통과, Python/Tk 19개
테스트 통과. 실제 생성된 USART1 초기화와 ST HAL IRQ를 Cortex-M4 에뮬레이터에서
실행하여 PA9/PA10 AF7, BRR=1250, 8-N-1, IRQ priority 5, FE/ORE 복구와 마지막 stop bit까지
TX 버퍼 유지도 확인했다. TIM2/SOS blanking/릴레이 레지스터 회귀 검사도 통과했다.
실제 COM 포트나 MCU·릴레이·미러는 검증 과정에서 조작하지 않았다.

2026-10-13 PA0 수정: TI1FP1 트리거 설정만으로 CH1이 입력으로 바뀐다고 가정했던
초기화 오류를 수정했다. 실제 생성된 TIM2 초기화와 ST HAL을 Arm 에뮬레이터에서
실행했을 때 이전 코드는 CCMR1=0x7800(CC1S=00), 수정본은 0x7801(CC1S=01)이었다.
에뮬레이터는 레지스터 초기화 검증이며 실제 GPIO 전압·센서 신호를 대신하지 않는다.
입력 캡처 hook은 CubeMX 재생성 후에도 보존된다. 수정된 펌웨어를 보드에 재업로드해야 한다.

선택적 레지스터 회귀 검증(테스트용 의존성은 GUI 실행에 필요 없음):

```powershell
.\build\python-uart\Scripts\python.exe -m pip install unicorn==2.1.4
.\build\python-uart\Scripts\python.exe tests\check_tim2_registers.py --toolchain-bin <Arm GCC bin directory>
```
