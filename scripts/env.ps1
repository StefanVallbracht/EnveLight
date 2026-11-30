# Source this file to use the portable Git and CMake bundled with the project.
#   . .\scripts\env.ps1

$repoRoot = Split-Path -Parent $PSScriptRoot
$toolsRoot = Join-Path $repoRoot '_tools'

if (-not (Test-Path (Join-Path $toolsRoot 'git\cmd\git.exe')))
{
    # The portable toolchain can also live next to the repository.
    $toolsRoot = Join-Path (Split-Path -Parent $repoRoot) '_tools'
}

$env:PATH = @(
    (Join-Path $toolsRoot 'git\cmd'),
    (Join-Path $toolsRoot 'git\bin'),
    (Join-Path $toolsRoot 'cmake\bin')
) -join ';' + ';' + $env:PATH

Write-Host "Garage Lights toolchain ready:"
Write-Host "  git  = $(& (Join-Path $toolsRoot 'git\cmd\git.exe') --version)"
Write-Host "  cmake = $(& (Join-Path $toolsRoot 'cmake\bin\cmake.exe') --version | Select-Object -First 1)"
