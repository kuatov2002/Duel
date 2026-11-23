# Builds the editor target from the command line. Close the editor first: it locks the module DLL.
param(
	[string]$Target = "DuelEditor",
	[string]$Configuration = "Development",
	[string]$EngineRoot = "C:\Program Files\Epic Games\UE_5.9"
)

$Project = Join-Path (Split-Path $PSScriptRoot -Parent) "Duel.uproject"
& "$EngineRoot\Engine\Build\BatchFiles\Build.bat" $Target Win64 $Configuration "-Project=$Project" -WaitMutex -NoHotReload
exit $LASTEXITCODE
