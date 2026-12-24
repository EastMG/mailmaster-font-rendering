#requires -Version 7.0
<#
Developer/local-install helper for MailMaster Hinted Font Hook in Windhawk 1.7.3+.
Official catalog distribution is through Windhawk's mod browser after upstream review;
this helper is only for a locally built/release ZIP when the mod is not listed yet.
Default is preview. -Apply requires elevated PowerShell 7.
Only adds/removes Windhawk config key:
  HKLM\SOFTWARE\Windhawk\Engine\Mods\local@mailmaster-font-hook
and one DLL under ProgramData\Windhawk\Engine\Mods\32.
#>
[CmdletBinding()]
param([switch]$Apply,[switch]$Uninstall)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
$ModId = 'local@mailmaster-font-hook'
$DllName = 'local@mailmaster-font-hook_1.0.1_240002.dll'
$SourceDll = Join-Path $Here $DllName
$WindhawkData = 'C:\ProgramData\Windhawk'
$TargetDir = Join-Path $WindhawkData 'Engine\Mods\32'
$TargetDll = Join-Path $TargetDir $DllName
$RegSubKey = 'SOFTWARE\Windhawk\Engine\Mods\' + $ModId
$RegPsPath = 'HKLM:\' + $RegSubKey
$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
Write-Output "Mode=$(if($Uninstall){'Uninstall'}else{'Install'}) Preview=$( -not $Apply) Administrator=$isAdmin"
Write-Output "Windhawk service: $((Get-Service -Name Windhawk -ErrorAction SilentlyContinue).Status)"
Write-Output "Config key: $RegPsPath"
Write-Output "DLL: $SourceDll -> $TargetDll"

if ($Uninstall) {
    Write-Output 'Actions: close the hook in new MailMaster processes; delete only this local mod config and DLL.'
    if (-not $Apply) { Write-Output 'PREVIEW ONLY. Nothing changed. Add -Apply in elevated PowerShell 7.'; exit 0 }
    if (-not $isAdmin) { throw '需要管理员权限来修改 HKLM 和 Windhawk Mods 目录。未做任何更改。' }
    $reg = [Microsoft.Win32.Registry]::LocalMachine.OpenSubKey($RegSubKey, $true)
    if ($reg) { $reg.DeleteSubKeyTree('Settings', $false); $reg.Dispose(); [Microsoft.Win32.Registry]::LocalMachine.DeleteSubKeyTree($RegSubKey, $false); Write-Output 'Removed local mod registry key.' }
    else { Write-Output 'Registry key was already absent.' }
    if (Test-Path -LiteralPath $TargetDll -PathType Leaf) {
        try { Remove-Item -LiteralPath $TargetDll -Force; Write-Output 'Removed mod DLL.' }
        catch { Write-Output "DLL is loaded in a running process; close MailMaster then delete: $TargetDll" }
    }
    Write-Output 'UNINSTALL COMPLETE. Restart MailMaster to return to its original in-memory behavior.'
    exit 0
}

if (-not (Test-Path -LiteralPath $SourceDll -PathType Leaf)) { throw "Missing compiled mod DLL: $SourceDll" }
if (-not (Test-Path -LiteralPath 'C:\Program Files\Windhawk\Engine\1.7.3\32\windhawk.dll')) { throw 'Windhawk 1.7.3 engine not found in expected location.' }
if (-not $Apply) { Write-Output 'PREVIEW ONLY. Nothing changed. Add -Apply in elevated PowerShell 7 to install.'; exit 0 }
if (-not $isAdmin) { throw '需要管理员权限来写 HKLM 和 ProgramData\Windhawk。未做任何更改。' }
New-Item -ItemType Directory -Path $TargetDir -Force | Out-Null
Copy-Item -LiteralPath $SourceDll -Destination $TargetDll -Force
$copiedHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $TargetDll).Hash
$expected = (Get-FileHash -Algorithm SHA256 -LiteralPath $SourceDll).Hash
if ($copiedHash -ne $expected) { throw 'DLL copy verification failed.' }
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
    $key.SetValue('Version', '1.0.1', [Microsoft.Win32.RegistryValueKind]::String)
    $key.SetValue('SettingsChangeTime', [int]([DateTimeOffset]::UtcNow.ToUnixTimeSeconds() -band 0x7fffffff), [Microsoft.Win32.RegistryValueKind]::DWord)
} finally { $key.Dispose() }
Write-Output "Installed DLL sha256=$copiedHash"
Write-Output 'INSTALL COMPLETE. Fully exit MailMaster and start it by ANY method (official icon, Run, command line). Windhawk injects the mod at process creation.'
