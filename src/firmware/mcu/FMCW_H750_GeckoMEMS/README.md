# FMCW H750 Gecko/MEMS v5

STM32H750VBT6 확장 CubeIDE 프로젝트입니다. 프로젝트 이름은 `FMCW_H750_GeckoMEMS`입니다.
기존 파형은 기본 `WAVEFORM`, F411 기능은 `MODE GECKO`에서 사용합니다.
`START`는 선택한 모드를 따르며 부팅 후 자동 실행하지 않습니다.

- [Basic의 모드 선택과 상태 확인](../../../../docs/hardware/h750_v5_compatibility_ko.md)
- [H750 배선표](WIRING_KO.md) · 두 모드 모두 PA9가 수집 트리거입니다.
- [기존 H750 파형 재생 프로젝트](../../../../legacy/firmware/mcu/FMCW_LiDAR_MCU/README.md)

`firmware_app.c`는 모드와 명령, `scan_controller.c`는 제어 상태,
`board_h750.c`는 추가 GPIO/타이머/SPI/watchdog을 담당합니다.
추가 타이머는 board port가 초기화하므로 CubeMX에서 중복 초기화하지 않습니다.
CubeMX 재생성 시 main.c와 IRQ의 USER CODE 호출을 보존합니다.

CubeIDE의 **File → Import → Existing Projects into Workspace**에서 이 폴더를 선택합니다.
보드에 맞는 ST-LINK Debug Configuration은 별도로 만듭니다.

Windows에서 이 폴더의 `./build.ps1 -Configuration Release`로 빌드하면
`build/Release/FMCW_H750_GeckoMEMS`에 확장자 ELF, BIN, HEX를 붙인 파일이 생성됩니다.
Arm GCC를 자동으로 찾지 못하면 `-ToolchainBin`으로 도구 폴더를 지정합니다.
기본값은 FAST이며 `-SlowTest 1`은 100 ms/슬롯 비교용입니다. 빌드만으로 보드에 기록하지 않습니다.

단독 시험은 `python -m pip install -r tools/requirements.txt` 후 `tools/run_h750_gui.cmd`를 엽니다.
Basic과 같은 UART 포트를 동시에 열지 않습니다. GECKO 모드에서 `MEMS_START`는 MEMS 단독 시험이고,
`START`는 폴리곤과 SOS를 사용하는 동기 스캔입니다. 파형 모드에서는 먼저 파형을 업로드합니다.

PC 테스트는 이 폴더에서 다음 순서로 실행합니다.

```powershell
cmake -S . -B build/host
cmake --build build/host --config Debug
ctest --test-dir build/host -C Debug --output-on-failure
python -B -m unittest discover -s tests -p "test_h750*.py"
```
