<#  Builds FugueForge.
    .\build.ps1            Release VST3
    .\build.ps1 -Test      build and run the unit tests (and pluginval when it is available)
    .\build.ps1 -Install   copy the plugin to the system VST3 folder (needs administrator rights)
    .\build.ps1 -InstallUser   copy it to %LOCALAPPDATA%\Programs\Common\VST3
    .\build.ps1 -CoreOnly  only the core library, CLI and tests #>
param([switch]$Test, [switch]$Install, [switch]$InstallUser, [switch]$CoreOnly, [string]$Config = 'Release')
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$tool = Join-Path $root '.toolchain'

function Invoke-Native([string]$exe, [string[]]$arguments) {
    & $exe @arguments
    if ($LASTEXITCODE -ne 0) { throw "$exe failed with exit code $LASTEXITCODE" }
}
function Find-Tool([string]$name, [string]$local) {
    if (Test-Path $local) { return $local }
    $c = Get-Command $name -ErrorAction SilentlyContinue
    if ($c) { return $c.Source }
    return $null
}

$cmake = Find-Tool 'cmake' (Join-Path $tool 'py\Scripts\cmake.exe')
$ninja = Find-Tool 'ninja' (Join-Path $tool 'py\Scripts\ninja.exe')
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Get-Command cl -ErrorAction SilentlyContinue)) {
    if (Test-Path "$tool\msvc\setup_x64.bat") { $setup = "$tool\msvc\setup_x64.bat" }
    elseif (Test-Path $vswhere) {
        $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($vs) {
            $setup = "$vs\VC\Auxiliary\Build\vcvars64.bat"
            if (-not $cmake) { $cmake = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" }
            if (-not $ninja) { $ninja = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe" }
        }
    }
    if (-not $setup) { throw 'Компилятор MSVC не найден. Установите Visual Studio 2022 Build Tools (C++), см. README.' }
    cmd /c "`"$setup`" >nul && set" | ForEach-Object { if ($_ -match '^([^=]+)=(.*)$') { Set-Item "env:$($matches[1])" $matches[2] } }
}
if (-not $cmake -or -not (Test-Path $cmake)) { throw 'CMake не найден, см. README.' }
if (-not $ninja -or -not (Test-Path $ninja)) { throw 'Ninja не найден, см. README.' }

# JUCE configures a helper project of its own and looks for Ninja on the PATH.
$env:PATH = "$(Split-Path $ninja);$env:PATH"

$build = Join-Path $root $(if ($CoreOnly) { 'build-core' } else { 'build' })
$cfg = @('-S', $root, '-B', $build, '-G', 'Ninja', "-DCMAKE_BUILD_TYPE=$Config", "-DCMAKE_MAKE_PROGRAM=$ninja",
         '-DCMAKE_C_COMPILER=cl', '-DCMAKE_CXX_COMPILER=cl',
         "-DFUGUE_BUILD_PLUGIN=$(if ($CoreOnly) { 'OFF' } else { 'ON' })",
         "-DFUGUE_BUILD_TESTS=$(if ($Test -or $CoreOnly) { 'ON' } else { 'OFF' })")
if (Test-Path "$tool\JUCE\CMakeLists.txt") { $cfg += "-DFUGUE_JUCE_DIR=$tool\JUCE" }
Invoke-Native $cmake $cfg
Invoke-Native $cmake @('--build', $build)

$vst = Join-Path $build "plugin\FugueForge_artefacts\$Config\VST3\FugueForge.vst3"
if ($Test) {
    Invoke-Native (Join-Path (Split-Path $cmake) 'ctest.exe') @('--test-dir', $build, '--output-on-failure', '-j', "$env:NUMBER_OF_PROCESSORS")
    $pv = Join-Path $tool 'pluginval\pluginval.exe'
    if (-not $CoreOnly -and (Test-Path $pv)) {
        $p = Start-Process $pv -ArgumentList '--strictness-level', '10', '--validate-in-process', '--validate', "`"$vst`"" -NoNewWindow -Wait -PassThru
        if ($p.ExitCode -ne 0) { throw 'pluginval: проверка не пройдена' }
    }
}
if ($Install -or $InstallUser) {
    $dest = if ($Install) { "$env:CommonProgramFiles\VST3" } else { "$env:LOCALAPPDATA\Programs\Common\VST3" }
    New-Item -ItemType Directory -Force $dest | Out-Null
    try { Copy-Item $vst $dest -Recurse -Force } catch { throw "Не удалось скопировать в $dest. Закройте Ableton и запустите PowerShell от имени администратора. $_" }
    Write-Host "Установлено: $dest\FugueForge.vst3"
}
if (-not $CoreOnly) {
    # A stable folder that can be given to Live as its custom VST3 folder, no administrator rights needed.
    New-Item -ItemType Directory -Force "$root\dist\VST3" | Out-Null
    # A running host locks the DLL against overwriting but not against renaming: set the old copy aside.
    $old = "$root\dist\VST3\FugueForge.vst3\Contents\x86_64-win\FugueForge.vst3"
    if (Test-Path $old) {
        try { [IO.File]::Open($old, 'Open', 'ReadWrite', 'None').Dispose() }
        catch {
            Move-Item $old "$build\FugueForge-previous-$(Get-Date -Format yyyyMMddHHmmss).vst3"
            Write-Host 'Плагин сейчас открыт в Live: перезапустите Live, чтобы загрузилась новая версия.'
        }
    }
    try { Copy-Item $vst "$root\dist\VST3" -Recurse -Force } catch { throw "Не удалось обновить dist\VST3: закройте Ableton. $_" }
    try {
        New-Item -ItemType Directory -Force "$root\dist\Standalone" | Out-Null
        Copy-Item (Join-Path $build "plugin\FugueForge_artefacts\$Config\Standalone\FugueForge.exe") "$root\dist\Standalone" -Force
    } catch { throw "Не удалось обновить dist\Standalone: закройте программу FugueForge. $_" }
    Write-Host "Готово: $root\dist\VST3\FugueForge.vst3 и $root\dist\Standalone\FugueForge.exe"
}
