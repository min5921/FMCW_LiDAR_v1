# F411 Vref 정지 원인 비교: QUIET / REPEAT

두 펌웨어 모두 MEMS 네 채널에 **bias 90 V를 명령해 중앙에 고정**한다.
미러 움직임을 보는 시험이 아니라, **SPI 기록을 멈춰도 Vref가 떨어지는지** 비교하는 시험이다.
앞서 확인한 **정지 시 Vref 1.25 V → 0 V** 현상을 기준으로 원인을 분리한다.

| 비교 펌웨어 | `MEMS_PHASE=SCANNING` 이후 SPI | 두 버전의 공통 조건 |
|---|---|---|
| QUIET | STOP/다음 시작 전까지 기록 없음 | A/B/C/D 모두 bias, MEMS EN 유지, FCLK 계속 동작 |
| REPEAT | 정상 펌웨어처럼 다음 A/B/C/D 저장·SOS 업데이트·복귀 기록 반복 | 위와 동일 |

초기 DAC reset/reference/channel/LDAC 설정과 bias 기록, EN 및 시작 대기 순서는 유지한다.
시작 과정의 200 ms 이동 명령도 모두 같은 bias이므로 실제 위치 변화는 의도하지 않는다.
QUIET의 **시작 SPI와 STOP SPI는 정상**이며, 정지 상태라는 뜻의 QUIET가 아니다.
두 버전 모두 자동으로 Vref를 다시 켜거나 DAC를 재초기화하는 복구 기능은 없다.

## 생성과 빌드

F411 프로젝트 폴더에서 실행한다. `prepare.py`에는 존재하지 않는 새 출력 폴더를 지정한다.

```powershell
python .\diagnostics\vref_compare\prepare.py --output .\build\vref-compare-new
python .\diagnostics\vref_compare\build.py --prepared .\build\vref-compare-new --toolchain-bin "<Arm GCC bin 경로>"
```

생성된 `QUIET`, `REPEAT` 소스와 `SOURCE_PATCH.diff`, `manifest.json`으로 변경 내용을 확인할 수 있다.
기본 펌웨어 출력은 다음 두 파일이며 같은 폴더에 BIN/HEX도 생성된다.

```text
build/vref-compare-new/firmware/FMCW_F411_VREF_QUIET_MODE0.elf
build/vref-compare-new/firmware/FMCW_F411_VREF_REPEAT_MODE0.elf
```

각 부팅 태그는 `BOOT:FMCW_F411_VREF_QUIET_MODE0`, `BOOT:FMCW_F411_VREF_REPEAT_MODE0`다.
생성·빌드 도구는 MCU에 기록하거나 시험을 자동 시작하지 않는다.

2026년 10월 26일에 두 펌웨어의 ARM 빌드, ARM 레지스터 모델, UART/app 호스트 Debug·Release 검증을 통과했다.
실제 보드에 기록하거나 전압을 측정하지는 않았다.

## 시험 순서

1. Basic 프로그램과 기존 시리얼 터미널을 종료해 COM 포트를 비운다.
2. QUIET 펌웨어를 기록하고 기존 [Python GUI](../../tools/run_test_gui.cmd)를 실행한다.
   포트를 연결한 뒤 `STATUS` 로그의 **`VREF_TEST=QUIET`**를 확인한다.
3. 우선 **`START`**로 기존과 같은 Gecko + SOS 조건에서 시험한다.
   At Speed 확인과 MEMS 시작 대기 후 `STATE=RUNNING`, `MEMS_PHASE=SCANNING`인지 확인한다.
   두 펌웨어 모두 Y 이동은 없고, Gecko X 스캔은 계속되는 것이 의도한 동작이다.
4. 평소 고장이 나던 시간 이상 같은 상태로 유지한다. Vref 측정 지점과 GND는 이전에
   정상 1.25 V를 확인한 곳을 그대로 사용한다. Vref와 실제 A/B 출력 상태,
   고장 발생까지 걸린 시간, 당시 `STATUS` 한 줄을 기록한다.
5. `STOP`을 보내 종료 시퀀스 완료를 기다리고 연결을 해제한다.
6. REPEAT 펌웨어를 기록한 뒤 **`VREF_TEST=REPEAT`**를 확인하고 같은 순서를 반복한다.
   전원·케이블·Gecko 사용 여부·STATUS 자동 조회 간격·관찰 시간을 동일하게 맞춘다.

GUI의 **상태 자동 조회(0.5초)**는 켜거나 끄는 조건을 두 시험에 동일하게 적용한다.
범위는 0으로 고정되어 `YAMP 0`만 허용하고, 0이 아닌 값은 `ERR:BAD_CONFIG`로 거절한다.
`Y_AMP_MAX_PM=1000`은 기존 Python 파서와의 호환성을 위해 유지한 필드이며,
이 진단 펌웨어에서 범위를 올릴 수 있다는 뜻은 아니다.
GUI에 진단 이름을 위한 별도 칸이 없어도 송수신 로그의 `RX STATUS`에서 확인할 수 있다.

Gecko 영향을 따로 구분하려면 두 버전 모두 `START` 대신 **`MEMS_START`**로 한 번 더 비교한다.
이 모드는 Gecko 전원/기준 출력과 B-trigger가 꺼지고 내부 tick으로 진행한다.
QUIET는 여전히 스캔 단계에서 SPI가 없고, REPEAT는 같은 bias 값을 계속 기록한다.
QUIET는 `MEMS_START`, REPEAT는 `START`처럼 모드를 섞으면 비교 조건이 달라진다.

## CLI로 보내는 경우

GUI와 동시에 연결하지 않고 F411 프로젝트 폴더에서 실행한다. `COM4`는 실제 포트로 바꾼다.

```powershell
.\tools\run_test_gui.cmd --cli --port COM4
```

프롬프트에 순서대로 입력한다.

```text
STATUS
START
STATUS
```

관찰 후 `STATUS` 응답을 보관하고 `STOP`을 보낸다. `quit`도 STOP 후 연결을 해제한다.
CLI는 STATUS를 자동 반복하지 않으므로 두 버전에서 같은 조회 조건으로 사용한다.

## 결과 해석

| 관찰 결과 | 다음 판단 |
|---|---|
| QUIET도 스캔 단계에서 Vref가 0 V로 떨어짐 | 계속되는 SPI나 Y 위치 변화가 없어도 발생한다. FCLK, 드라이버 내부 전원/기준전압 경로, 신호 간 결합 등은 여전히 남아 있다. |
| QUIET 안정, REPEAT에서만 0 V | SPI 활동·수신 타이밍·에지 결합과 연관될 가능성이 커진다. UART가 원인이라거나 reset 명령을 보냈다는 증거는 아니다. |
| 둘 다 안정, 실제 이동 펌웨어에서만 재현 | 출력 전압 변화·구동 부하·이동 파형 조건을 다음 비교 대상으로 좁힌다. 관찰 시간이 짧아 재현되지 않았을 가능성도 남는다. |
| 미러만 멈추고 Vref는 1.25 V 유지 | 과거의 Vref 0 V 현상과 구분해 DAC/HV 출력 및 MCU 상태를 함께 본다. |

`RUNNING`과 카운터 증가는 MCU 명령 진행 상태이며 실제 DAC 수신이나 미러 위치 피드백은 아니다.
QUIET에서도 SOS/B-trigger·UART 상태 확인은 유지되므로 카운터가 증가할 수 있다.
STOP 때는 기존 종료 순서가 그대로 실행되며, 중앙 고정이므로 눈에 보이는 복귀는 없을 수 있다.

진단 종료 후 실제 Y 스캔을 하려면 **기존 생산용 F411 펌웨어**를 다시 기록한다.
이 비교는 해결 패치가 아니다. 생산용 `Core`, G474/H750 소스와 기존 빌드 산출물은 유지한다.
펌웨어 빌드·모델 검증은 실제 보드에서 기록하거나 Vref를 측정한 결과와 구분한다.
