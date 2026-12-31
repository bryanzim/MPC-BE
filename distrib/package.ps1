# Build Inno Setup 7 installers and zip packages for the four CMake Release variants.

[CmdletBinding()]
param(
    [string]$InnoSetup = 'C:\Inno Setup 7\ISCC.exe',
    [string]$OutputDir = ''
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not $OutputDir) {
    $OutputDir = Join-Path $root 'dist'
}

function Get-DefineValue([string]$path, [string]$name) {
    $line = Select-String -Path $path -Pattern ("^\s*#define\s+{0}\s+(.+)$" -f [regex]::Escape($name)) | Select-Object -First 1
    if (-not $line) {
        throw "Unable to read $name from $path"
    }
    return $line.Matches[0].Groups[1].Value.Trim().Trim('"')
}

function Copy-Required([string]$source, [string]$destination) {
    if (-not (Test-Path $source)) {
        throw "Missing required file: $source"
    }
    $destDir = Split-Path -Parent $destination
    if ($destDir -and -not (Test-Path $destDir)) {
        New-Item -ItemType Directory -Force -Path $destDir | Out-Null
    }
    Copy-Item -Force $source $destination
}

function Copy-Optional([string]$source, [string]$destination) {
    if (Test-Path $source) {
        Copy-Required $source $destination
    }
}

if (-not (Test-Path $InnoSetup)) {
    throw "Inno Setup 7 compiler was not found at $InnoSetup"
}

$major = Get-DefineValue (Join-Path $root 'include\Version.h') 'MPC_VERSION_MAJOR'
$minor = Get-DefineValue (Join-Path $root 'include\Version.h') 'MPC_VERSION_MINOR'
$patch = Get-DefineValue (Join-Path $root 'include\Version.h') 'MPC_VERSION_PATCH'
$revisionPath = Join-Path $root 'revision.h'
$revision = '0'
if (Test-Path $revisionPath) {
    $revision = Get-DefineValue $revisionPath 'REV_NUM'
}
$version = "$major.$minor.$patch.$revision"

$variants = @(
    @{ Preset = 'msvc-win32'; Compiler = 'msvc'; Arch = 'x86'; Exe = 'mpc-be.exe'; ShellExt = 'MPCBEShellExt.dll'; Manifest = 'mpc-be.VisualElementsManifest.xml'; Dx = 'x86'; Mfx = 'libmfxsw32.dll'; Renderer = 'MpcVideoRenderer.ax'; Script = 'MpcScriptSource.ax'; Image = 'MpcImageSource.ax' }
    @{ Preset = 'msvc-x64'; Compiler = 'msvc'; Arch = 'x64'; Exe = 'mpc-be64.exe'; ShellExt = 'MPCBEShellExt64.dll'; Manifest = 'mpc-be64.VisualElementsManifest.xml'; Dx = 'x64'; Mfx = 'libmfxsw64.dll'; Renderer = 'MpcVideoRenderer64.ax'; Script = 'MpcScriptSource64.ax'; Image = 'MpcImageSource64.ax' }
    @{ Preset = 'clang-win32'; Compiler = 'clang'; Arch = 'x86'; Exe = 'mpc-be.exe'; ShellExt = 'MPCBEShellExt.dll'; Manifest = 'mpc-be.VisualElementsManifest.xml'; Dx = 'x86'; Mfx = 'libmfxsw32.dll'; Renderer = 'MpcVideoRenderer.ax'; Script = 'MpcScriptSource.ax'; Image = 'MpcImageSource.ax' }
    @{ Preset = 'clang-x64'; Compiler = 'clang'; Arch = 'x64'; Exe = 'mpc-be64.exe'; ShellExt = 'MPCBEShellExt64.dll'; Manifest = 'mpc-be64.VisualElementsManifest.xml'; Dx = 'x64'; Mfx = 'libmfxsw64.dll'; Renderer = 'MpcVideoRenderer64.ax'; Script = 'MpcScriptSource64.ax'; Image = 'MpcImageSource64.ax' }
)

New-Item -ItemType Directory -Force -Path $OutputDir | Out-Null
$stageRoot = Join-Path $root 'build\package-stage'
if (Test-Path $stageRoot) {
    Remove-Item -Recurse -Force $stageRoot
}

Add-Type -AssemblyName System.IO.Compression.FileSystem

foreach ($variant in $variants) {
    $binDir = Join-Path $root ("build\{0}\bin\Release" -f $variant.Preset)
    $exePath = Join-Path $binDir $variant.Exe
    if (-not (Test-Path $exePath)) {
        throw "Missing $($variant.Preset) player: $exePath"
    }

    $packageName = "MPC-BE.$version.$($variant.Compiler).$($variant.Arch)"
    $stageDir = Join-Path $stageRoot $packageName
    New-Item -ItemType Directory -Force -Path $stageDir | Out-Null
    New-Item -ItemType Directory -Force -Path (Join-Path $stageDir 'Shaders') | Out-Null
    New-Item -ItemType Directory -Force -Path (Join-Path $stageDir 'Shaders11') | Out-Null

    Copy-Required $exePath (Join-Path $stageDir $variant.Exe)
    Copy-Optional (Join-Path $binDir 'mpciconlib.dll') (Join-Path $stageDir 'mpciconlib.dll')
    Copy-Optional (Join-Path $binDir $variant.ShellExt) (Join-Path $stageDir $variant.ShellExt)
    $langDir = Join-Path $binDir 'Lang'
    if (Test-Path $langDir) {
        Copy-Item -Recurse -Force $langDir (Join-Path $stageDir 'Lang')
    }

    Copy-Required (Join-Path $root "distrib\MPC_components\DirectX\$($variant.Dx)\d3dcompiler_47.dll") (Join-Path $stageDir 'd3dcompiler_47.dll')
    Copy-Required (Join-Path $root "distrib\MPC_components\DirectX\$($variant.Dx)\d3dx9_43.dll") (Join-Path $stageDir 'd3dx9_43.dll')
    Copy-Required (Join-Path $root "distrib\MPC_components\IntelMediaSDK\$($variant.Mfx)") (Join-Path $stageDir $variant.Mfx)
    New-Item -ItemType Directory -Force -Path (Join-Path $stageDir 'Filters') | Out-Null
    Copy-Required (Join-Path $root "distrib\MPC_components\MpcVideoRenderer\$($variant.Renderer)") (Join-Path $stageDir "Filters\$($variant.Renderer)")
    Copy-Required (Join-Path $root "distrib\MPC_components\MpcScriptSource\$($variant.Script)") (Join-Path $stageDir "Filters\$($variant.Script)")
    Copy-Required (Join-Path $root "distrib\MPC_components\MpcImageSource\$($variant.Image)") (Join-Path $stageDir "Filters\$($variant.Image)")
    Copy-Item -Force (Join-Path $root 'distrib\Shaders\*.hlsl') (Join-Path $stageDir 'Shaders')
    Copy-Item -Force (Join-Path $root 'distrib\Shaders11\*.hlsl') (Join-Path $stageDir 'Shaders11')
    Copy-Item -Force (Join-Path $root 'distrib\VisualElements\*.png') $stageDir
    Copy-Required (Join-Path $root "distrib\VisualElements\$($variant.Manifest)") (Join-Path $stageDir $variant.Manifest)
    Copy-Required (Join-Path $root 'LICENSE.txt') (Join-Path $stageDir 'LICENSE.txt')
    Copy-Required (Join-Path $root 'docs\Authors.txt') (Join-Path $stageDir 'Authors.txt')
    Copy-Required (Join-Path $root 'docs\Authors mpc-hc team.txt') (Join-Path $stageDir 'Authors mpc-hc team.txt')
    Copy-Required (Join-Path $root 'docs\Changelog.txt') (Join-Path $stageDir 'Changelog.txt')
    Copy-Required (Join-Path $root 'docs\Changelog.Rus.txt') (Join-Path $stageDir 'Changelog.Rus.txt')
    Copy-Required (Join-Path $root 'docs\README.md') (Join-Path $stageDir 'Readme.md')

    $zipPath = Join-Path $OutputDir "$packageName.zip"
    if (Test-Path $zipPath) {
        Remove-Item -Force $zipPath
    }
    [System.IO.Compression.ZipFile]::CreateFromDirectory($stageDir, $zipPath, [System.IO.Compression.CompressionLevel]::Optimal, $true)
    Write-Output "Created $zipPath"

    $binDirDefine = ($binDir -replace '\\', '/')
    $iss = Join-Path $root 'distrib\mpc-be_setup7.iss'
    & $InnoSetup --quiet --output-dir="$OutputDir" --define="Arch=$($variant.Arch)" --define="Compiler=$($variant.Compiler)" --define="BinDir=$binDirDefine" --define="AppVersion=$version" $iss
    if ($LASTEXITCODE -ne 0) {
        throw "Inno Setup failed for $packageName with exit code $LASTEXITCODE"
    }
    $setupPath = Join-Path $OutputDir "$packageName.exe"
    if (-not (Test-Path $setupPath)) {
        throw "Installer was not created: $setupPath"
    }
    Write-Output "Created $setupPath"
}

Remove-Item -Recurse -Force $stageRoot
Write-Output "Packages are in $OutputDir"
