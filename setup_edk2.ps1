param(
  [string]$Root = (Join-Path (Get-Location) "edk2"),
  [string]$Repo = "https://github.com/tianocore/edk2.git"
)

$ErrorActionPreference = "Stop"

if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
  Write-Error "git not found in PATH."
  exit 1
}

if (-not (Test-Path $Root)) {
  git clone $Repo $Root
}

Push-Location $Root
try {
  git submodule update --init --recursive

  $probeSrc = Join-Path (Get-Location) "..\ProbePkg"
  $probeDst = Join-Path (Get-Location) "ProbePkg"

  if (-not (Test-Path $probeSrc)) {
    Write-Error "ProbePkg not found at $probeSrc"
    exit 1
  }

  if (-not (Test-Path $probeDst)) {
    Copy-Item -Recurse -Force $probeSrc $probeDst
  }

  Write-Host "EDK2 ready at $Root"
  Write-Host "Next: open a VS Developer Command Prompt and run:"
  Write-Host "  edksetup.bat Rebuild"
  Write-Host "  build -p ProbePkg/ProbePkg.dsc -a X64 -b RELEASE"
}
finally {
  Pop-Location
}
