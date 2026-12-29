#Requires -Version 5.1
#Requires -RunAsAdministrator
[CmdletBinding()]
param([ValidateSet('Release','Debug')][string]$Configuration = 'Release')
$ErrorActionPreference = 'Stop'
if ($PSVersionTable.PSEdition -ne 'Desktop' -or ![Environment]::Is64BitProcess -or
    [Environment]::OSVersion.Version.Build -lt 22000) {
    throw 'Windows 11 und Windows PowerShell 5.1 (x64) verwenden.'
}
$bin = Join-Path $PSScriptRoot "bin\x64\$Configuration"
$tool = Join-Path ([Environment]::SystemDirectory) 'PackMakerLite.exe'
foreach ($file in @($tool, "$bin\PMLShellExtension.dll", "$bin\PMLRunner.exe")) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Datei fehlt: $file" }
}

$kits = Get-ItemPropertyValue 'HKLM:\SOFTWARE\Microsoft\Windows Kits\Installed Roots' KitsRoot10
$packer = Get-ChildItem -LiteralPath (Join-Path $kits 'bin') -Directory |
    Where-Object { $_.Name -match '^10\.0\.\d+\.0$' -and [version]$_.Name -ge [version]'10.0.22000.0' } |
    Sort-Object { [version]$_.Name } -Descending |
    ForEach-Object { Join-Path $_.FullName 'x64\makeappx.exe' } |
    Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (!$packer) { throw 'MakeAppx.exe fehlt. Windows 11 SDK installieren.' }

[xml]$manifest = Get-Content -LiteralPath "$PSScriptRoot\AppxManifest.xml" -Raw
$identity = $manifest.Package.Identity
$old = Get-AppxPackage -Name $identity.Name | Where-Object Publisher -eq $identity.Publisher
if ($old) {
    $version = [version]$old.Version
    if ($version.Build -ge 65535) { throw 'Versionslimit erreicht. Zuerst Uninstall.ps1 ausfuehren.' }
    $identity.Version = "$($version.Major).$($version.Minor).$($version.Build + 1).0"
}

$work = Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString())
$stage = Join-Path $work 'Package'
$msix = Join-Path $work 'PML.msix'
New-Item -Path $work -ItemType Directory | Out-Null
try {
    New-Item -Path $stage -ItemType Directory | Out-Null
    Copy-Item -LiteralPath "$bin\PMLShellExtension.dll","$bin\PMLRunner.exe" -Destination $stage
    $manifest.Save("$stage\AppxManifest.xml")

    Add-Type -AssemblyName System.Drawing
    $icon = [Drawing.Icon]::ExtractAssociatedIcon($tool)
    if (!$icon) { $icon = [Drawing.SystemIcons]::Application.Clone() }
    try {
        foreach ($size in 44,50,150) {
            $bitmap = [Drawing.Bitmap]::new($size,$size)
            try {
                $graphics = [Drawing.Graphics]::FromImage($bitmap)
                try { $graphics.DrawIcon($icon,[Drawing.Rectangle]::new(0,0,$size,$size)) }
                finally { $graphics.Dispose() }
                $bitmap.Save("$stage\Logo$size.png",[Drawing.Imaging.ImageFormat]::Png)
            } finally { $bitmap.Dispose() }
        }
    } finally { $icon.Dispose() }

    & $packer pack /d $stage /p $msix
    if ($LASTEXITCODE -ne 0) { throw "MakeAppx: $LASTEXITCODE" }
    Add-AppxPackage -Path $msix -AllowUnsigned
    $installed = Get-AppxPackage -Name $identity.Name | Where-Object Publisher -eq $identity.Publisher
    if (!$installed -or [version]$installed.Version -ne [version]$identity.Version) {
        throw 'Paketregistrierung konnte nicht bestaetigt werden.'
    }
    Write-Host "Installiert: $($installed.PackageFullName). Bei Bedarf ab- und wieder anmelden."
} finally {
    $resolved = (Resolve-Path -LiteralPath $work).Path
    if ($resolved -eq $work -and (Split-Path $resolved -Parent) -eq [IO.Path]::GetTempPath().TrimEnd('\')) {
        Remove-Item -LiteralPath $resolved -Recurse -Force
    }
}
