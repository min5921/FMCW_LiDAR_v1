# Gecko X축 / MEMS Y축 요구사항과 구현 계획

## 사용자가 정한 구성

| 항목 | 요구사항 |
|---|---|
| MCU | WeAct STM32G474CEU6, UFQFPN48 |
| X축 | Precision Laser Scanning Gecko-Four, GECKO-4-OTS, 4면 / 25 mm |
| Y축 | 기존 MEMS mirror, SOS마다 다음 Y 위치로 이동 |
| 속도 명령 | MCU에서 0~3.3 V, 1.5 kHz PWM/주파수 기준 출력 |
| 속도 확인 | Gecko의 At Speed를 MCU 입력으로 받음 |
| Gecko 전원 | PA3에서 Low-trigger 5 V 릴레이 모듈 제어, COM–NO로 24 V 공급 개폐 |
| 라인 기준 | SOS kit → MCU → 지연 후 digitizer B-trigger |
| 프레임 | 목표 10 fps, 즉 프레임당 100 ms |
| Y 해상도 | 24~25라인 후보 중 초기 버전은 24라인 + 복귀 슬롯 1개 |

WeAct 공식 저장소는 CEU6와 CBT6를 구분한다. 이 프로젝트는 CEU6만 대상으로 한다.
[WeAct 보드](https://github.com/WeActStudio/WeActStudio.STM32G474CoreBoard),
[ST STM32G474CE 데이터시트](https://www.st.com/resource/en/datasheet/stm32g474ce.pdf).

## Gecko 매뉴얼로 확정한 값

사용자 지정 `GECKO-FOURUSERGUIDE26MAY20a` 원본의 도면(3쪽)과 I/O 설명(5쪽)을
대조했다. 커넥터는 JST ZHR8이다.

| Gecko 핀 | 역할 | 연결/동작 |
|---|---|---|
| 1 | 전원 | 별도 24 VDC ±10%, 시동 최대 0.5 A |
| 2, 5 | GND | 제어 신호 기준 GND |
| 3 | AT SPEED | open collector, **Low = at speed**, 10 kΩ로 MCU 3.3 V에 pull-up |
| 4 | ENABLE | **Low = 구동**, High 또는 open = 정지, MCU open-drain으로 제어 |
| 6 | 사용 안 함 | 도면은 INDEX지만 사용자 가이드 운영 지침은 Not used; 연결하지 않음 |
| 7 | NC | 연결하지 않음 |
| 8 | 주파수 기준 | TTL square wave, **50% duty**, 1.5 kHz |

매뉴얼의 계산은 `f_ref = RPM / 60 × 24`이다. 따라서:

```text
RPM = 1500 × 60 / 24 = 3750
f_SOS = 3750 × 4 / 60 = 250 Hz
T_SOS = 4000 us
```

운전 범위는 1000~4000 RPM, 기준 입력은 400~1600 Hz다. 코드도 이 범위를 벗어난
기준 클럭을 거부한다. 3.3 V GPIO에서 50% square wave를 만들되 매뉴얼의 함수발생기
권장 출력은 0~5 V다. 실제 Gecko 입력 high level을 확인하고 필요하면 3.3→5 V TTL
driver를 둔다. Gecko의 24 V를 WeAct 전원 입력에 연결하지 않는다. WeAct 회로도는
VCC IN 3.3~20 V를 표기한다. MCU와 SOS 전원도 각각의 정격으로 공급한다.

매뉴얼은 crystal-controlled reference를 요구한다. WeAct QFN48 V1.0 공식 회로도에
8 MHz ±10 ppm crystal이 있으므로 HSE PLL 144 MHz를 사용한다.
[WeAct QFN48 회로도](https://github.com/WeActStudio/WeActStudio.STM32G474CoreBoard/blob/master/Hardware/QFN48/WeAct-STM32G474CoreBoard_V10_SchDoc.pdf).

## 현재 V13 기본 10 fps / 선택 가능한 느린 모드 (2026-10-15)

사용자가 전원 변경 후 아직 정상이라고 보고하여 원래 4 ms/슬롯, 100 ms/프레임으로 복원했다.
CubeIDE 헤더와 CLI `build.ps1`의 기본값은 `BOARD_MEMS_SLOW_TEST=0`, `SOS_PER_SLOT=1`이다.
일반 라인은 직접 step, 25번째 복귀 슬롯은 0.5 ms 램프다. 24개 측정 슬롯 + 1개 복귀로 10 fps다.
부팅 태그는 `BOOT:FMCW_G474_GECKO_V13_FAST_DMA24_MODE0`다.
전원 변경의 장기 효과와 순간 전류가 원인이었는지는 아직 계측으로 확정하지 않았다.

이전 한 칸 100 ms, 약 2.5초/프레임 시험은 선택 옵션으로 보존한다.
헤더의 `BOARD_MEMS_SLOW_TEST=1` 또는 CLI의 `-SlowTest 1`로 선택하며,
`SOS_PER_SLOT=25`다. SOS 자체의 4 ms 주기 감시는 유지한다.
24개 측정 슬롯과 1개 복귀 슬롯 각각에 80 ms smoothstep 램프(8 ms × 10단계)와
약 20 ms 유지를 적용한다. Y 범위 ±0.5, A/B 채널, bias 90 V, full scale 200 V,
SPI Mode 0/9 MHz/DMA 24 clocks, FCLK 연속 출력, 시작·중앙 복귀 순서는 유지한다.
중간 raw SOS 24회는 Y/trigger를 진행시키지 않는다. B-trigger는 슬롯 첫 SOS 기준
지연으로 나가며 이동 중에도 발생한다. 이 비교는 수집 정착을 보장하는 프로파일이 아니다.
기본 `BOARD_MEMS_SLOW_TEST=0`의 빠른 모드 동작은 다음 절과 같다.

`MEMS_START`는 Polygon을 켜지 않는 별도 진단 시작 명령이다. PA3 High, PB12 open,
PA8 Low를 유지하고 DAC 초기화 후 기존 MEMS 시작·종료 순서를 사용한다.
SOS·At Speed·디지타이저 B-trigger 없이 TIM6 supervisor가 내부 4 ms 슬롯을 진행한다.
느린 빌드에서는 내부 100 ms 슬롯이다. `MODE=MEMS_ONLY`, `INTERNAL_PERIOD_US`,
`MEMS_SLOTS`, `MEMS_FRAMES`로 확인하며 물리 입력/수집 카운터는 0으로 유지한다.
내부 주기는 진단용이며 지연된 tick은 몰아서 실행하지 않는다. STOP 완료 후 일반
START로 Gecko 포함 운전을 다시 시작할 수 있다. FCLK와 MEMS 별도 5 V 전원은 유지한다.

D3459-X는 디지털 입력/200 V range 일련번호 표기이며, 디지털형 bias는 설정 가능하다.
매뉴얼 5·7·29쪽과 현재 200 V 환산은 일치한다. ±0.5에서 A/B 60~120 V, 차동 ±60 V,
C/D 90 V를 명령한다. 미러 허용 전압과 Vref 소실 원인의 검증은 별도다.

## 비교 실험 방식 (빠른 모드, 2026-10-14)

- 기존 Mirrorcle + AD5664를 그대로 사용한다.
- 비교 실험의 **Y 명령 범위 -0.5~+0.5**를 양 끝 포함 24개 위치로 나눈다.
  스캔은 +0.5→-0.5 방향이며 24개 위치 사이 이동 간격은 `1 / 23`이다.
  일반 라인은 직접 step 갱신, 마지막 복귀 슬롯은 0.5 ms 램프를 사용한다.
- SOS가 들어오면 바로 Y를 움직이고, 설정한 delay 후 digitizer B-trigger를 내보낸다.
- 별도의 MEMS 정착 시간과 복귀 시간 입력을 시작 조건으로 요구하지 않는다.
  delay를 바꾸며 실제 X 시작점과 Y 이동 직후 데이터의 흔들림을 함께 관찰한다.
- 라인 수집 길이·샘플 수는 Alazar에서 설정한다. MCU는 acquisition_us를 입력받거나
  digitizer 수집 완료를 확인/대기하지 않는다.

Y 변환은 `src/drivers/mcu/mcu_protocol.cpp`의 기존 변환을 그대로 이어받는다.
현재 MEMS 장착 방향을 반영해 A/B를 시스템 Y 스캔 채널로 선택하고 C/D는 중앙 코드
29491로 고정한다(`BOARD_MEMS_Y_USE_AB=1`). 0으로 바꾸면 기존 C/D 스캔, A/B 중앙
설정으로 복귀한다. 선택된 두 채널은 `90 ± 60 × Y`를 200 V full scale에서 16-bit로
변환한다. 양 끝 스캔 채널 코드는 19661/39321이다. 정수 DAC 양자화로 한 step의 코드
차이는 854 또는 855이다. 부팅 시 24개 tuple을 자동 생성하고 길이와 코드 범위를 검사한다.
이는 기존 명령 범위의 균등 분할이며 새로운 광학 각도 보정은 아니다. 기존 각도
metadata -9~+9°를 실제 mirror의 물리적 최대각도 측정값으로 간주하지 않는다.

실험 프로파일은 `profile_ready = true`, delay **500 us**, pulse **10 us**다.
부팅은 IDLE이며 START 명령 전까지 motor/MEMS EN/B-trigger를 비활성으로 둔다.
FCLK 두 채널은 초기화 후부터 계속 출력한다.
초기 delay와 pulse는 실험 시작값이다. 필요하면 profile_ready를 false로 두어 START만
막을 수 있고 DELAY와 REF_ON 진단은 계속 가능하다.

## 배선에서 확인할 값

1. 실제 Gecko 케이블 pin 방향/색상, WeAct 보드 revision과 header 연결.
2. SOS kit의 제품 번호·출력 전압·유효 edge·pulse width. PLS mini-SOS 공개 자료는
   5 V 전원, TTL 출력, falling edge를 설명한다. 현재 SOS 기본값도 falling edge지만
   실제 키트와 대조해야 한다. MCU에는 3.3 V로 변환된 신호를 넣는다.
   [PLS mini-SOS 자료](https://precisionlaserscanning.com/wp-content/uploads/2019/07/miniSOS-KIT-BROCHURE-13jJUL19.pdf).
3. Digitizer B-trigger 입력 전압·임피던스·유효 edge·최소 pulse width.
   초기 출력은 active High / 10 us이며 실제 입력 요구사항에 맞추어 확인한다.

## 10 fps와 프레임 복귀

Gecko 기준 입력 1500 Hz와 SOS 250 Hz는 서로 다르다. 한 면당 SOS가 한 번일 때
`f_SOS = RPM × facets / 60`이다. 250 Hz에서는 SOS 간격이 명목상 4 ms다.

```text
24 Y line SOS + 1 blank SOS = 25 SOS / frame
250 Hz / 25 = 10 fps
```

24라인의 trigger를 내보내고 다음 SOS에서 첫 Y 위치로 복귀시킨다. 이 blank SOS에서는
B-trigger를 내보내지 않는다. 그 뒤 다음 프레임을 시작한다. blank 시간은 명목상
4 ms이며 복귀 후 첫 라인의 데이터도 실험에서 확인한다. 별도 flyback 정착 시간
설정/검사는 하지 않는다. 25라인 + 동일한 blank 1개는 `250 / 26 ≈ 9.615 fps`다.
25라인에서 10 fps를 유지하는 복귀 방식은 이번 버전에 넣지 않았다.

SOS와 SOS 사이에는 Y DAC 명령을 유지한다. 별도 Frame-start 출력은 없다.
Alazar/PC에서 24 records/frame을 사용하고 blank SOS에는 record가 없도록 맞춘다.
STATUS의 line/frame counter는 생성한 trigger 기준이며 digitizer 수집 완료 counter가 아니다.
실측 SOS 주기와 frame counter로 실제 fps를 확인한다.

## 한 라인과 GPIO delay

```text
이전 pulse 완료 + SOS 차단 → 다음 SOS의 TIM2 출력/compare/period 준비
SOS 유효 edge       0 us
  ├─ TIM2 hardware counter 시작 (1 us nominal tick)
  ├─ SOS IRQ → Y DAC A/B/C/D 전송 및 동시 갱신
  ├─ D us: TIM2 CH2 → digitizer B-trigger High
  ├─ D + W us: B-trigger Low
  └─ digitizer가 자체 설정한 record 길이로 수집
다음 SOS             약 4000 us 이후, 다음 Y로 이동
```

MCU가 검사하는 조건은 다음과 같다.

```text
D >= 1 us
D + W + control_guard < minimum_T_SOS
DAC_write_budget + control_guard < minimum_T_SOS
```

초기 DAC budget은 50 us, control guard는 50 us, pulse는 10 us, minimum SOS
period는 3800 us다. 따라서 허용 delay는 **1~3739 us**, 조정 단위는 **1 us**다.
B-trigger는 DAC와 독립적으로 하드웨어에서 발생하므로 작은 D에서는 DAC 갱신/MEMS
이동 완료 전에 수집을 시작할 수 있다. 사용자가 실험으로 delay를 조정한다. MEMS 기계적 정착은
독립적으로 검사하지 않는다. 실제 tuple 쓰기가 budget을 넘으면 오류로 정지한다.

D는 SOS 기준 MCU timer count 설정이다. GPIO delay를 조금씩 조정하며 실제 X 시작점과
Y 이동 직후 데이터를 함께 관찰한다. Timer 입력 동기화·buffer·케이블의 고정 latency도
실험 보정에 포함한다. Alazar에서는 다음 SOS의 Y 이동 전에 수집이 끝나도록 record
길이를 설정한다. 명목상 사용할 수 있는 시간은 약 `4000 us - D`이며 실제 여유를 둔다.

## 실행 중 지연 조정

| 명령 | 동작 |
|---|---|
| `DELAY 500` | 절대 delay 500 us 요청 |
| `DELAY +10` | 마지막 요청값에서 10 us 증가 |
| `DELAY -1` | 마지막 요청값에서 1 us 감소 |
| `STATUS` | DELAY_US 적용값 / REQUESTED_DELAY_US 다음 요청값 조회 |

USART1 PA9(TX)/PA10(RX)에 연결한 3.3 V USB-UART 어댑터에서 각 명령 뒤 LF를 보낸다. IDLE에서는 즉시 설정을 저장한다.
MCU와 Python 모두 실제 UART 115200 / 8-N-1, flow control 없음으로 설정한다. 명령 하나의 ACK/ERR(STATUS는 상태 응답)를 받은 뒤 다음
명령을 보내는 방식이다. 여러 명령을 한 번에 붙여 넣거나 연속 burst로 전송하지 않는다.
스캔 중에는 진행 중이거나 다음 SOS를 기다리며 이미 준비된 pulse의 지연/폭을 유지하고,
다음 안전한 준비 구간에서 요청을 적용한다. 시점에 따라 다음/그다음 SOS부터 적용된다.
여러 delta 명령은 아직 적용 전인 마지막 요청값에 누적한다. 범위 오류, 숫자 overflow/
underflow, 잘못된 문자는 거부하고 기존 설정을 유지한다. 설정 중에는 hardware-ready
flag를 자동으로 켜지 않는다. FAULT에서는 CLEAR 후 조정한다.

SOS 입력을 차단하고 TIM2가 멈춘 상태에서만 CCR2/ARR/CNT/UG를 준비한다. SOS 후에는
counter와 timing을 바꾸지 않아 SOS 기준을 유지한다. 1 us pulse가 IRQ 전/쓰기 중 끝나도
SOS 처리 후 UIF로 라인 완료를 센다. 오류 이전에 짧은 pulse가 이미 나갔을 수 있으므로
오류 프레임은 버린다. 전원 reset
시 초기 500 us로 돌아간다. 실험값은 영구 저장하지 않는다.

## FCLK와 차동 명령

FCLK는 legacy H750의 18.4615 kHz를 유지한다. G474 TIM3는 144 MHz,
PSC 0 / ARR 7799 / CH1·CH2 pulse 3900으로 50% duty를 출력한다.
사용자 요청에 따라 `board_init()` 완료 시 한 번 시작하며 MEMS EN과 독립적으로
IDLE/START/STOP/FAULT 및 fatal 출력 차단에서도 유지한다. 재START로 카운터를 재설정하지 않는다.
전원 소실, 하드웨어 reset 또는 clock failure에서는 연속성과 주파수를 보장할 수 없다.
드라이버 매뉴얼의 `FCLK = cutoff × 60`을 적용하면 약 307.69 Hz다.
필터와 기계 응답을 포함한 실제 500 us 정착 보장은 별도 실측이 필요하다.

기존 UART 변환기 `legacy/Waveform converter/uart_test_v1.py` 및 현재 Basic의
`mirrorCode`는 `90 ± 60 × command`를 0~200 V 기준 DAC 코드로 변환한다.
기존 X=A/B, Y=C/D이며 G474는 회전 장착에 따라 시스템 Y를 A/B에 배치했다.
C/D는 29491에 고정하고 A/B의 평균 bias는 양자화 오차를 제외하면 90 V다.
현재 −0.5~+0.5의 차동 명령은 약 −60~+60 V에 해당한다. 이는 명령값 환산이며
실제 드라이버 출력 전압을 MCU가 확인하는 것은 아니다.

## 상태와 오류

`IDLE → WAIT_POWER → WAIT_SPEED → WAIT_MEMS → WAIT_SYNC → RUNNING`, STOP은 `STOPPING → IDLE`, 오류는 `FAULT`다.

- START: Y profile과 MCU timing을 검사한 뒤 ENABLE을 해제한 채 전원 릴레이를 ON한다.
- WAIT_POWER: 초기 500 ms 후 DAC 초기화/기준 clock/Gecko Enable을 출력한다.
  실제 전압 감지는 없으며 500 ms는 매뉴얼 지정값이 아닌 실험 시작값이다.
- WAIT_SPEED: ENABLE 이후 At Speed가 연속 100 ms 유효해야 한다. 여기서부터 timeout 15 s다.
- WAIT_MEMS: 네 채널 bias 기록 → MEMS EN High (FCLK는 이미 출력 중) → bias 20 ms 유지 → 첫 Y로
  1 ms/200단계 이동 → 20 ms 유지. SOS/B-trigger는 아직 차단한다.
- WAIT_SYNC: 첫 위치 이동이 끝난 뒤 SOS를 허용하고 정상 SOS period 3개를 확인한다.
  Qualification SOS에는 B-trigger를 내보내지 않는다.
- RUNNING: 측정 SOS마다 목표 Y tuple을 1회 직접 갱신(step)하고 독립 지연 trigger를 발생시킨다.
  25번째 blank SOS에서는 TIM7 50 us/10단계(명목 500 us)로 첫 Y에 복귀한다.
  STATUS의 LINE_RAMP_US=0 / FLYBACK_RAMP_US=500으로 모드를 구분한다.
- WAIT_MEMS/WAIT_SYNC/RUNNING의 At Speed High는 연속 20 ms 뒤 SPEED_LOST로 판정한다.
  그 전에 Low로 회복하면 타이머를 취소하며 짧은 High 구간을 누적하지 않는다.
  정상 SOS가 이어지는 동안 Y/B-trigger는 계속 진행하고, SOS 누락/주기/마감 오류는
  독립적으로 검사한다. `BOARD_GECKO_SPEED_LOSS_HOLD_US`로 조정하며 0은 즉시 정지다.
- At Speed/SOS/capture/trigger/라인 이동 deadline 오류: B-trigger/SOS/라인 이동 차단,
  Gecko Disable/PWM OFF → 마지막 성공 DAC 명령부터 중앙 bias로 1 ms/200단계 복귀
  → 중앙 20 ms 유지 → MEMS EN Low/FCLK 유지 → 기존 Disable 100 ms도 만족하면 전원 OFF
  → 100 ms 대기 후 FAULT 유지. 최초 오류를 보존하고 완료 전 CLEAR를 거부한다.
- DAC 실패/쓰기 시간 초과와 fatal/clock loss/reset: 추가 DAC 램프를 시도하지 않고 EN을
  즉시 해제한다. fatal/reset 중에는 정상 복귀를 보장하지 않는다.
- STOP: 중앙 복귀/EN 해제와 전원 차단을 완료한 뒤 IDLE 및 ACK한다(정상 스캔 약 320 ms 이상).
  STOPPING 중 재시작/DELAY를 거부하고, 반복 STOP은 복귀/대기를 연장하지 않는다.
  기존 FAULT는 종료 완료 후 CLEAR로 해제한다. MEMS Enable 전에는 전원 종료만 수행한다.
- REF_ON/REF_OFF: IDLE에서 릴레이 OFF/Enable 해제를 유지한 채 기준 clock만 출력/중단한다.

릴레이 배선과 초기 동작 확인은 [프로젝트 README](../README.md#gecko-전원-릴레이와-enable-2026-10-14)를 따른다.
PA3는 내부/외부 3.3 V pull-up과 부팅 High(OFF), PB12는 open-drain/open으로 시작한다.
사용자 실측은 IN Low에서 ON, 3.3 V 및 open에서 OFF다. 이전 PA3–GND pull-down은 제거한다.
PA3는 5 V tolerant 핀이 아니므로 open 상태의 모듈 IN 전압이 5 V이면 적절한 버퍼를 사용한다.
`POWER_CMD`와 `SHUTDOWN_PENDING`는 상태 명령/대기 flag이며 실제 전압/접점 확인 값은 아니다.
매뉴얼은 open Disable을 허용한다. 수동 ENABLE의 3.3 V/GND 연결은 제거하고 PB12로 연결한다.
Fatal 오류 처리에도 ENABLE 해제 후 대기를 넣으며, MCU reset/전원 소실 중 시퀀스는 외부 회로에 의존한다.

GPIO, TIM2, TIM6, TIM7 interrupt는 같은 preemption priority로 직렬 처리한다. 주 루프의
상태 변경도 짧은 critical section으로 보호한다. TIM6가 1 ms마다 speed/SOS timeout을
감시한다. USART1 interrupt는 priority 5로 스캔 interrupt보다 낮다. UART 수신은 큐에
복사하고, 명령 파싱과 비동기 송신은 주 루프에서 수행한다. UART 큐 보호는 USART1 IRQ만
막으며 스캔 interrupt를 막지 않는다. timeout 반응에는 감시 주기와 현재 ISR 지연이
더해진다. SPI polling은 SysTick에 의존하지 않는다. SOS period 통계는 TIM5 IRQ 시점
측정이므로 작은 IRQ 지터를 포함한다.
B-trigger 양 edge는 ISR toggle이 아니라 SOS가 시작한 TIM2 PWM2/one-pulse가 만든다.
SOS optical path는 Y 위치가 바뀌어도 동일한 X 시작 edge를 검출하도록 배치한다.

## 핀 배치 초안 (보드 외부 배선 확정 전)

| 신호 | MCU 핀 | 주변장치 |
|---|---|---|
| Gecko frequency/PWM | PA8 | TIM1_CH1 AF6, 1.5 kHz, 초기 duty 50% |
| Gecko Run/Stop | PB12 | open-drain GPIO, **active Low**, Gecko pin 4 |
| Gecko 24 V 전원 릴레이 | PA3 | push-pull GPIO, **Low = ON**, 초기 High, 외부 10 kΩ/3.3 V pull-up |
| At Speed | PB7 | GPIO EXTI7, 양 edge, **active Low**, Gecko pin 3 |
| SOS | PA0 | TIM2_CH1 AF1, 초기 falling edge (확인 필요) |
| digitizer B-trigger | PA1 | TIM2_CH2 AF1, active High, 별도 출력 buffer 권장 |
| MEMS SPI SCK / MOSI | PA5 / PA7 | SPI1 AF5, 9 MHz, mode 0(CPOL=0, CPHA=0), 24클록 word를 단일 3-byte DMA 버퍼로 전송, NSSP disable |
| SPI1 TX DMA | 핀 없음 | DMA1_Channel1, DMAMUX request 11, byte/byte, very high priority, normal mode, IRQ 없이 완료/오류 polling |
| MEMS DAC SYNC/CS | PA4 | GPIO, active Low |
| MEMS output enable | PB13 | GPIO, 초기 active High (기존 보드와 확인) |
| 기존 MEMS drive PWM × 2 | PC6 / PB5 | TIM3_CH1/CH2 AF2, 18.4615 kHz, duty 50%, 초기화 후 계속 출력 |
| 제어 UART | PA9 / PA10 | USART1 TX / RX AF7, 115200 8-N-1, 어댑터와 TX/RX 교차 연결 |
| 디버깅 | PA13 / PA14 | SWDIO / SWCLK 유지 |
| 시간 감시 | 핀 없음 | TIM5, free-running 1 MHz |
| 정기 감시/시작·종료 이동 | 핀 없음 | TIM6, 1 kHz interrupt |
| 프레임 복귀 램프 | 핀 없음 | TIM7, 50 us interrupt, 10단계/500 us, 이동 중에만 실행; 일반 라인은 direct step |
| 보드 QSPI flash 비선택 | PB11 | GPIO High 유지, on-board flash CS |

핀의 AF는 ST 데이터시트 기준이며 실제 WeAct 보드 revision의 header 연결은 배선 전에
회로도/보드 실물로 대조한다. PB0/PB1은 on-board flash, PB4/PB6은 USB-C jumper와
연결될 수 있어 제어/drive 출력으로 쓰지 않는다. PA7은 flash WP에도 연결되므로
PB11 CS를 먼저 High로 유지한다. PC6의 기존 LED 회로도 보드 실물과 대조한다.
PA9/PA10은 UART 전용, PA3는 릴레이, PA2와 PA11/PA12는 펌웨어에서 미사용이다. USART2는 사용하지 않는다. 입력은 3.3 V로 변환된
신호를 전제로 한다. At Speed가 open collector이면 적절한 외부 pull-up을 둔다.
GPIO의 3.3 V 출력을 50 Ω로 종단된 digitizer에 바로 연결해 정격 TTL 출력으로
간주하지 않는다. 입력 임피던스와 level을 맞추는 line driver를 선택한다.

기본 clock은 **HSE 8 MHz → PLL 144 MHz**, APB1/APB2 divider 1이다. TIM1은
PSC=1, ARR=47999, CCR1=24000으로 1.5 kHz / 50%다. TIM2와 TIM5는 PSC=143으로
1 us tick을 만든다. TIM2 CH1의 SOS가 one-pulse counter를 시작하고 CH2의 PWM2가
D~D+W 구간을 만든다. 입력 동기화의 고정 latency와 buffer/cable 지연은 광학 보정에
포함한다. 실제 정확도는 HSE crystal 오차에 따른다. HSE 실패/소실은 출력 해제 후
정지하며 HSI fallback으로 스캔하지 않는다. 독립 watchdog은 정상 주 루프가 멈추면
nominal 250 ms 뒤 reset하고 부팅 시 IDLE로 돌아간다. reset/부팅 중에는 외부
pull 저항으로 Gecko Disable, MEMS Disable, B-trigger Low를 유지한다.

## MEMS 이동 시간과 수집

FCLK는 부팅 후 계속 출력한다. 네 채널 bias를 유지한 채 EN을 켠 뒤 첫 Y 위치로 이동한다.
종료 때에는 EN과 FCLK를 유지하며 중앙 bias로 돌아온 뒤 EN만 끈다.
MEMS 5 V 전원 개폐와 위치 피드백은 없다.
램프는 끝의 기울기가 줄어드는 smoothstep이며 기존 DAC 범위를 넘지 않는다.
일반 Y라인은 `write_y(..., false)`에서 목표 tuple을 한 번에 전송한다.
blank flyback은 `write_y(..., true)`로 TIM7 50 us/10단계/명목 500 us 이동을 예약한다.
각 SPI 갱신은 50 us budget을 검사하며, 이를 넘는 direct step도 DAC_FAILURE로 중단한다.
750 us를 넘는 활성 램프는 MEMS_MOVE_DEADLINE으로 중단한다. STOP은 TIM7을 취소하고
마지막 성공 DAC 명령값부터 중앙으로 이동한다. 긴 시작/종료 램프는 tick 누락 시 한 단계만
진행하여 큰 점프를 방지한다. 늦어지면 시간이 늘어난다.

20 ms bias 유지/200 ms 이동/20 ms 정착 및 500 us 복귀 램프는 초기 실험값이다.
명목 램프 끝에는 IRQ/SPI 지연이 추가되며 실제 기계 정착은 측정해야 한다. B-trigger는
1~3739 us 범위를 유지하고 이동과 독립이므로 작은 delay에서는 direct DAC 쓰기나
실제 미러 정착 전에 수집을 시작할 수 있다. blank flyback에는 B-trigger를 내보내지 않는다.
delay 이후 record가 다음 4 ms SOS 전에 끝나도록 Alazar 수집 길이를 설정한다.
STATUS의 MEMS_EN/MEMS_PHASE/LINE_RAMP_US/FLYBACK_RAMP_US는 명령/단계 정보이며 위치 측정값은 아니다.

## CubeMX / CubeIDE 구조

USART1 clock은 PCLK2 144 MHz, 115200 baud, oversampling 16, BRR=1250이다.
WeAct USB-C는 native USB이므로 이번 펌웨어에서는 CDC COM을 제공하지 않는다.
PC 연결에는 3.3 V TTL USB-UART 어댑터와 PA9/PA10/GND 배선이 필요하다.
UART에는 어댑터 연결/분리 알림이 없으며 분리 자체는 STOP 명령이 아니다.
정상 종료는 STOP ACK로 확인한다. RX overflow/FE/NE/ORE는 부분 명령을 LF까지
폐기하고 수신을 재준비한다. 진행 중인 TX는 유지한다.

`FMCW_G474_GeckoMEMS.ioc`가 CEU6의 핀, HSE/PLL, 타이머, SPI, USART1, watchdog 초기화
설정이다. CubeMX에서 Generate Code 후 CubeIDE의 Existing Projects로 가져와 빌드한다.
세부 값과 가져오기 순서는 프로젝트 README에 정리했다.

`main.c` / `stm32g4xx_it.c`의 연결은 `USER CODE` 영역 안에 두고,
`app.c`, `board_g474.c`, `board_profile.c`, `scan_controller.c`, `scan_commands.c`,
`uart_console.c`, `console_queue.c`는
별도 사용자 파일로 관리한다. 초기화는 생성된 `MX_*`를 사용한다.
TIM2의 compare preload만 런타임 delay 변경을 위해 해제한다. 그래야 SOS가 시작한
현재 counter를 유지하면서 새 CCR2 값이 즉시 적용된다.

`tim.c`의 `USER CODE TIM2_Init 2`는 CH1을 `HAL_TIM_IC_ConfigChannel()`로 TI1 직접
입력 캡처로 설정한다. CubeMX의 G4 trigger-only 모드에 필요한 보완이다. 트리거의
극성/필터 설정만으로 CC1S는 입력이 되지 않으며, CH1을 출력 상태로 켜면 PA0가
High를 구동할 수 있다. `board_init()`는 CC1S=01, CH2 출력, 필터/분주, PA0 AF1을
확인한 뒤 채널을 켠다. 초기 안전 설정과 fatal 오류 경로는 PA0를 GPIO 입력으로 둔다.

## 실험 순서

1. 배선을 확인하고 STATUS, REF_ON/REF_OFF로 기준 1.5 kHz / 50%를 확인한다.
2. Alazar에서 trigger 입력과 24 records/frame, 라인 record 길이를 설정한다.
3. START 후 At Speed와 SOS 정상 period를 확인한다.
4. DELAY 절대값과 +/- 명령으로 GPIO delay를 조정하며 X 시작점과 Y 이동 직후 데이터를 본다.
5. 프레임 복귀 후 첫 라인도 확인하고 필요한 만큼 delay를 조정한다.
6. STOP, At Speed 소실, SOS 단절 동작과 실제 10 fps 수집을 확인한다.

기존 Basic PC 앱의 CLR/DATA/LOAD_DONE 스트리밍과 새 펌웨어는 아직 통합하지 않는다.
현재 UART 명령은 별도 실험 프로토콜이고 Y 테이블은 승인된 기존 활성 범위에서 자동 생성한다.
Basic 앱의 acquisition/UI 설정과 기존 H750 펌웨어는 이 작업에서 변경하지 않는다.
