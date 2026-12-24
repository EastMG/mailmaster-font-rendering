#requires -Version 7.0
<#
Developer/local-install helper for MailMaster Font Rendering in Windhawk 1.7.3+.
Official catalog distribution is through Windhawk's mod browser after upstream review;
this helper is only for a locally built/release ZIP when the mod is not listed yet.

Current mod id: local@mailmaster-font-rendering
This release also migrates the previous local id: local@mailmaster-font-hook
It manages only those two named local mod entries and their files under
C:\ProgramData\Windhawk\Engine\Mods\32 and C:\ProgramData\Windhawk\ModsSource.
Close MailMaster before -Apply.
#>
[CmdletBinding()]
param([switch]$Apply,[switch]$Uninstall)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
$ModId = 'local@mailmaster-font-rendering'
$LegacyModId = 'local@mailmaster-font-hook'
$DllName = 'local@mailmaster-font-rendering_1.1.1_240004.dll'
$SourceDll = Join-Path $Here $DllName
$SourceCodeName = 'mailmaster-font-rendering.wh.cpp'
$SourceCode = Join-Path $Here $SourceCodeName
$WindhawkData = 'C:\ProgramData\Windhawk'
$TargetDir = Join-Path $WindhawkData 'Engine\Mods\32'
$TargetDll = Join-Path $TargetDir $DllName
$ModsSourceDir = Join-Path $WindhawkData 'ModsSource'
$TargetSource = Join-Path $ModsSourceDir ($ModId + '.wh.cpp')
$LegacySource = Join-Path $ModsSourceDir ($LegacyModId + '.wh.cpp')
$RegSubKey = 'SOFTWARE\Windhawk\Engine\Mods\' + $ModId
$LegacyRegSubKey = 'SOFTWARE\Windhawk\Engine\Mods\' + $LegacyModId
$RegPsPath = 'HKLM:\' + $RegSubKey
$LegacyRegPsPath = 'HKLM:\' + $LegacyRegSubKey
$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
$runningMail = @(Get-Process -Name mailmaster -ErrorAction SilentlyContinue)
Write-Output "Mode=$(if($Uninstall){'Uninstall'}else{'Install'}) Preview=$( -not $Apply) Administrator=$isAdmin MailMasterProcesses=$($runningMail.Count)"
Write-Output "Windhawk service: $((Get-Service -Name Windhawk -ErrorAction SilentlyContinue).Status)"
Write-Output "Config key: $RegPsPath"
Write-Output "Legacy key migrated/removed if present: $LegacyRegPsPath"
Write-Output "DLL: $SourceDll -> $TargetDll"
Write-Output "Source for Windhawk details/editor: $SourceCode -> $TargetSource"

function Remove-KnownLocalMod {
    param([string]$SubKey)
    $opened = [Microsoft.Win32.Registry]::LocalMachine.OpenSubKey($SubKey, $true)
    if ($null -eq $opened) { return $false }
    try {
        $opened.DeleteSubKeyTree('Settings', $false)
    } finally {
        $opened.Dispose()
    }
    [Microsoft.Win32.Registry]::LocalMachine.DeleteSubKeyTree($SubKey, $false)
    return $true
}

if ($Uninstall) {
    Write-Output 'Actions: remove the current local mod and any legacy local@mailmaster-font-hook entry from Windhawk storage only.'
    if (-not $Apply) { Write-Output 'PREVIEW ONLY. Nothing changed. Add -Apply in elevated PowerShell 7.'; exit 0 }
    if (-not $isAdmin) { throw '需要管理员权限来修改 HKLM 和 Windhawk Mods 目录。未做任何更改。' }
    if ($runningMail.Count -gt 0) { throw '请先完全退出邮箱大师（包括托盘），再卸载/迁移本地 hook。未做任何更改。' }
    foreach ($subKey in @($RegSubKey, $LegacyRegSubKey)) {
        if (Remove-KnownLocalMod -SubKey $subKey) { Write-Output "Removed registry key: $subKey" }
        else { Write-Output "Registry key already absent: $subKey" }
    }
    $knownFiles = @()
    $knownFiles += Get-ChildItem -LiteralPath $TargetDir -Filter 'local@mailmaster-font-rendering_*.dll' -File -ErrorAction SilentlyContinue
    $knownFiles += Get-ChildItem -LiteralPath $TargetDir -Filter 'local@mailmaster-font-hook_*.dll' -File -ErrorAction SilentlyContinue
    foreach ($component in $knownFiles) {
        try { Remove-Item -LiteralPath $component.FullName -Force; Write-Output "Removed DLL: $($component.Name)" }
        catch { Write-Output "Could not remove loaded DLL: $($component.FullName)" }
    }
    foreach ($sourceFile in @($TargetSource, $LegacySource)) {
        if (Test-Path -LiteralPath $sourceFile -PathType Leaf) { Remove-Item -LiteralPath $sourceFile -Force; Write-Output "Removed ModsSource: $(Split-Path -Leaf $sourceFile)" }
    }
    Write-Output 'UNINSTALL COMPLETE. MailMaster files were never changed by this local mod.'
    exit 0
}

if (-not (Test-Path -LiteralPath $SourceDll -PathType Leaf)) { throw "Missing compiled mod DLL: $SourceDll" }
if (-not (Test-Path -LiteralPath $SourceCode -PathType Leaf)) { throw "Missing mod source for Windhawk UI: $SourceCode" }
if (-not (Test-Path -LiteralPath 'C:\Program Files\Windhawk\Engine\1.7.3\32\windhawk.dll')) { throw 'Windhawk 1.7.3 engine not found in expected location.' }
if (-not $Apply) { Write-Output 'PREVIEW ONLY. Nothing changed. Close MailMaster, then add -Apply in elevated PowerShell 7 to install/migrate.'; exit 0 }
if (-not $isAdmin) { throw '需要管理员权限来写 HKLM 和 ProgramData\Windhawk。未做任何更改。' }
if ($runningMail.Count -gt 0) { throw '请先完全退出邮箱大师（包括托盘），再安装/迁移本地 hook。未做任何更改。' }
New-Item -ItemType Directory -Path $TargetDir -Force | Out-Null
Copy-Item -LiteralPath $SourceDll -Destination $TargetDll -Force
$copiedHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $TargetDll).Hash
$expected = (Get-FileHash -Algorithm SHA256 -LiteralPath $SourceDll).Hash
if ($copiedHash -ne $expected) { throw 'DLL copy verification failed.' }
New-Item -ItemType Directory -Path $ModsSourceDir -Force | Out-Null
Copy-Item -LiteralPath $SourceCode -Destination $TargetSource -Force
$copiedSourceHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $TargetSource).Hash
if ($copiedSourceHash -ne (Get-FileHash -Algorithm SHA256 -LiteralPath $SourceCode).Hash) { throw 'ModsSource copy verification failed.' }
$key = [Microsoft.Win32.Registry]::LocalMachine.CreateSubKey($RegSubKey, $true)
try {
    $key.SetValue('LibraryFileName', $DllName, [Microsoft.Win32.RegistryValueKind]::String)
    $key.SetValue('Disabled', 0, [Microsoft.Win32.RegistryValueKind]::DWord)
    $key.SetValue('LoggingEnabled', 0, [Microsoft.Win32.RegistryValueKind]::DWord)
    $key.SetValue('DebugLoggingEnabled', 0, [Microsoft.Win32.RegistryValueKind]::DWord)
    $key.SetValue('Include', 'mailmaster.exe', [Microsoft.Win32.RegistryValueKind]::String)
    $key.SetValue('Exclude', '', [Microsoft.Win32.RegistryValueKind]::String)
    $key.SetValue('ExcludeCustom', '', [Microsoft.Win32.RegistryValueKind]::String)
    $key.SetValue('Architecture', 'x86', [Microsoft.Win32.RegistryValueKind]::String)
    $key.SetValue('Version', '1.1.1', [Microsoft.Win32.RegistryValueKind]::String)
    $key.SetValue('SettingsChangeTime', [int]([DateTimeOffset]::UtcNow.ToUnixTimeSeconds() -band 0x7fffffff), [Microsoft.Win32.RegistryValueKind]::DWord)
} finally { $key.Dispose() }
Write-Output "Installed DLL sha256=$copiedHash"
Write-Output "Installed Windhawk source sha256=$copiedSourceHash"
$staleCurrentFiles = @(Get-ChildItem -LiteralPath $TargetDir -Filter 'local@mailmaster-font-rendering_*.dll' -File -ErrorAction SilentlyContinue | Where-Object { $_.FullName -ne $TargetDll })
foreach ($component in $staleCurrentFiles) {
    try { Remove-Item -LiteralPath $component.FullName -Force; Write-Output "Removed superseded DLL: $($component.Name)" }
    catch { Write-Output "Superseded DLL remains orphaned and inactive: $($component.FullName)" }
}
if (Remove-KnownLocalMod -SubKey $LegacyRegSubKey) { Write-Output "Removed legacy registry key: $LegacyRegSubKey" }
$legacyFiles = @(Get-ChildItem -LiteralPath $TargetDir -Filter 'local@mailmaster-font-hook_*.dll' -File -ErrorAction SilentlyContinue)
foreach ($component in $legacyFiles) {
    try { Remove-Item -LiteralPath $component.FullName -Force; Write-Output "Removed legacy DLL: $($component.Name)" }
    catch { Write-Output "Legacy DLL remains orphaned and inactive: $($component.FullName)" }
}
if (Test-Path -LiteralPath $LegacySource -PathType Leaf) { Remove-Item -LiteralPath $LegacySource -Force; Write-Output 'Removed legacy ModsSource entry.' }
Write-Output 'INSTALL COMPLETE. Start MailMaster by ANY normal method (official icon, Run, command line). Windhawk injects the new local mod at process creation.'
