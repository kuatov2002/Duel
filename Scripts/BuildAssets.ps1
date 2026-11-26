# Rebuilds every action, montage and both fighters' data: runs Scripts/Editor/BuildDuel.py in the
# pythonscript commandlet (close the editor first) and prints the script's report or its error.
param(
	[string]$EngineRoot = "C:\Program Files\Epic Games\UE_5.9"
)

$Root = Split-Path $PSScriptRoot -Parent
$Log = Join-Path $Root "Saved\Logs\BuildDuel.log"
$Report = Join-Path $Root "Saved\BuildDuel.txt"
$Wrapper = Join-Path $Root "Saved\BuildDuelRun.py"
Remove-Item $Report -ErrorAction SilentlyContinue
@"
import unreal
g = {'unreal': unreal}
exec(open(r'$Root\Scripts\Editor\BuildDuel.py', encoding='utf-8').read(), g)
open(r'$Report', 'w', encoding='utf-8').write(g['result'])
"@ | Out-File $Wrapper -Encoding utf8

& "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" (Join-Path $Root "Duel.uproject") -run=pythonscript "-script=$Wrapper" `
	-AllowCommandletRendering -unattended -nosplash "-abslog=$Log" | Out-Null

if (Test-Path $Report) { Get-Content $Report -Encoding utf8; exit 0 }
Get-Content $Log | Select-String -Pattern "Traceback|Error:|AssertionError|LogPython: Error" -Context 0, 6 | Select-Object -First 12
exit 1
