# Records a FeelCapture: every frame of a scripted or bot-played stretch as a screenshot plus
# numbers, at a fixed 1/60 s step. Output: Saved/FeelCaptures/<Name>/ (frames.csv, events.csv,
# frame_NNNN.png). Then: python Scripts/MakeContactSheet.py and python Scripts/AnalyzeFeel.py.
#
# -Bot Script plays the fixed presses named by -BotScript (APlayerBotController, FindScript);
# any other profile (Perfect, Turtle, ...) plays that bot.
param(
	[Parameter(Mandatory = $true)][string]$Name,
	[string]$Bot = "Script",
	[string]$BotScript = $Name,
	[int]$Frames = 300,
	[string]$Map = "/Game/Duel/Maps/L_Duel",
	[string[]]$Extra = @(),
	[int]$ResX = 1280,
	[int]$ResY = 720,
	[string]$EngineRoot = "C:\Program Files\Epic Games\UE_5.9"
)

$Root = Split-Path $PSScriptRoot -Parent
$Project = Join-Path $Root "Duel.uproject"
$Log = Join-Path $Root "Saved\Logs\FeelCapture_$Name.log"

$Process = Start-Process -FilePath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor.exe" -PassThru -Wait -ArgumentList (@(
	"`"$Project`"", $Map, "-game", "-windowed", "-ResX=$ResX", "-ResY=$ResY",
	"-Bot=$Bot", "-BotScript=$BotScript", "-BotSeed=7", "-FeelCapture=$Name", "-FeelFrames=$Frames",
	"-nosplash", "-nosound", "-unattended", "-log", "`"-abslog=$Log`"") + $Extra)

$Dir = Join-Path $Root "Saved\FeelCaptures\$Name"
$Count = (Get-ChildItem $Dir -Filter "frame_*.png" -ErrorAction SilentlyContinue | Measure-Object).Count
"$Name`: $Count frames in $Dir"
$OwnNoise = Get-Content $Log -ErrorAction SilentlyContinue | Select-String -Pattern "LogDuel: (Warning|Error)"
if ($OwnNoise) { $OwnNoise | ForEach-Object { $_.Line } }
if ($Count -lt $Frames) { exit 1 }
