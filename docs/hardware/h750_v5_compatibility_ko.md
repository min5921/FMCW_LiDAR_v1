# H750 v5 연결 안내 — Windows / Jetson

## 기준과 지원 범위

2026-10-26에 제공한 `H750_F411_Firmware_v5.zip`의 H750 통합 펌웨어와 Python 검증 도구를 기준으로 공통 C++ MCU 드라이버를 맞췄다. ZIP 이름에 F411이 있지만 이번 통합 펌웨어의 대상 보드는 **H750**이다.

Basic의 스캐너 개발과 검증은 **H750 V5**를 기준으로 한다. Legacy 장비도 기존 방식으로 연결할 수 있다. F411 V3와 G474 V13은 `Polygon`만, 구형 H750(`FMCW_LiDAR_MCU`)은 `MEMS Mirror`만 지원한다. F411과 G474의 `MEMS_START`는 보드 단독 진단 명령이다. Basic의 `MEMS Mirror` 모드에서는 X/Y/M 파형을 업로드해 재생한다.

저장소에는 [H750 v5 프로젝트](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/README.md)와 [배선표](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/WIRING_KO.md)를 함께 둔다. 펌웨어와 Python 시험 도구는 이 프로젝트의 `Core/`와 `tools/`에서 확인할 수 있다. 원본 ZIP 없이 빌드할 수 있다.

원본 ZIP의 SHA-256

```text
5734ab62ae8c1a49e194bb70873db2e3789cf34d2b0a357d1f130a0c74c9a3e1
```

비교한 ZIP 내부 파일은 `H750_F411_Firmware/H750_GeckoMEMS/Core/Src/firmware_app.c`, `frame_player.c`, `uart_cmd.c`와 `H750_F411_Firmware/tools/h750_control.py`, `h750_gecko_uart.py`, `h750_gecko_test.py`다. 이 변경은 PC/Jetson 호스트의 통신 동작을 맞춘 것이며, 보드에 펌웨어를 기록하거나 펌웨어의 광학 타이밍을 변경하지 않는다. 해당 ZIP 원본은 별도로 보관한다.

## Scanner 선택과 배선

| 소프트웨어의 Scanner | H750 v5 모드 | 파형 준비 |
|---|---|---|
| Bypass | MCU에 명령을 보내지 않음 | 외부 제어 조건 사용 |
| MEMS Mirror | `MODE WAVEFORM` | X/Y/M 파일 또는 생성 파형 업로드 필요 |
| Polygon | `MODE GECKO` | 내장 24라인 + 복귀 1슬롯 사용, 업로드 없음 |

H750 v5는 부팅 시 WAVEFORM으로 대기한다. 두 모드 모두 **PA9**가 digitizer AUX의 B-trigger/marker 출력이며 **PB7은 사용하지 않는다**. 기존 F411/G474의 B-trigger PA1 배선과 혼동하지 않는다. H750 UART4는 **PA0=TX, PA1=RX**, 115200 baud, 8-N-1이다. USB-UART RX를 PA0에, TX를 PA1에 연결하고 GND를 공유한다. 외부 레이저 A-scan 트리거는 기존 digitizer EXT 연결을 유지한다. 전체 전원·SOS·DAC 배선은 제공 ZIP의 `WIRING_KO.md`를 따른다.

Windows에서는 해당 COM 포트, Jetson에서는 실제 배선에 맞는 포트를 선택한다. AGX Orin의 기존 40핀 UART 연결은 `/dev/ttyTHS0`이며, 핀 8(TX)을 H750 PA1(RX)에, 핀 10(RX)을 PA0(TX)에 연결한다. USB-UART를 쓰면 해당 `/dev/ttyUSB*` 또는 `/dev/ttyACM*`를 선택한다. MCU ACK 확인을 활성화한다. 모드를 바꾸려면 수집을 정지하고 Scanner를 변경한 뒤 Apply Setup / Connect를 진행한다. 같은 UART 포트를 Python 도구와 동시에 열지 않는다.

## 연결·시작·정지 흐름

Polygon의 통합 H750 연결은 Python 검증 도구와 같은 순서다.

```text
STATUS → STOP → MODE GECKO → STATUS
```

MEMS Mirror 연결은 다음 순서다.

```text
STOP → MODE WAVEFORM → STATUS
```

연결이나 모드 선택만으로 START하지 않는다. Polygon 연결 시 현재 DELAY/YAMP를 읽어서 표시하며 임의로 덮어쓰지 않는다. 원래 F411/G474처럼 `APP_MODE`가 없는 Polygon 펌웨어는 기존 STATUS 조회 방식으로 연결한다. 구형 H750가 MODE에 정확히 `ERR:UNKNOWN_CMD:MODE WAVEFORM` 또는 `ERR:UNKNOWN_COMMAND`를 응답하면 기존 파형 방식으로 연결한다. timeout·잘못된 ACK·그 밖의 오류는 구형 펌웨어로 간주하지 않는다.

파형 업로드는 STOP → CLR → DATA → LOAD_DONE 순서로 진행한다. 제공 Python 도구와 같이 8포인트마다 3 ms 간격을 두고, `ACK:LOAD_DONE,count`와 v5 STATUS의 `WAVE_POINTS`를 확인한다. 파형 재생은 100 kS/s이며 최대 15,000포인트다. 이 전송 간격은 파형 출력 속도를 바꾸지 않는다.

수집기를 먼저 arm한 뒤 MCU START를 한 번 보낸다. START/모드 변경을 timeout 때문에 자동 재전송하지 않는다. v5의 두 모드 모두 `ACK:STOP,count`를 사용하며, Polygon은 이어서 `SHUTDOWN_PENDING=0`, `POWER_CMD=0`과 정지 상태를 확인한다. 정상 정지 후 검증된 파형이 남아 있으면 다시 업로드하지 않고 시작할 수 있다.

Polygon의 **trigger delay 1~3739 µs**는 SOS와 B-trigger의 위상 차이다. **3300 µs와 798 records/buffer를 함께 설정할 수 있으며**, 지연 때문에 records 수를 자동으로 줄이지 않는다. 변경은 Send Delay로 명시적으로 보낸다. MEMS Y 범위는 기존 Send Y Range로 조정한다. 실제 스캔각의 도 단위 보정과 정규화 DAC 범위는 별개다.

## 오류와 재연결

v5의 긴 STATUS는 EDFA의 짧은 응답 처리와 분리한 MCU 공통 수신부로 읽는다. 최대 1024 bytes의 ASCII 행과 명령 전체 마감 시간을 제한하며, APP_MODE·MODE·WAVE_POINTS를 함께 확인한다.

연결된 스캐너는 0.5초 주기로 상태를 조회한다. `ERR:PLAYBACK_OVERRUN`, `ERR:PLAYBACK_SPI`, BOOT 재부팅 통지, 파형 개수 불일치 또는 예기치 않은 모드 변경을 받으면 계측을 중단하고 검증된 파형 상태를 무효화한다. 재부팅/오류 뒤에는 필요에 따라 다시 연결하고 파형을 업로드한다. STOP 전에 이미 대기 중이던 재생 오류가 있어도 STOP 자체는 전송·확인한다. 통신이 끊겨 ACK를 받지 못한 경우 정지 성공으로 표시하지 않는다.

포인트 개수 확인은 프로토콜에서 제공하는 검증이다. 다른 프로그램이 같은 개수의 다른 파형을 덮어쓴 사실까지 식별할 수는 없으므로, 파형을 외부에서 바꿨다면 이 앱에서 다시 업로드한다.

## 검증 범위

`fmcw_mcu_firmware_v5_tests`는 가짜 UART로 v5/구형 연결, 긴 STATUS, 모드 확인, 업로드 개수, 재시작, 오류·재부팅, START 재전송 금지를 검사한다. `fmcw_runtime_tests`는 파형 오류가 실제 앱 실행 흐름의 수집 정지로 이어지는지 검사한다. 하드웨어 출력 파형·SOS 정렬·실제 DMA와 Jetson ARM64 네이티브 실행은 대상 장비에서 별도 확인해야 한다.

Windows 실행본은 프로젝트 루트 `RUN.cmd`, Jetson 소스는 `build/package/Jetson-Basic/FMCW_LiDAR_Basic_Jetson_Source.zip`을 사용한다. Jetson 설치·빌드는 [Jetson 배포 안내](../../deploy/jetson/README_KO.md)를 따른다.
