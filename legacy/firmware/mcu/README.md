# Legacy MCU 프로젝트

기존 장비를 다시 사용할 때는 아래 표에서 펌웨어에 맞는 프로젝트를 엽니다. 새 스캐너 기능의 개발과 검증은 [H750 V5 통합 프로젝트](../../../src/firmware/mcu/FMCW_H750_GeckoMEMS/README.md)에서 진행합니다.

| CubeIDE 프로젝트 | Basic의 Scanner | 기존 버전 태그 |
|---|---|---|
| [F411 V3](FMCW_F411_GeckoMEMS/README.md) | `Polygon` | `mcu/f411/v3` |
| [G474 V13](FMCW_G474_GeckoMEMS/README.md) | `Polygon` | `mcu/g474/v13` |
| [구형 H750](FMCW_LiDAR_MCU/README.md) | `MEMS Mirror` | 별도 태그 없음 |

[F411 배선 자료](docs/) · [파일별 역할 목록](source_file_index_ko.md) · [Basic 장비 구동 순서](../../../docs/guides/basic_operation_ko.md)

## 이전 경로로 등록한 CubeIDE 프로젝트 열기

1. 동일한 이름의 프로젝트가 작업 공간에 남아 있으면 기존 등록만 해제합니다. 디스크의 프로젝트 파일을 삭제하는 옵션은 선택하지 않습니다.
2. **File → Import → General → Existing Projects into Workspace**에서 이 폴더 아래의 해당 보드 폴더를 선택합니다. `.project`와 `.ioc`가 함께 있는 위치입니다.
3. **Copy projects into workspace**를 해제하고 가져온 뒤, 사용할 빌드 구성을 선택하고 **Project → Clean → Build Project**를 진행합니다. 기존 빌드 캐시에는 이동 전 절대 경로가 남아 있을 수 있습니다.

F411과 G474의 UART 시험 도구는 각 프로젝트의 `tools/run_test_gui.cmd`로 실행합니다. 새 PC에서는 프로젝트 폴더에서 `python -m pip install -r tools/requirements.txt`로 의존성을 준비합니다.

## 태그로 이전 소스 확인하기

기존 태그에는 이동 당시의 `src/firmware/mcu/` 경로가 남아 있습니다. 저장소 루트에서 다음 명령으로 현재 브랜치를 바꾸지 않고 확인할 수 있습니다.

```powershell
git show mcu/f411/v3:src/firmware/mcu/FMCW_F411_GeckoMEMS/README.md
git show mcu/g474/v13:src/firmware/mcu/FMCW_G474_GeckoMEMS/README.md
```

Jetson 소스 배포 ZIP에서는 Legacy 프로젝트를 제외합니다. PC와 Jetson의 기존 장비 통신 코드는 [src/drivers/mcu/](../../../src/drivers/mcu/)에 유지합니다.
