# Device Protocols

Phase 3의 장비 adapter는 `IDigitizer`, `IEdfaController`, `IMcuController` 뒤에 구현한다. UI와 processing 코드는 vendor API, COM port, Linux tty를 직접 다루지 않는다.

## Alazar 초기화와 DMA 정지

ATS-SDK는 `ATSApi.dll`이 로드될 때 보드를 초기화·리셋한다. 따라서 보드 검색만 하는 별도 프로그램도 기존 계측을 방해할 수 있다. SDK 초기화 시험 전에는 FMCW LiDAR, LabVIEW, AlazarDSO 등 보드를 사용하는 프로그램을 모두 종료한다. KOPTI 로딩창의 별도 thread는 초기화 순서를 관리하지만, 드라이버 초기화 중 Windows 전체에서 발생하는 지연까지 막지는 못한다. [SDK 25.1 설명서](https://www.alazartech.com/en/download/product/15662/291/ats-sdk-user-guide-pdf/25-1-0/)의 3.2절 보드 리셋 규약을 따른다.

`AlazarDigitizer`의 STOP은 신규 수신·재게시를 차단하고, 진행 중인 SDK 수신 대기가 반환된 다음 `AlazarAbortAsyncRead`를 호출한다. 각 SDK 대기는 최대 50 ms로 나누되 호출자가 지정한 전체 timeout은 유지한다. 제조사 공통 변경 이력의 7.13.13에는 수신 대기와 Abort의 동시 실행 오류 수정이 기록되어 있다. 이 앱은 이전 드라이버에서도 두 API가 겹치지 않도록 한다. [제조사 Windows 드라이버 변경 이력](https://www.alazartech.com/en/release-notes/ats9146-x8664-driver-for-windows/49/)

처리·저장 소비자가 DMA 버퍼를 모두 보유할 때는 장치 잠금을 놓고 반환을 기다린다. 따라서 STOP이 잠금을 얻어 수신 대기를 깨울 수 있다. 중단 뒤에도 소비자가 참조하는 샘플 메모리는 마지막 소비자가 반환할 때까지 보존한다. 모의 SDK를 사용하는 `fmcw_alazar_shutdown_tests`가 API 순서, 긴 timeout의 취소, 전체 버퍼 임대 상태의 STOP, 재시작과 메모리 수명을 검사하며 실제 보드에는 접근하지 않는다.

2026-10-17 이 PC의 ATS9371 / 드라이버 7.13.12 시험에서는 Qt·FFT 없이 SDK만 로드해도 별도 프로세스의 주기 실행 공백이 약 2초 발생했다. 트리거 없는 ADC 중단은 수십 ms였다. 이 결과만으로 실제 계측 중 STOP의 포인터 멈춤 원인이 확인되거나 해결되었다고 판단하지 않는다. 시스템 전체 지연의 드라이버 내부 원인은 관리자 권한의 커널 추적과 실제 입력 조건의 재시험이 필요하다.

## Scanner 선택: Bypass / Polygon / MEMS Mirror

`Scan / MCU`의 `Scanner`에서 선택한다. 저장 설정은 `mcu.enabled`와 `mcu.scanner_type`으로 기록하며, 종류가 없는 기존 설정은 MEMS Mirror로 읽는다.

| 선택 | 동작 |
|---|---|
| Bypass | MCU 포트를 열지 않는다. 외부 트리거·Simulator·RAW 입력과 설정한 스캔 좌표를 사용한다. |
| MEMS Mirror | H750 v5 `MODE WAVEFORM` 또는 기존 H750 MCU. X/Y/M 파일 또는 생성 파형을 업로드한 후 START한다. |
| Polygon | H750 v5 `MODE GECKO` 또는 Gecko X / MEMS Y G474/F411 UART MCU. MCU 내부의 고정 24라인과 복귀 blank 1슬롯을 사용한다. 파형 업로드가 필요 없다. |

H750 통합 v5의 연결 순서·배선·오류 복구는 [H750 v5 안내](h750_v5_compatibility_ko.md)를 따른다. H750 v5의 Polygon 연결은 `STATUS → STOP → MODE GECKO → STATUS`, 파형 연결은 `STOP → MODE WAVEFORM → STATUS`다. 두 모드의 B-trigger는 **PA9**이며 UART4는 PA0(TX)/PA1(RX)다. 아래 PA1 B-trigger와 STATUS-only 연결 설명은 기존 G474/F411 대상이다.

G474와 F411은 같은 Polygon 프로토콜을 사용한다. UART는 **115200 8-N-1**이며 `STATUS`, `DELAY n`, `START`, `STOP`, `CLEAR` + LF를 보낸다. 연결은 MCU가 IDLE/FAULT일 때 `STATUS` 조회로 상태·24라인·25슬롯·1.5 kHz 기준·지연값을 확인한다. Python 도구처럼 MCU가 보고한 요청·적용 지연을 PC의 현재 설정과 화면에 반영하며, 연결 과정에서 DELAY를 자동 송신하지 않는다. START/DELAY를 자동 재전송하지 않는다. 상태·ACK 불일치나 timeout에서는 연결을 무효화하고 STOP을 한 번 시도하되 정지 확인으로 표시하지 않는다.

선택 시 Y라인은 24, X 방향은 단방향으로 맞추며, **`digitizer.records_per_buffer` 정수값은 그대로 유지**한다. **Polygon trigger delay는 SOS에서 B-trigger까지의 지연이며 1~3739 us**, 기본 500 us다. Digitizer 페이지의 sample 단위 trigger delay와는 별개다. MCU 지연값과 A-scans/B-scan 수는 각각 설정하며, 지연값에서 records 상한을 계산하거나 records 수에서 지연 상한을 만들지 않는다. X/Y 각도는 실제 광학 보정값을 사용한다.

고정된 지연 `D`에서 B-trigger 시각은 해당 SOS 시각에 `D`를 더한 값이다. 같은 지연을 유지하면 B-trigger 간격은 대응하는 SOS 간격을 유지하고, 트리거의 위상만 이동한다. 다음 SOS를 광학 수집 종료점으로 가정해 지연을 ADC의 남은 수집 시간으로 환산하지 않는다. 따라서 PC는 이 추정으로 START나 지연 변경을 차단하지 않는다.

사용자는 기존 LabVIEW에서 **798 records/buffer와 3300 us 지연으로 실제 동작을 확인했다**고 보고했다. C++ 앱은 이 두 설정을 그대로 사용하며 자동으로 records를 줄이지 않는다. 이 기록은 사용자가 확인한 LabVIEW 운전 조건이며, 이번 C++ 변경을 실장비에서 재시험했다는 뜻은 아니다.

정지 상태에서 `Apply Setup`으로 PC의 계측·통신 설정을 적용한다. 이 동작은 MCU 지연을 자동 변경하지 않으며, 재연결하면 STATUS의 현재 지연을 다시 읽는다. 예를 들어 프로필에 500 us가 저장되어 있어도 MCU가 3300 us를 보고하면 3300 us를 현재 설정으로 받아들인다. 지연을 바꾸려면 연결 후 `Scan / MCU`에서 원하는 값을 입력하고 **Send Delay**를 눌러 UART `DELAY <절대값>`을 명시적으로 보낸다. 연결된 정지 상태 또는 수집 중에 MCU 범위인 **1~3739 us**를 조정할 수 있다. 저장 중에는 RAW metadata와 실제 설정이 달라지지 않도록 변경을 차단한다. 다른 미적용 설정이 있으면 먼저 `Apply Setup`을 완료해야 한다.

C++의 Polygon UART 제어는 기존 Python 도구의 요청·응답 흐름을 기준으로 한다. 비교할 파일은 [F411 UART 클라이언트](../../legacy/firmware/mcu/FMCW_F411_GeckoMEMS/tools/f411_uart.py)와 [GUI 작업 순서](../../legacy/firmware/mcu/FMCW_F411_GeckoMEMS/tools/f411_test.py), [G474 UART 클라이언트](../../legacy/firmware/mcu/FMCW_G474_GeckoMEMS/tools/g474_uart.py)와 [GUI 작업 순서](../../legacy/firmware/mcu/FMCW_G474_GeckoMEMS/tools/g474_test.py)다. 한 명령의 ACK/ERR 또는 STATUS 응답을 확인한 뒤 다음 명령을 처리하고, 중간 STATUS를 START/DELAY의 ACK로 해석하지 않는다. 연결은 STATUS 조회부터 시작하고, 종료는 STOP 응답을 확인한다. Python은 프로토콜 비교용이며 C++ 드라이버가 시리얼 포트를 직접 제어한다. 이번 PC 제어 변경은 MCU 펌웨어의 명령이나 타이밍을 바꾸지 않는다.

Polygon STATUS는 F411의 MODE/MEMS/YAMP 진단 필드를 포함하면 정상 응답도 255 bytes를 넘는다. H750 v5도 긴 STATUS를 사용하므로 MCU 공통 수신부에서 최대 1024 bytes의 ASCII 행과 응답 마감 시간을 제한한다. EDFA의 기존 짧은 응답 처리는 유지한다. 초과·잘림·ACK 불일치가 발생하면 연결을 무효화하고 정지 미확인 상태를 유지한다. `Serial response line exceeds 255 bytes`가 표시되는 이전 PC 실행본은 갱신해야 하며, 이 오류를 MCU 지연 범위 오류로 해석하지 않는다.

`ACK:DELAY REQUESTED_US=n`은 요청 수락을 뜻한다. IDLE에서는 즉시 적용하며, 운전 중에는 이미 준비되거나 진행 중인 pulse를 유지한 뒤 다음 안전한 준비 구간에서 적용한다. 요청 시점에 따라 다음 또는 그다음 SOS부터 바뀔 수 있으므로, 화면에서 `REQUESTED_DELAY_US`와 실제 적용값 `DELAY_US`를 따로 확인한다. 두 값이 잠시 다른 것은 적용 대기 상태다.

Alazar EXT에는 기존 레이저 A-scan 트리거, **AUX에는 MCU PA1의 B-trigger**를 연결한다. 수집기는 먼저 arm하고 준비된 뒤 MCU START를 보낸다. `ACK:START`는 요청 수락이며, 실제 WAIT_POWER → WAIT_SPEED → WAIT_MEMS → WAIT_SYNC → RUNNING 상태는 0.5초마다 읽어 표시한다. 오류나 예상하지 않은 MCU 정지는 수집 정지로 연결한다. MCU STOP의 지연 ACK와 `SHUTDOWN_PENDING=0`, `POWER_CMD=0`을 확인하고 digitizer를 정지한다. POWER_CMD는 전원 명령 상태이며 전압 측정값은 아니다.

FAULT는 정지 완료 후 `Clear Fault`로 해제한다. CLEAR 뒤에는 STATUS를 다시 읽어 MCU의 실제 지연을 반영하며, 프로필의 지연값을 재전송하지 않는다. 오류 해제·연결·Apply는 자동 START하지 않는다. MCU reset 후에는 재연결하여 현재 지연을 확인하고, 원하는 값은 `Send Delay`로 명시적으로 보낸다. UART 연결 소실만으로 MCU가 자동 정지하는 펌웨어는 아니므로, STOP이 미확인된 경우 실장비 상태를 확인한다.

STOP·STATUS 응답 실패 뒤 포트가 닫히면 마지막 `scan_enabled` 값은 현재 MCU 상태의 확인값이 아니다. PC 설정을 다시 적용할 수 있으며, 다음 Connect에서 새 STATUS를 읽어 IDLE/FAULT인지 확인한다. 이전 동작 중 값만으로 재연결 조회를 영구 차단하지 않는다. 포트가 열린 채 동작 중으로 확인된 장치를 재설정하는 것은 계속 거부하며, 연결 복구만으로 정지 성공이나 자동 START를 보고하지 않는다.

프레임 예상 주기는 STATUS의 물리 SOS 주기와 `SOS_PER_SLOT`으로 계산한다. 기본 fast 펌웨어는 **25슬롯 × 4 ms × 1 = 100 ms (10 fps)**다. 느린 비교 펌웨어는 `SOS_PER_SLOT=25`이므로 한 슬롯이 약 100 ms, 한 프레임이 **2500 ms (0.4 fps)**다. 측정된 SOS 주기가 있으면 4 ms 명목값 대신 그 값을 사용한다. 두 경우 모두 화면·저장에는 24개 측정 라인만 넣는다. host의 XY 각도는 설정한 범위에 따른 raster 추정이고, MEMS DAC/Polygon encoder 실측 좌표가 아니다. DMA 평균 프레임 시간은 blank 슬롯을 포함할 수 있으므로 화면에 예상값과 측정값을 함께 표시하며, 타이밍 수치만으로 배선·광학 동기화 완료를 단정하지 않는다.

STATUS의 `MODE=GECKO`가 Polygon 수집 대상이다. `MODE=MEMS_ONLY`는 외부 SOS와 B-trigger를 사용하지 않는 펌웨어 진단 모드이므로, 이 모드로 구동 중인 MCU에는 Polygon 연결을 진행하지 않는다. 진단 종료 후 IDLE/FAULT에 남은 MODE 표시는 허용하며, 필요한 오류 해제 후 일반 `START`가 GECKO 동기 스캔을 선택한다. 이 선택 필드가 없는 이전 펌웨어는 `MODE=GECKO`, `SOS_PER_SLOT=1`로 해석한다.

펌웨어 상세와 실측 절차는 [G474 Gecko MCU README](../../legacy/firmware/mcu/FMCW_G474_GeckoMEMS/README.md), [F411 Gecko MCU README](../../legacy/firmware/mcu/FMCW_F411_GeckoMEMS/README.md)를 따른다. F411도 별도 USB-UART 어댑터의 RX를 PA9 TX에, TX를 PA10 RX에 연결한다. 보드 USB-C는 현재 펌웨어의 명령 포트가 아니다. G474에서 F411로 교체할 때 MEMS CS와 FCLK1 배선 변경은 [F411 배선표](../../legacy/firmware/mcu/FMCW_F411_GeckoMEMS/docs/wiring_ko.md)를 확인한다.

### 실제 MEMS Y 범위와 표시 각도

Polygon의 `MEMS Y range (normalized)`와 **Send Y Range**는 Python F411 검증 도구와 같은 `YAMP 0.300` 명령을 보낸다. `0.000`은 Y 중앙 고정, `0.300`은 ±0.3, 기본 `0.500`은 ±0.5, `1.000`은 ±1이다. 이는 드라이버의 정규화 범위이며 실제 도 단위 각도는 미러·광학계의 실측 보정이 필요하다. 현재 Gecko UART에는 Polygon X축의 실제 스캔각을 설정하는 명령이 없다.

연결 시 STATUS의 `Y_AMP_PM`, `REQUESTED_Y_AMP_PM`, `Y_AMP_MAX_PM`을 읽어 지원 여부와 현재 범위를 표시한다. 이 필드가 없는 구버전/G474 펌웨어는 기존 수집을 유지하고 Y 범위 조절만 비활성화한다. Connect/Apply는 YAMP를 자동 전송하지 않는다. IDLE에서는 즉시 적용하고, 동작 중에는 Python 도구처럼 요청·적용 값을 구분하여 다음 프레임 복귀 구간의 적용을 기다린다. 진행 중 요청을 새 값으로 바꿀 수 있으며 PC에 별도 적용 시간 제한을 두지 않는다. 범위 변경은 798 records, Polygon trigger delay, 24라인 구성이나 스캔 속도를 변경하지 않는다.

`Azimuth at fast min/max`와 `Elevation bottom/top`의 deg 값은 포인트클라우드 좌표 보정값이다. 실제 MEMS 구동 범위를 바꾸려면 Y 범위 전송을 사용한다. 저장 중에는 범위 변경을 잠그고, RAW setup의 선택적 `mcu.polygon_y_amplitude_pm`에 MCU에서 확인한 범위를 천분율 정수로 기록한다. 이 값이 없는 기존 프로필도 사용할 수 있으며, 읽기값과 다른 프로필 범위를 MCU에 자동 적용하지 않는다.

## AlazarTech AutoDMA

공통 `AlazarDigitizer`가 Windows의 `ATSApi.lib`와 Linux의 `libATSApi.so`를 CMake에서 선택한다. ATS-SDK가 없으면 simulator를 포함한 전체 앱은 계속 빌드되고, 실제 adapter의 Connect만 명확한 오류를 반환한다.

현재 hardware adapter 지원 범위:

- SDK 25.1.0 기준 12-bit 및 AUX trigger-enable 조건을 만족하는 11개 모델
- ATS9120, ATS9130, ATS9350/51/52/53, ATS9360/62/64, ATS9371/73
- System 1 / Board 1 고정 및 선택 모델과 `AlazarGetBoardKind` 일치 검증
- 선택 모델별 internal-clock discrete sample rate와 input range, 50 ohm, DC coupling
- external trigger range는 모델별 `ETR_TTL` 또는 `ETR_5V`, level code `150`
- positive-slope `AUX_IN_TRIGGER_ENABLE` B-scan gate
- channel A 또는 channel B 중 하나만 사용
- `ADMA_NPT | ADMA_EXTERNAL_STARTCAPTURE`
- 모델의 SDK NPT Scan 설정에 따라 `ADMA_FIFO_ONLY_STREAMING` 선택
- native left-aligned 12-bit sample을 위한 `AlazarAllocBufferU16`

모델별 정확한 rate/range/record/trigger 표는 `docs/hardware/alazar_supported_models.md`를 따른다.

수집 순서:

1. board handle과 channel 정보를 확인한다.
2. clock, 선택한 한 채널, external trigger, trigger delay와 AUX trigger input을 설정한다.
3. full record의 pre/post trigger sample을 설정한다.
4. DMA buffer를 할당하고 `AlazarBeforeAsyncRead`를 호출한다.
5. 모든 buffer를 post한 뒤 capture를 시작한다.
6. post 순서대로 buffer 완료를 기다리고, 각 record를 signed `RawFrame`으로 변환한다.
7. buffer의 모든 record를 소비한 뒤 즉시 다시 post한다.
8. Stop, 오류, 소멸 시 반드시 async read를 abort하고 DMA buffer를 해제한다.

한 trigger는 up chirp 시작에서만 들어오며 한 record에 up/down 전체 주기가 들어온다. `up_segment`와 `down_segment`는 record 내 half-open sample range로 metadata에 복사된다. `fifo_only_streaming`은 사용자 설정이 아니라 선택 모델의 SDK `NPT_Scan` 예제 설정을 따른다.

공식 ATS-SDK의 AutoDMA 흐름과 API 설치 위치는 다음 문서를 기준으로 한다.

- https://docs.alazartech.com/ats-sdk-user-guide/latest/programmers-guide.html
- https://docs.alazartech.com/ats-sdk-user-guide/latest/getting-started.html

## MCU UART

기존 H750 파형 프로젝트 `legacy/firmware/mcu/FMCW_LiDAR_MCU/`와 [H750 v5](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/README.md)의 WAVEFORM 모드는 기존 STM32 파형 전송 규약을 유지한다.

- framing: UTF-8/ASCII text, LF 종료, CR은 무시
- `CLR` -> `ACK:CLR`
- `DATA,a,b,c,d,m` -> waveform point 적재, 정상 시 개별 ACK 없음
- `LOAD_DONE` -> `ACK:LOAD_DONE,count`
- `START` -> `ACK:START`
- `STOP` -> `ACK:STOP,count` (정지 후 RAM에 유지된 waveform point 수)
- 오류 -> `ERR:<code>`
- firmware 최대 point 수: 15000

MCU waveform source는 `legacy_xym_file`과 `generated_raster` 두 mode를 지원한다. 기본 mode인 legacy X/Y/M 파일은 첫 줄의 `sps <rate>`와 이후 `X Y M` 행을 읽는다. X/Y는 legacy converter와 같은 90 V bias, 120 V differential span, 0..200 V DAC mapping으로 A/B/C/D에 변환한다. source SPS가 100 kS/s가 아닐 때만 기존 converter 규칙대로 X/Y linear, M nearest-neighbor 방식으로 100 kS/s에 맞춘다. `M >= 0.5`인 point는 firmware의 `m >= 200` 조건을 만족하도록 `255`를 전송한다. 선택적인 `scan.trigger_shift_samples`는 이 판정 뒤 M bit에만 적용된다. 음수는 marker를 앞당기고 양수는 늦추며, X/Y DAC word는 원래 sample index에 그대로 남는다. 연속 재생 경계에서도 timing이 유지되도록 shift는 전체 waveform을 주기로 순환한다.

활성 기본 파일은 `config/waveforms/mems_xym_100ksps.txt`이며 10,388 points와 12개의 B-trigger rising edge를 가진다. Upload 전에 marker rising edge 수와 UI의 `B-scans / frame`을 비교하며 다르면 전송하지 않는다. `generated_raster` mode만 `A-scans/B-scan * B-scans/frame` 크기로 파형을 만들고 각 B-scan 첫 point에 marker를 켠다. 두 mode 모두 firmware 최대 15,000 points와 TIM6 100 kHz playback rate를 따른다. 실제 B-scan rate는 Alazar DMA buffer 완료 timestamp에서 측정한다.

Host는 원본 M rising edge와 offset 적용 후 출력 M rising edge를 별도로 보관한다. 원본 edge는 waveform provenance이고, 실제 PA9로 출력되어 digitizer가 관측하는 emitted edge가 acquired line과 좌표의 anchor다. 각 DMA line은 emitted edge부터 `floor(record_index * waveform_rate / laser_sweep_rate)` sample의 X/Y를 사용하며 보간하지 않는다. 실제 command 변화량은 fast axis 판정에만 사용한다. line 증가/감소 방향은 자동 판정하지 않고 GUI/YAML의 `scan.bidirectional`을 따른다. OFF이면 모든 line을 acquisition order로 두고, ON이면 짝수 line은 정방향, 홀수 line은 B-scan `x_index`에서 한 번만 역배치한다. A-scan 내부 sample과 FFT 입력은 반전하지 않으며 azimuth/elevation은 정렬된 `x_index`/`y_index`와 configured angle range로 계산한다. 원본 X/Y command는 provenance로 유지한다.

아래 Timer/output contract와 IRQ 설명은 저장소의 기존 H750 파형 펌웨어 기준이다. 통합 v5의 내부 재생·trigger DMA는 [frame_player.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/frame_player.c)와 [trigger_pa9.c](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/Core/Src/trigger_pa9.c)에서 확인한다. 호스트는 같은 DATA 파형 규약과 100 kS/s 출력 속도를 사용한다.

Timer/output contract:

- TIM1: 사용하지 않음. 기존 200 kHz 입력을 400 kHz로 변환하던 경로는 제거한다.
- TIM2 CH1/CH3: PA15/PA2의 독립 MEMS mirror drive PWM이며 scan waveform point clock과 분리한다.
- TIM6: 100 kHz waveform playback interrupt이며 각 tick에서 DAC A/B/C/D point 하나를 출력한다.
- PA9 `M_Btrig`: legacy mode에서는 파일의 M high 구간을 그대로 출력하고, generated raster mode에서는 각 B-scan 첫 point에서 10 us High marker를 출력한다.
- PA11 `Enable`: STOP/error 시 ACK보다 먼저 Low가 되어야 한다.

UART4는 115200 baud 8-N-1이다. UART4 IRQ priority 0, TIM6 IRQ priority 1을 사용한다. UART ISR은 byte ring 적재와 정확한 `STOP` line의 fast-path 감지만 수행하고, 일반 command parsing과 blocking ACK 송신은 main loop에서 수행한다. START는 main loop에서 TIM6를 활성화한 뒤 ACK를 보내므로 UART가 TIM6보다 높은 priority여야 ACK timeout과 RX overrun 없이 연결을 유지할 수 있다. 정상 재생 중 UART traffic은 START/STOP 정도로 제한되며, B-trigger의 고정 위치는 M-only GUI offset으로 보정한다.

Legacy firmware는 UART4와 TIM6가 모두 priority 0이고 명령 parsing 및 START ACK까지 UART ISR 안에서 처리했다. 같은 priority의 TIM6가 진행 중인 UART ISR을 선점하지 못했기 때문에 동작했지만, blocking parsing/ACK를 ISR에 두는 구조는 현재 firmware의 receive ring과 fast STOP 설계에는 사용하지 않는다.

`McuSerialController`는 Windows COM과 Jetson tty에서 같은 protocol codec을 사용한다. upload는 buffer clear, DATA 전송, loaded count 확인 순서로 수행한다. ACK가 필요한 profile에서는 count가 다르면 Ready로 전환하지 않는다. 정상 STOP은 firmware buffer를 지우지 않으며 `ACK:STOP,count`로 잔존 point 수를 다시 확인한 뒤 Ready로 돌아가므로 다음 START에는 재업로드가 필요 없다. emergency stop의 ACK가 오지 않으면 serial port를 닫고 연결 오류 상태를 남긴다.

현재 `DATA,a,b,c,d,m`은 PC/Jetson 호환을 위해 유지한다. 향후 `X/Y/M` 압축 protocol은 X/Y 단위, center/bias, polarity, voltage limit 및 calibration table이 확정된 뒤 versioned command로 추가한다.

## EDFA Binary Protocol

legacy vendor command 문서의 9600 baud, 8 data bit, no parity, 1 stop bit 규격을 기본값으로 사용한다.

송신 packet:

```text
EF EF LEN ADDR DATA... SUM
```

수신 packet:

```text
ED FA LEN ADDR DATA... SUM
```

`LEN = DATA byte count + 2`이며 `SUM`은 앞 byte 전체 합의 하위 8-bit다. header, length, checksum이 맞지 않는 응답은 상태에 반영하지 않는다.

현재 사용하는 address:

| 기능 | 송신 address | 응답 address |
|---|---:|---:|
| device status query | `0x00` | `0x00` |
| target power setting | `0x04` | `0x03` |
| APC/ACC/AGC mode setting | `0x06` | `0x05` |
| soft activation on/off | `0x26` | `0x25` |

광 출력 setpoint는 현재 schema에서 dBm/mW이므로 serial 자동 설정은 APC mode에서만 허용한다. ACC current와 AGC gain setpoint는 별도 typed field가 추가되기 전까지 자동 출력 설정을 거부한다. 현재 장비 한계에 맞춘 UI 범위는 0.0~30.0 dBm이다.

현재 vendor 문서에는 status packet의 남은 byte에 대한 alarm/interlock bit 정의가 없다. 따라서 연결 성공만으로 `interlock_closed`를 true로 추정하지 않으며, 해당 bit 정의를 장비 업체에서 확인하기 전에는 미정(false)으로 표시한다.

EDFA profile mode:

- `none`: serial port를 열지 않고 bypass Ready로 동작
- `manual`: 통신 없이 운용자 제어 상태로 동작
- `controlled`: 연결 시 status/mode/target/activation을 읽고, 출력 활성화 시 APC mode, 안전 범위 내 setpoint, activation ACK를 순서대로 확인

COM/tty 포트는 플랫폼에서 검색한 목록을 UI combo box로 제공한다. Digitizer source 선택과 optional serial adapter 선택은 독립적이므로 Simulator/Replay에서도 controlled EDFA를 실제 장비에 연결할 수 있다. Start는 controlled EDFA 출력 확인, digitizer arm, MCU scan 시작 순서다. Stop과 오류 처리뿐 아니라 일반 Disconnect도 serial port를 닫기 전에 EDFA output off를 시도한다.

### EDFA Status Snapshot and Concurrency

`EdfaSerialController`는 serial 명령/응답을 `io_mutex_`로 직렬화하고, 공개 상태는 별도 `status_mutex_`로 보호한다. `status()`는 마지막 확인된 상태만 복사하며 serial I/O를 수행하거나 진행 중인 응답 완료를 기다리지 않는다. 이 구분은 DMA 수집 경로의 상태 참조에도 동일하게 적용된다.

status/mode/target/activation 전체 조회는 모든 응답을 확인한 뒤 하나의 상태로 공개한다. 부분 응답 또는 timeout이면 이전 정상 읽기 값과 갱신 시각을 보존하고 `telemetry_valid=false`, `device.ready=false`로 표시한다. 이후 정상 poll이 성공하면 복구된다. 출력 제어 ACK는 확인 즉시 공개하고, 뒤따르는 선택적 telemetry 조회가 실패해도 확인된 출력 명령 결과를 취소하지 않는다. 이 경우 telemetry만 유효하지 않은 것으로 표시한다.

`EdfaStatus::telemetry_timestamp_ns`는 마지막 확인된 읽기 값의 host steady-clock 시각이며 0은 시각 정보가 없다는 뜻이다. UTC, raw timestamp 또는 UDP/point-cloud 포맷 필드가 아니다. 상태가 유효하지 않을 때 이전 수치를 현재 정상 측정치로 취급하면 안 된다.

이 잠금 분리는 **상태 조회**를 UART 대기와 분리한다. v2에서는 GUI Stop/E-stop/Disconnect가 queued 실행 전에 취소 세대를 바꾼다. MCU upload는 point/명령 경계에서, EDFA warm-up은 최대 10 ms 단위 대기 사이에서 취소를 확인한다. 업로드 중 Start는 대기열에 쌓지 않고 거부한다.

이미 진행 중인 serial transaction을 강제 선점하지는 않는다. 응답 timeout과 retry, 장치 STOP/OFF ACK 대기가 추가될 수 있으며 EDFA 조회에는 복수 transaction이 포함된다. 따라서 10 ms는 광출력 차단 보장 시간이 아니다. 실제 차단 시간·통신 단절·장치 미응답은 별도 실기 시험 대상이고, 소프트웨어 E-stop은 물리적 안전 인터록을 대체하지 않는다.
