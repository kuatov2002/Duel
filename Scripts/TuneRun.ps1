# One tuning pass: rebuild the assets from Scripts/Editor/BuildDuel.py, run the bot battery side by side, print the report.
param(
	[string[]]$Profiles = @("Perfect", "Presser", "Good", "Deflector", "Turtle", "Roller", "Masher", "Spammer"),
	[int]$Seconds = 600,
	[int]$Seed = 1,
	[switch]$NoAssets
)
if (-not $NoAssets) { & "$PSScriptRoot\BuildAssets.ps1" | Select-String -Pattern "Error|Traceback" | Select-Object -First 6 }
& "$PSScriptRoot\BotRun.ps1" -Profiles $Profiles -Seconds $Seconds -Seed $Seed -Map /Game/Duel/Maps/L_Duel -Parallel | Out-Null
python "$PSScriptRoot\BotReport.py" | Select-String -NotMatch "series share|  answers:|series_cuts|pressure_answers"
