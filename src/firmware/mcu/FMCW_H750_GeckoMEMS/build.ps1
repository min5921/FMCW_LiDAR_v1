param(
    [string]$ToolchainBin = '',
    [ValidateSet('Debug','Release')][string]$Configuration = 'Release',
    [ValidateSet(0,1)][int]$SlowTest = 0
)
$ErrorActionPreference = 'Stop'
if (-not $ToolchainBin) {
    $toolCandidates = @(Get-ChildItem -Path 'C:\ST\STM32CubeIDE_*\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*\tools\bin\arm-none-eabi-gcc.exe' -ErrorAction SilentlyContinue | Sort-Object FullName -Descending)
    if (-not $toolCandidates.Count) { throw 'Pass -ToolchainBin with your Arm GCC bin folder.' }
    $ToolchainBin = Split-Path -Parent $toolCandidates[0].FullName
}
$taskToolRoot = (Resolve-Path -LiteralPath $ToolchainBin).Path
$taskGcc = Join-Path $taskToolRoot 'arm-none-eabi-gcc.exe'
$taskObjcopy = Join-Path $taskToolRoot 'arm-none-eabi-objcopy.exe'
$taskSize = Join-Path $taskToolRoot 'arm-none-eabi-size.exe'
foreach ($taskTool in @($taskGcc,$taskObjcopy,$taskSize)) {
    if (-not (Test-Path -LiteralPath $taskTool)) { throw "Missing tool: $taskTool" }
}
$taskProjectName = 'FMCW_H750_GeckoMEMS'
$taskRoot = $PSScriptRoot
$taskSuffix = if ($SlowTest -eq 1) { "$Configuration-slow" } else { $Configuration }
$taskOut = Join-Path $taskRoot "build/$taskSuffix"
New-Item -ItemType Directory -Path $taskOut -Force | Out-Null
$taskHal = Join-Path $taskRoot 'Drivers/STM32H7xx_HAL_Driver'
$taskCmsis = Join-Path $taskRoot 'Drivers/CMSIS'
$taskDevice = Join-Path $taskCmsis 'Device/ST/STM32H7xx'
$taskFlags = @('-mcpu=cortex-m7','-mthumb','-mfpu=fpv5-d16','-mfloat-abi=hard',
    '-g3','-ffunction-sections','-fdata-sections','-DSTM32H750xx','-DUSE_HAL_DRIVER',
    '-DUSE_PWR_LDO_SUPPLY',"-DBOARD_MEMS_SLOW_TEST=$SlowTest",
    "-I$(Join-Path $taskRoot 'Core/Inc')","-I$(Join-Path $taskHal 'Inc')",
    "-I$(Join-Path $taskHal 'Inc/Legacy')","-I$(Join-Path $taskCmsis 'Include')",
    "-I$(Join-Path $taskDevice 'Include')")
$taskFlags += if ($Configuration -eq 'Debug') { '-Og' } else { '-O2' }
$taskSources = @()
foreach ($taskFolder in @((Join-Path $taskRoot 'Core/Src'),(Join-Path $taskHal 'Src'))) {
    $taskSources += Get-ChildItem -LiteralPath $taskFolder -File -Filter '*.c' | Sort-Object Name | Select-Object -ExpandProperty FullName
}
$taskSources += Join-Path $taskRoot 'Core/Startup/startup_stm32h750vbtx.s'
$taskObjects = @()
$taskIndex = 0
foreach ($taskSource in $taskSources) {
    $taskObject = Join-Path $taskOut ('{0:D2}_{1}.o' -f $taskIndex,[IO.Path]::GetFileNameWithoutExtension($taskSource))
    $taskWarnings = @()
    if ([IO.Path]::GetExtension($taskSource) -eq '.c') {
        $taskWarnings = @('-std=gnu11','-Wall','-Wextra','-Werror')
        if ($taskSource.StartsWith($taskHal,[StringComparison]::OrdinalIgnoreCase)) { $taskWarnings += '-Wno-unused-parameter' }
    }
    & $taskGcc @taskFlags @taskWarnings -c $taskSource -o $taskObject
    if ($LASTEXITCODE -ne 0) { throw "Compile failed: $taskSource" }
    $taskObjects += $taskObject
    $taskIndex++
}
$taskBase = Join-Path $taskOut $taskProjectName
$taskElf = "$taskBase.elf"
$taskLinker = Join-Path $taskRoot 'STM32H750VBTX_FLASH.ld'
& $taskGcc -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard @taskObjects `
    -T $taskLinker --specs=nano.specs --specs=nosys.specs '-Wl,--gc-sections' `
    "-Wl,-Map=$taskBase.map" '-Wl,--print-memory-usage' '-Wl,--fatal-warnings' -o $taskElf
if ($LASTEXITCODE -ne 0) { throw 'Link failed' }
& $taskObjcopy -O binary $taskElf "$taskBase.bin"
if ($LASTEXITCODE -ne 0) { throw 'BIN export failed' }
& $taskObjcopy -O ihex $taskElf "$taskBase.hex"
if ($LASTEXITCODE -ne 0) { throw 'HEX export failed' }
& $taskSize $taskElf
if ($LASTEXITCODE -ne 0) { throw 'Size report failed' }
Write-Output "Built $taskElf"
