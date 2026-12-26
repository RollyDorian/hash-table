param(
    [Parameter(Mandatory)][string]$Iscc,
    [string]$Version = '1.0.0',
    [string]$BuildDir = 'build-installer'
)
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$build = [IO.Path]::GetFullPath($BuildDir)
$payload = Join-Path $build 'payload'
$dist = Join-Path $build 'dist'
$compiler = (Resolve-Path -LiteralPath $Iscc).Path

function Invoke-Checked {
    param([string]$Program, [string[]]$Arguments)
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$Program exited with code $LASTEXITCODE"
    }
}

Invoke-Checked cmake @(
    '-S', $project, '-B', $build, '-G', 'Ninja',
    '-DCMAKE_BUILD_TYPE=Release', '-DCMAKE_TRY_COMPILE_CONFIGURATION=Release',
    '-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded', '-DCMAKE_DISABLE_FIND_PACKAGE_FLTK=ON',
    '-DFLTK_MSVC_RUNTIME_DLL=OFF', '-DFLTK_BUILD_SHARED_LIBS=OFF'
)
Invoke-Checked cmake @('--build', $build, '--parallel')
Invoke-Checked ctest @('--test-dir', $build, '--output-on-failure')
Invoke-Checked cmake @('--install', $build, '--prefix', $payload, '--component', 'CourseRuntime')
Invoke-Checked $compiler @("/DAppVersion=$Version", "/DPayloadDir=$payload", "/DDistDir=$dist",
    (Join-Path $PSScriptRoot 'HashTableCourse.iss'))
Invoke-Checked cpack @('--config', (Join-Path $build 'CPackConfig.cmake'), '-B', $dist,
    '-D', "CPACK_PACKAGE_FILE_NAME=HashTableCourse-$Version-win64")
