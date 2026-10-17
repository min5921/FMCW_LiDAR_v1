# F411 배선표

대상: 25 MHz HSE WeAct STM32F411CEU6. 핀 이름 실크 기준이며 커넥터에서 세는 번호가 아니다.
MCU·드라이버·SOS·Gecko·릴레이·USB-UART의 신호 GND를 공통으로 연결한다.

## MEMS 드라이버 J1 (10핀)

| J1 | 이름 | 연결 |
|---|---|---|
| 1, 2 | N/C | 연결하지 않음 |
| 3 | +5 V | 충분한 전류의 별도 드라이버 전원 +5 V |
| 4 | GND | 공통 GND |
| 5 | EN | PB13, High 활성 |
| 6 | SDI | PA7 SPI1 MOSI |
| 7 | SYN | **PB0**, Low 활성 CS (이전 PA4에서 변경) |
| 8 | SCK | PA5 SPI1 SCK, Mode 0 / 6 MHz |
| 9 | FCLK_X | **PB4** TIM3 CH1 (이전 PC6에서 변경) |
| 10 | FCLK_Y | PB5 TIM3 CH2 |

드라이버 J1 3번 +5 V는 신호 입력이 아니다. GPIO와 혼동하지 않는다.
PA4는 옵션 SPI Flash의 CS를 High로 유지하는 용도라 MEMS SYN에 연결하지 않는다.
구형 V2.0의 옵션 Flash MISO가 PB4여도 Flash CS PA4를 High로 유지한다.

## Gecko / SOS / 디지타이저

| 장치 신호 | F411 핀 / 배선 |
|---|---|
| Gecko 8번 기준 입력 | PA8, 1.5 kHz·50%·0~3.3 V |
| Gecko 3번 At Speed | PB7, Low 활성, 외부 10 kΩ로 3.3 V pull-up |
| Gecko 4번 ENABLE | PB12 open-drain, Low 활성, 수동 High/GND 배선 제거 |
| Gecko 2/5번 GND | 공통 GND |
| Gecko 1번 +24 V | 릴레이 CH1 NO에서 공급, 24 V 전원 +는 CH1 COM으로 |
| SOS 레이저 +5 V | 릴레이 CH2 NO에서 공급, 레이저용 5 V 전원 +는 CH2 COM으로 |
| 릴레이 IN1 / IN2 | **둘 다 PA3에 연결**, Low 동시 ON / High 동시 OFF, 필요시 3.3 V 외부 pull-up |
| 릴레이 VCC/GND | 모듈 정격 별도 5 V / 공통 GND |
| SOS 출력 | PA0, falling edge, MCU 입력은 0~3.3 V로 맞춤 |
| 디지타이저 B-trigger | PA1, 0~3.3 V, 10 us pulse |

PA3 하나로 릴레이 두 채널을 함께 제어한다. CH1의 24 V와 CH2의 5 V 접점 회로는 별도다.
SOS 레이저 전원과 SOS 센서 출력 신호 PA0를 혼동하지 않는다. PA0 입력 전압은 3.3 V 이하여야 한다.
Gecko와 SOS 레이저 전원 릴레이는 MEMS_START에서 꺼진다. MEMS 드라이버의 별도 +5 V는 계속 필요하다.

## UART / SWD

| 기능 | 연결 |
|---|---|
| UART | PA9 TX → 어댑터 RX, PA10 RX ← 어댑터 TX, GND 공통 |
| UART 설정 | 3.3 V 논리, 115200 8-N-1, flow control 없음 |
| SWD | PA13 SWDIO, PA14 SWCLK, GND, 필요시 NRST |

MCU 전원은 먼저 USB-C로 공급한다. USB-UART VCC·DTR·RTS는 연결하지 않는다.
보드 USB-C는 현재 펌웨어에서 Python 명령 포트가 아니다.
