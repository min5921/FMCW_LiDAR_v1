# 장비와 통신

[전체 문서](../README.md)

| 문서 | 내용 |
|---|---|
| [Alazar 지원 사양](alazar_supported_models.md) | 보드별 지원 설정과 확인 사항 |
| [장치 프로토콜](device_protocols.md) | MCU·EDFA 등의 명령·응답 규약 |
| [H750 v5 연결 안내](h750_v5_compatibility_ko.md) | Windows/Jetson의 WAVEFORM·GECKO 모드, PA9, 기존 MCU 호환 |
| [실장비 검증 절차](hardware_acceptance.md) | 실제 수집·제어·성능을 확인하는 절차 |
| [H750 v5 프로젝트](../../src/firmware/mcu/FMCW_H750_GeckoMEMS/README.md) | 통합 펌웨어, 빌드, 배선 및 Python 시험 도구 |
| [기존 H750 파형 펌웨어](../../legacy/firmware/mcu/FMCW_LiDAR_MCU/README.md) | CubeIDE 프로젝트, timer·파형·부팅 동작 |

PC/Jetson의 장치 연결 코드는 `src/drivers/`, H750 V5는 `src/firmware/mcu/`, 이전 보드와 배선 자료는 [legacy/firmware/mcu/](../../legacy/firmware/mcu/README.md)에 있습니다.
