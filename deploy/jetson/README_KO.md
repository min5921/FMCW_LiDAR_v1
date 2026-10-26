# FMCW LiDAR Basic — Jetson 배포

이 폴더는 Windows 실행 파일을 변환하는 도구가 아니다. 현재 FMCW LiDAR 공통
core, Qt UI, CUDA/cuFFT, POSIX serial, UDP, storage 소스를 Jetson ARM64에서
native Release로 빌드한다. Jetson 버전의 신호 처리는 CUDA/cuFFT 전용이다.

Windows-Basic과 동일하게 계측·MCU/EDFA·실시간 3D·저장·RAW 재생을 유지한다.
PCD/pointcloud 파일 재생, Weight 선택, CenterPoint 추론과 검출 박스 표시는 제외한다.
빌드에서 CenterPoint는 OFF로 고정되며 cuDNN/외부 모델 소스가 필요하지 않다.
처리는 기존 Jetson 구성대로 CUDA/cuFFT 전용이며 CPU FFTW는 포함하지 않는다.

## 1. 지원 범위

H750 통합 v5는 Windows와 같은 MCU 드라이버를 사용한다. Scanner에서 MEMS Mirror를
선택하면 `MODE WAVEFORM`, Polygon을 선택하면 `MODE GECKO`로 연결한다.
두 모드 모두 H750 PA9를 B-trigger로 사용하며 UART4 PA0(TX)/PA1(RX), 115200 8-N-1이다.
연결만으로 START하지 않으며 기존 F411/G474 Polygon도 지원한다.
모드별 연결·업로드·오류 복구는 [H750 v5 안내](../../docs/hardware/h750_v5_compatibility_ko.md)를 따른다.

- Qt 6.2 이상 기반 Jetson 로컬 UI
- CUDA/cuFFT batch 처리
- AlazarTech Linux ARM64 SDK가 설치된 경우 지원 ATS 12-bit adapter
- `/dev/tty*` 기반 MCU/EDFA serial
- UDP와 raw/processed storage
- Simulator와 Raw Replay

현재 단계는 빌드 가능한 Jetson 소스 전달이다. 정확한 JetPack/kernel용 AlazarTech
driver, 실제 DMA, CUDA 성능, NVMe, 온도 및 장시간 동작은 Jetson에서 검증해야 한다.

## 2. 소스 복사

Windows 프로젝트에서 `deploy/windows` 실행본과 별도로 다음 명령으로 최신 소스를 묶는다.

```powershell
.\deploy\jetson\export_source.ps1
```

기존 번들이 있으면 `-ReplaceExisting`을 지정한다. 기존 폴더와 ZIP은
`build/package_archive/<날짜>/Jetson-Basic-Source-<시각>/`에 보존된다.
Windows에서 생성된 다음 폴더 또는 ZIP 전체를 Jetson으로 복사한다.

```text
build/package/Jetson-Basic/
  FMCW_LiDAR_Basic_Jetson_Source/
  FMCW_LiDAR_Basic_Jetson_Source.zip
```

ZIP은 `FMCW_LiDAR_Basic_Jetson_Source/` 한 폴더로 풀린다. 이 폴더에서 다음 검사를 먼저 실행하고 그 뒤 설정 파일을 수정한다.

```bash
sha256sum -c SOURCE_MANIFEST.sha256
```

이 번들은 최신 작업 소스이며, 네이티브 ARM64 실행 파일은 포함하지 않는다.
`SOURCE_REVISION.txt`의 `-dirty`는 아직 커밋되지 않은 수정까지 포함한 상태를 뜻한다.

경로에는 공백이 없어도 되고 있어도 된다. 빌드 결과가 소스 폴더 아래 `build`에
생성되므로 최소 10 GB 이상의 여유 공간을 권장한다.

## 3. 기본 개발 패키지

JetPack에 맞는 CUDA는 NVIDIA JetPack 방식으로 설치한다. 일반 Ubuntu 패키지는
다음과 같이 준비할 수 있다.

```bash
sudo apt update
sudo apt install -y \
  build-essential ninja-build pkg-config \
  qt6-base-dev libqt6opengl6-dev libgl1-mesa-dev \
  libglvnd-dev
```

프로젝트는 CMake 3.18 이상을 요구한다. Jetson의 기본 CMake가 더 오래됐다면
JetPack/Ubuntu 버전에 맞는 새 CMake를 먼저 설치한다.

CUDA와 cuFFT는 반드시 JetPack에 포함된 버전을 사용한다. `nvcc` 또는
`libcufft.so`가 없으면 빌드 스크립트가 즉시 중단된다.

cuFFT 검사는 Jetson 표준 위치인
`/usr/local/cuda/targets/aarch64-linux/lib/libcufft.so`와
`/usr/local/cuda/lib64/libcufft.so`를 먼저 확인하고, 이후 심볼릭 링크를 따라가는
`find -L /usr/local/cuda` 검색을 사용한다. 성공 시 감지된 실제 경로를 출력한다.
`set -Eeuo pipefail`에서 SIGPIPE로 결과가 흔들리지 않도록 의존성 판정에는
`producer | grep -q` 형식을 사용하지 않는다.

## 4. AlazarTech 준비

실제 ATS 보드를 사용할 경우 현재 JetPack kernel과 맞는 AlazarTech ARM64 driver와
Linux SDK를 설치한다. 기본 탐색 위치는 다음과 같다.

```text
/usr/local/AlazarTech/include/AlazarApi.h
/usr/local/AlazarTech/lib/libATSApi.so
```

SDK 위치가 다르면 `deploy/jetson/jetson.env`의
`FMCW_JETSON_ALAZAR_SDK_ROOT`를 수정한다. SDK가 아직 없다면 최초 UI/Simulator
빌드에서 `FMCW_JETSON_WITH_ALAZAR=OFF`로 설정할 수 있다.

## 5. 빌드 설정

`deploy/jetson/jetson.env` 한 파일만 수정한다.

- `FMCW_JETSON_WITH_ALAZAR`: 실제 지원 ATS adapter
- `FMCW_JETSON_ALAZAR_SDK_ROOT`: ARM64 SDK 위치
- `FMCW_JETSON_CUDA_ARCHITECTURES`: 기본값 `87` (현재 AGX Orin 설정); 다른 장치에서는 `auto` 또는 해당 숫자로 수정
- `FMCW_JETSON_QT_ROOT`: system Qt 6.2 이상이 아닐 때 Qt CMake prefix

Jetson 빌드는 `FMCW_WITH_FFTW=OFF`, `FMCW_WITH_CUDA=ON`,
`FMCW_REQUIRE_CUDA=ON`으로 고정된다. UI에도 `CUDA cuFFT`만 표시된다.

## 6. 빌드

소스 폴더에서 다음 한 줄을 실행한다.

```bash
bash deploy/jetson/build.sh
```

의존성 검사를 반복 확인하고 clean build를 수행하려면 다음 순서로 실행한다.

```bash
for i in {1..20}; do
  bash deploy/jetson/check_dependencies.sh || exit 1
done

rm -rf build/jetson-release
bash deploy/jetson/build.sh
```

Alazar SDK header와 `libATSApi.so`가 감지되었지만 device node가 없을 때 표시되는
경고는 CUDA/cuFFT 오류가 아니다. 이 항목은 warning으로 유지되며 빌드를 중단하지 않는다.

스크립트는 다음을 순서대로 수행한다.

1. ARM64, CMake, Ninja, Qt 6.2 이상, CUDA/cuFFT, Alazar SDK 점검
2. `Release` 구성
3. Jetson 실행 파일 빌드
4. CTest 실행
5. Qt smoke test
6. 실행 패키지 생성

## 7. 실행

빌드가 끝나면 Jetson 데스크톱 터미널에서 실행한다.

```bash
bash build/package/Jetson-Basic/run.sh
```

실행 패키지는 다음 위치에 생성된다.

```text
build/package/Jetson-Basic
```

`runtime_dependencies.txt`에서 `not found`가 없어야 한다. MCU와 EDFA serial port를
사용하려면 로그인 사용자를 해당 장치 권한 그룹에 추가해야 할 수 있다.

```bash
sudo usermod -aG dialout "$USER"
```

그룹 변경은 로그아웃 후 다시 로그인해야 반영된다.

AGX Orin에서는 MCU를 J30 40핀 헤더의 UART1에 직접 연결한다. 물리 핀 8은
Jetson TX이므로 MCU RX에, 핀 10은 Jetson RX이므로 MCU TX에 연결하고 GND를
공통으로 연결한다. GUI에는 이 포트가
`Jetson 40-pin UART (pins 8/10) | /dev/ttyTHS0`으로 표시된다. EDFA는 별도의
USB-FTDI 장치(`/dev/ttyUSB*`)를 선택해야 하며 MCU와 같은 포트를 선택하면
설정 검증이 Apply와 Connect를 차단한다. UART 장치가 보이지 않으면 Jetson-IO로
J30 UART1 기능을 활성화한 뒤 재부팅한다. `check_dependencies.sh`는
`FMCW_JETSON_MCU_UART`의 존재 여부와 현재 사용자의 읽기/쓰기 권한을 경고로
진단하며, 선택 장치가 없어도 빌드는 중단하지 않는다.

## 8. 성능 검증용 최대 클럭 고정

일반 UI 확인에는 최대 클럭 고정이 필요하지 않다. 실제 ATS DMA, CUDA/cuFFT,
NVMe 장시간 성능을 검증할 때만 충분한 전원과 냉각을 준비한 뒤 적용한다.
`build.sh`와 `run.sh`는 시스템 전력 모드를 임의로 변경하지 않는다.

먼저 현재 전력 모드와 클럭 상태를 확인하고, 나중에 복원할 전력 모드 ID를
기록한다.

```bash
sudo nvpmodel -q --verbose
sudo jetson_clocks --show
```

이 프로젝트의 AGX Orin 기준 mode ID `0`은 MAXN profile이다. 다른 Jetson
모델이나 custom `nvpmodel.conf`를 사용한다면 장치에 정의된 mode ID를 먼저
확인해야 한다. MAXN으로 전환한 뒤 CPU, GPU와 EMC 클럭을 해당 전력 모드에서
허용하는 최대값으로 고정한다.

```bash
sudo nvpmodel -m 0
sudo jetson_clocks

sudo nvpmodel -q --verbose
sudo jetson_clocks --show
```

성능 측정 중에는 별도 터미널에서 온도, 사용률, 클럭과 throttling 여부를
계속 확인한다.

```bash
tegrastats --interval 1000
```

필요하면 테스트 중 팬을 최대로 고정할 수 있다. 소음이 커지므로 장시간
일반 운용의 기본값으로 사용하지 않는다.

```bash
sudo jetson_clocks --fan
```

`jetson_clocks` 실행 후에는 같은 부팅 세션에서 `nvpmodel` mode를 변경할 수
없다. 검증이 끝나면 먼저 재부팅하고, 다시 접속한 뒤 앞에서 기록한 전력
모드 ID로 복원한다. 예를 들어 기존 모드가 `2`였다면 다음 순서로 실행한다.

```bash
sudo reboot

# 재부팅 후 다시 접속
sudo nvpmodel -m 2
sudo nvpmodel -q --verbose
```

mode 변경 과정에서 재부팅을 요구하면 안내에 따라 한 번 더 재부팅한다.
`nvpmodel` mode는 전원 재인가 후에도 유지되지만 `jetson_clocks` 고정은 재부팅
후 해제되므로, 성능 acceptance를 다시 시작할 때마다 상태를 확인하고
적용한다. MAXN은 제한 없는 실험용 mode이며 최고 지속 성능을 보장하지 않는다.
전력 또는 온도 한계를 넘으면 하드웨어 throttling이 동작할 수 있으므로,
측정 결과에는 `nvpmodel -q --verbose`, `jetson_clocks --show`와 `tegrastats`
로그를 함께 남긴다.

NVIDIA 공식 절차는 [Jetson Orin Platform Power and Performance](https://docs.nvidia.com/jetson/archives/r36.4/DeveloperGuide/SD/PlatformPowerAndPerformance/JetsonOrinNanoSeriesJetsonOrinNxSeriesAndJetsonAgxOrinSeries.html)를 기준으로 한다.

## 9. 최초 검증 순서

1. `Simulator + CUDA`로 Qt UI와 CUDA backend 확인
2. System 1 / Board 1에서 자동 감지된 ATS 모델과 driver/device node 확인
3. `AlazarTech ATS + CUDA`로 짧은 DMA 확인
4. 4992 sample x 998 record, 200 Hz 조건의 batch 처리 확인
5. MCU/EDFA를 하나씩 활성화
6. NVMe raw 저장과 장시간 성능 검증

Jetson에서 생성된 `BUILD_INFO.txt`, `BUILD_FEATURES.txt`, `BUILD_SOURCES.sha256`, `runtime_dependencies.txt`, `SHA256SUMS`, CTest
출력을 Windows 프로젝트로 다시 가져오면 다음 하드웨어 검증에 사용할 수 있다.

## 10. v2 검토 반영

공통 소스에 R1~R10 수정이 포함된다. 현재 규약은 `docs/design/runtime_contract_v2.md`, 검증 범위는 `docs/archive/v2_review_completion.md`를 참조한다. `BUILD_FEATURES.txt`에서 ATS/CUDA 실제 활성 여부와 source revision/dirty 상태를 확인한다. CUDA 전용에서도 realtime probe, processing history, storage parity, 실제 Qt runtime 테스트가 등록된다. FFTW 전용 시험 두 개는 의도적으로 제외된다.

`package.sh`는 기존 runtime 폴더가 있으면 `build/package_archive/<UTC 날짜>/Jetson-Basic-<시각>-<pid>/`로 보존한다. 기존 profile/raw 데이터는 이 백업에 남으며 새 package의 설정으로 자동 병합하지 않는다. 실행 확인 후 필요한 profile을 GUI에서 불러온다. Runtime 의존성이 누락된 경우 packaging은 실패하며 성공으로 표시하지 않는다.

기본 제품 표기와 CUDA ON / FFTW OFF / CenterPoint OFF를 확인한 빌드만 패키징한다.
SSH처럼 화면 세션이 없는 환경의 CTest·smoke test에는 Qt offscreen 설정을 사용한다.
실제 OpenGL 화면을 요구하는 테스트가 skip되면, Jetson 데스크톱에서 다시 검증한다.
이 Windows 작업에서 확인한 것은 배포 스크립트와 소스 번들이다. 실제 Jetson의 ARM64 빌드·실행·DMA·MCU/EDFA 동작은 별도로 검증해야 한다.

Raw 기록을 이동할 때 `.raw.*.bin`뿐 아니라 `.setup.yaml`, `.raw.json`, waveform, `.processing` 폴더도 함께 이동한다. **Recorded processing**은 실제 처리 revision 경계를 복원하고, 끄면 운용자 설정으로 재처리한다.
