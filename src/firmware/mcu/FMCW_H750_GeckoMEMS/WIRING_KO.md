# H750 확장 펌웨어 배선

STM32H750VBT6/LQFP100의 MCU 신호명을 기준으로 합니다. 보드 헤더 위치는 실제 보드 배치에 맞춥니다.

| 신호 | H750 핀 | 방향/역할 |
|---|---|---|
| USB-UART RX로 | PA0 / UART4 TX | MCU 출력, 115200 8-N-1 |
| USB-UART TX에서 | PA1 / UART4 RX | MCU 입력 |
| 공통 GND | GND | UART·드라이버·릴레이 신호 기준 |
| MEMS DAC CS/SYNC | PA4 | 원래 H750 배선 유지 |
| MEMS DAC SCLK | PA5 / SPI1 SCK | 원래 H750 배선 유지 |
| MEMS DAC DIN | PA7 / SPI1 MOSI | 원래 H750 배선 유지 |
| MEMS enable | PA11 | High 활성, idle/종료 완료/오류 시 Low |
| MEMS FCLK 1 | PA15 / TIM2 CH1 | 부팅 후 연속 약 18.461538 kHz, 50% |
| MEMS FCLK 2 | PA2 / TIM2 CH3 | 위와 동일 |
| 공용 수집 trigger | PA9 | WAVEFORM: M marker / GECKO: SOS + DELAY 후 명목 10 us High |
| Gecko REF | PA8 / TIM1 CH1 | 1.5 kHz 50% 기준 PWM |
| Gecko ENABLE | PB12 | open-drain, Low 활성, release/High 비활성 |
| Gecko 전원 릴레이 IN | PB9 | active-low 모듈 기준, Low=ON, High=OFF |
| Gecko At Speed | PB8 | Low=at-speed, pull-up, 양 에지 감시 |
| SOS | PB6 / TIM4 CH1 | falling edge, 하드웨어 필터, 입력 |
| ST-LINK SWD | PA13 / PA14 | SWDIO / SWCLK, GND, 필요 시 NRST |

**수집 장치의 trigger 입력은 PA9에 한 번 연결하고 두 모드에서 그대로 사용합니다.**
이전 v3에서 PB7에 연결했다면 PA9로 한 번 옮깁니다. v4의 PB7은 사용하지 않습니다.
MEMS_START 단독 모드는 PA9 trigger와 Gecko 전원/ENABLE/REF를 켜지 않습니다.
PA0/PA1은 UART이므로 F411의 PA0 SOS / PA1 trigger 배선을 그대로 옮기지 않습니다.

UART는 3.3 V TX/RX/GND를 사용하고 보드 전원과 MEMS/Gecko 구동 전원은 각 장치의 전원 입력을 사용합니다.
릴레이 및 Gecko 인터페이스의 극성은 위의 배정을 전제로 구현했습니다.

위 핀과 추가 타이머는 `H750_GeckoMEMS/FMCW_H750_GeckoMEMS.ioc`의 Pinout/주변장치 화면에 등록되어 있습니다.
GPIO/AF 초기화는 생성된 `Core/Src/stm32h7xx_hal_msp.c`와 `main.c`에 있습니다.
`board_h750.c`는 초기 설정 검사와 구동 중 출력 전환을 담당합니다.
PB6/TIM4_CH1, PA8/TIM1_CH1의 alternate function은
[ST datasheet의 pin/alternate-function 표](https://www.st.com/resource/en/datasheet/stm32h750vb.pdf)를 기준으로 확인했습니다.
PA9는 GPIO 출력이며 GECKO에서 TIM4의 내부 compare/update DMA가 High/Low를 기록합니다.
