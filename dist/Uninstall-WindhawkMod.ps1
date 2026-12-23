#requires -Version 7.0
<#
Remove only the local MailMaster Hinted Font Hook mod from Windhawk.
Default is preview; -Apply needs elevated PowerShell 7. Restart MailMaster
afterwards to return an already-running process to its original rendering.
#>
[CmdletBinding()]
param([switch]$Apply)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
& (Join-Path $PSScriptRoot 'Install-WindhawkMod.ps1') -Uninstall -Apply:$Apply
exit $LASTEXITCODE
