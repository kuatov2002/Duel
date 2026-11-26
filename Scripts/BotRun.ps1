# Runs bot playtests headless. Fixed time step with no frame cap: game time advances 1/Fps per
# frame regardless of how fast frames are produced, so a run is deterministic and much faster
# than real time. Results: Saved/Telemetry/summary.csv and <Profile>_exchanges.csv.
# -Parallel runs the profiles side by side (each is its own process and writes its own files).
param(
	[string[]]$Profiles = @("Perfect", "Good", "Spammer", "Turtle"),
	[int]$Seconds = 120,
	[int]$Fps = 60,
	[int]$Seed = 1,
	[string]$Map = "/Game/Duel/Maps/L_Greybox",
	[string]$EngineRoot = "C:\Program Files\Epic Games\UE_5.9",
	[switch]$Parallel
)

$Root = Split-Path $PSScriptRoot -Parent
$Project = Join-Path $Root "Duel.uproject"
$Exe = "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$Failed = $false

$Running = @()
foreach ($Profile in $Profiles) {
	$Log = Join-Path $Root "Saved\Logs\Bot_$Profile.log"
	$Arguments = @("`"$Project`"", $Map, "-game", "-Bot=$Profile", "-BotSeconds=$Seconds", "-BotSeed=$Seed",
		"-UseFixedTimeStep", "-FPS=$Fps", "`"-ExecCmds=t.MaxFPS 0`"", "-unattended", "-nullrhi", "-nosplash", "-nosound", "-stdout", "`"-abslog=$Log`"")
	$Process = Start-Process -FilePath $Exe -ArgumentList $Arguments -PassThru -WindowStyle Hidden -RedirectStandardOutput (Join-Path $env:TEMP "Bot_$Profile.out")
	if ($Parallel) { $Running += $Process } else { $Process.WaitForExit() }
}
foreach ($Process in $Running) { $Process.WaitForExit() }

foreach ($Profile in $Profiles) {
	$OwnNoise = Get-Content (Join-Path $Root "Saved\Logs\Bot_$Profile.log") | Select-String -Pattern "LogDuel: (Warning|Error)"
	if ($OwnNoise) {
		$Failed = $true
		"[$Profile] warnings or errors from LogDuel:"
		$OwnNoise | ForEach-Object { $_.Line }
	}
}

Get-Content (Join-Path $Root "Saved\Telemetry\summary.csv")
if ($Failed) { exit 1 }
