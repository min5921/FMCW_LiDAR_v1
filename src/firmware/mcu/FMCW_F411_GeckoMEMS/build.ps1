param(
    [Parameter(Mandatory=$true)][string]$ToolchainBin,
    [ValidateSet(0,1)][int]$SlowTest = 0
)
$ErrorActionPreference = 'Stop'
$taskBin = (Resolve-Path -LiteralPath $ToolchainBin).Path
$taskOut = Join-Path $PSScriptRoot 'build/arm'
if ($SlowTest -eq 0) { $taskOut = Join-Path $PSScriptRoot 'build/arm-fast' }
New-Item -ItemType Directory -Force -Path $taskOut | Out-Null
$taskGcc = Join-Path $taskBin 'arm-none-eabi-gcc.exe'
$taskObjcopy = Join-Path $taskBin 'arm-none-eabi-objcopy.exe'
$taskSize = Join-Path $taskBin 'arm-none-eabi-size.exe'
foreach ($taskTool in @($taskGcc, $taskObjcopy, $taskSize)) {
    if (-not (Test-Path -LiteralPath $taskTool)) { throw "Missing tool: $taskTool" }
}
$taskHal = Join-Path $PSScriptRoot 'Drivers/STM32F4xx_HAL_Driver'
$taskCmsis = Join-Path $PSScriptRoot 'Drivers/CMSIS'
$taskDevice = Join-Path $taskCmsis 'Device/ST/STM32F4xx'
# CubeMX copies just the required HAL modules; use the same project sources as CubeIDE.
$taskSources = @()
foreach ($taskFolder in @((Join-Path $PSScriptRoot 'Core/Src'), (Join-Path $taskHal 'Src'))) {
    $taskSources += Get-ChildItem -LiteralPath $taskFolder -Filter '*.c' -File |
        Sort-Object Name | Select-Object -ExpandProperty FullName
}
$taskSources += Join-Path $PSScriptRoot 'Core/Startup/startup_stm32f411ceux.s'
$taskFlags = @('-mcpu=cortex-m4','-mthumb','-mfpu=fpv4-sp-d16','-mfloat-abi=hard',
    '-O2','-g3','-ffunction-sections','-fdata-sections','-DSTM32F411xE','-DUSE_HAL_DRIVER',
    '-DHSE_VALUE=25000000U',"-DBOARD_MEMS_SLOW_TEST=$SlowTest","-I$(Join-Path $PSScriptRoot 'Core/Inc')",
    "-I$(Join-Path $taskHal 'Inc')","-I$(Join-Path $taskCmsis 'Include')",
    "-I$(Join-Path $taskDevice 'Include')")
$taskObjects = @()
$taskIndex = 0
foreach ($taskSource in $taskSources) {
    if (-not (Test-Path -LiteralPath $taskSource)) { throw "Missing SDK/source: $taskSource" }
    $taskObject = Join-Path $taskOut ("{0:D2}_{1}.o" -f $taskIndex,[IO.Path]::GetFileNameWithoutExtension($taskSource))
    $taskLanguageFlags = @()
    if ([IO.Path]::GetExtension($taskSource) -eq '.c') {
        $taskLanguageFlags = @('-std=c11','-Wall','-Wextra','-Werror')
        # ST F4 HAL has unused bank arguments on single-bank devices.
        if ($taskSource.StartsWith($taskHal, [StringComparison]::OrdinalIgnoreCase)) {
            $taskLanguageFlags += '-Wno-unused-parameter'
        }
    }
    & $taskGcc @taskFlags @taskLanguageFlags -c $taskSource -o $taskObject
    if ($LASTEXITCODE -ne 0) { throw "Compilation failed: $taskSource" }
    $taskObjects += $taskObject
    $taskIndex++
}
$taskElf = Join-Path $taskOut 'FMCW_F411_GeckoMEMS.elf'
$taskMap = Join-Path $taskOut 'FMCW_F411_GeckoMEMS.map'
$taskLinker = Join-Path $PSScriptRoot 'STM32F411CEUX_FLASH.ld'
& $taskGcc -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard @taskObjects `
    -T $taskLinker --specs=nano.specs --specs=nosys.specs '-Wl,--gc-sections' `
    "-Wl,-Map=$taskMap" '-Wl,--print-memory-usage' '-Wl,--fatal-warnings' -o $taskElf
if ($LASTEXITCODE -ne 0) { throw 'Link failed' }
& $taskObjcopy -O binary $taskElf (Join-Path $taskOut 'FMCW_F411_GeckoMEMS.bin')
if ($LASTEXITCODE -ne 0) { throw 'BIN export failed' }
& $taskObjcopy -O ihex $taskElf (Join-Path $taskOut 'FMCW_F411_GeckoMEMS.hex')
if ($LASTEXITCODE -ne 0) { throw 'HEX export failed' }
& $taskSize $taskElf
if ($LASTEXITCODE -ne 0) { throw 'Size report failed' }
Write-Output "Built $taskElf"

