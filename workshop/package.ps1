# Monta build/workshop com o conteudo do item da Oficina. Com -ItemFolder, copia tambem para a pasta
# que o jogo criou em media_soviet\workshop_wip, sem tocar no workshopconfig.ini dela.
param([string]$ItemFolder)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
$out = 'build/workshop'
Remove-Item $out -Recurse -Force -ErrorAction Ignore
New-Item -ItemType Directory -Force "$out/plugins", "$out/source" | Out-Null
Copy-Item build/SewageSlopePlanner.dll, src/plugin/SewageSlopePlanner.ini "$out/plugins"
Copy-Item workshop/previewimage.png, LICENSE, README.md, README.pt-BR.md $out
Copy-Item src, tests, tools, third_party, build.ps1 "$out/source" -Recurse
if ($ItemFolder) {
    if (-not (Test-Path "$ItemFolder/workshopconfig.ini")) { throw 'A pasta do item nao tem workshopconfig.ini.' }
    Copy-Item "$out/*" $ItemFolder -Recurse -Force
}
Get-ChildItem $out
