#Requires -Version 5.1
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
if ($PSVersionTable.PSEdition -ne 'Desktop') { throw 'Windows PowerShell 5.1 verwenden.' }
$name = 'M2NewClassic.PMLShellExtension'
$publisher = 'CN=M2NewClassic, OID.2.25.311729368913984317654407730594956997722=1'
$package = Get-AppxPackage -Name $name | Where-Object Publisher -eq $publisher
if (!$package) { Write-Host 'PML-Erweiterung ist fuer diesen Benutzer nicht installiert.'; return }
Remove-AppxPackage -Package $package.PackageFullName
if (Get-AppxPackage -Name $name | Where-Object Publisher -eq $publisher) {
    throw 'Paket ist noch registriert.'
}
Write-Host 'PML-Erweiterung entfernt. Bei Bedarf ab- und wieder anmelden.'
