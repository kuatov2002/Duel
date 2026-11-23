# Runs the automation tests headless and fails on any test failure or any warning/error from LogDuel.
param(
	[string]$Filter = "Duel",
	[string]$EngineRoot = "C:\Program Files\Epic Games\UE_5.9"
)

$Root = Split-Path $PSScriptRoot -Parent
$Project = Join-Path $Root "Duel.uproject"
$Log = Join-Path $Root "Saved\Logs\AutomationTests.log"

& "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $Project `
	"-ExecCmds=Automation RunTests $Filter; Quit" `
	-TestExit="Automation Test Queue Empty" `
	-unattended -nullrhi -nosplash -nosound -stdout "-abslog=$Log" | Out-Null
$ExitCode = $LASTEXITCODE

$Lines = Get-Content $Log
$Lines | Select-String -Pattern "Test Completed|LogAutomationController: (Error|Warning)|TEST COMPLETE" | ForEach-Object { $_.Line }

$OwnNoise = $Lines | Select-String -Pattern "LogDuel: (Warning|Error)"
if ($OwnNoise) {
	"Warnings or errors from LogDuel:"
	$OwnNoise | ForEach-Object { $_.Line }
	exit 1
}
if ($Lines | Select-String -Pattern "Result=\{(Fail|Error)" -Quiet) { exit 1 }
if (-not ($Lines | Select-String -Pattern "Result=\{Success\}" -Quiet)) { "No test ran."; exit 1 }
exit $ExitCode
