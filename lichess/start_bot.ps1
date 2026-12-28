# Setter opp og starter boten. Kjores av start_bot.bat.
param([switch]$BareOppsett)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
Set-Location $PSScriptRoot
$versjon = '7992cf74482974c86be6873cb18326286cc77cea'   # versjonen oppsettet er testet med

$py = $null
foreach ($k in @(@('py', '-3'), @('python'))) {
    $rest = @($k | Select-Object -Skip 1)
    try { & $k[0] @rest -c 'import sys; sys.exit(sys.version_info < (3, 11))' 2>$null; if ($LASTEXITCODE -eq 0) { $py = $k; break } } catch {}
}
if (-not $py) { Write-Host 'Du trenger Python 3.11 eller nyere: https://www.python.org/downloads/'; exit 1 }

if (-not (Test-Path 'lichess-bot\.klar')) {
    Write-Host 'Laster ned lichess-bot ...'
    if (Test-Path 'lichess-bot') { Remove-Item 'lichess-bot' -Recurse -Force }
    Invoke-WebRequest "https://github.com/lichess-bot-devs/lichess-bot/archive/$versjon.zip" -OutFile 'lb.zip' -UseBasicParsing
    Expand-Archive 'lb.zip' -DestinationPath '.' -Force
    Remove-Item 'lb.zip'
    Rename-Item "lichess-bot-$versjon" 'lichess-bot'
    $rest = @($py | Select-Object -Skip 1)
    & $py[0] @rest -m venv 'lichess-bot\venv'; if ($LASTEXITCODE) { exit 1 }
    & 'lichess-bot\venv\Scripts\python.exe' -m pip install -q -r 'lichess-bot\requirements.txt'; if ($LASTEXITCODE) { exit 1 }
    New-Item 'lichess-bot\.klar' -ItemType File | Out-Null
}
Copy-Item '..\motor\gambit.nnue' '.' -Force
Copy-Item 'config.yml' 'lichess-bot\config.yml' -Force
if ($BareOppsett) { Write-Host 'Oppsett ferdig'; exit 0 }

if (-not (Test-Path 'token.txt')) {
    $t = Read-Host 'Lim inn Lichess-token (lagres bare i token.txt paa denne PC-en)'
    if (-not $t.Trim()) { exit 1 }
    Set-Content 'token.txt' $t.Trim() -NoNewline -Encoding ascii
}
$env:LICHESS_BOT_TOKEN = (Get-Content 'token.txt' -Raw).Trim()
if (-not (Test-Path '.oppgradert')) {
    Write-Host 'Foerste gang maa Lichess-kontoen gjoeres om til BOT-konto. Det kan IKKE angres,'
    Write-Host 'og kontoen kan etterpaa bare brukes av en bot. Bruk derfor en egen, ny konto.'
    if ((Read-Host 'Skriv JA for aa gjoere om kontoen') -cne 'JA') { exit 1 }
    New-Item '.oppgradert' -ItemType File | Out-Null
}
Set-Location 'lichess-bot'
# -u gjor ingenting hvis kontoen allerede er en BOT-konto
& 'venv\Scripts\python.exe' 'lichess-bot.py' -u
