param([ValidateSet('test', 'tool', 'plugin')][string]$Target = 'test')
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) { Write-Host 'Compilador da Microsoft nao encontrado (vswhere ausente).'; exit 2 }
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { Write-Host 'Ferramentas C++ x64 nao encontradas.'; exit 2 }

$env:PATH += ";$(Split-Path $vswhere)"   # o vcvars64.bat procura o vswhere no PATH
# Traz para esta sessao as variaveis que o vcvars64.bat define.
if (-not $env:VSCMD_VER) {
    cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && set" | ForEach-Object {
        if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
    }
}

New-Item -ItemType Directory -Force build | Out-Null
$flags = '/nologo', '/std:c++17', '/W4', '/WX', '/EHsc', '/MT', '/utf-8', '/O2'
$core = @(Get-ChildItem src/core/*.cpp -ErrorAction Ignore | ForEach-Object FullName)
$reader = @(Get-ChildItem tools/save/*_reader.cpp -ErrorAction Ignore | ForEach-Object FullName)
$core += @(Get-ChildItem src/game/*.cpp, src/ui/*.cpp -ErrorAction Ignore | ForEach-Object FullName)

function Invoke-Cl([string]$Name, [string[]]$Sources, [string]$Out, [string[]]$Extra = @()) {
    $obj = "build/obj/$Name/"
    New-Item -ItemType Directory -Force $obj | Out-Null
    & cl @flags $Sources "/Fo$obj" "/Fe$Out" @Extra | Out-Host
    return $LASTEXITCODE -eq 0
}

switch ($Target) {
    'test' {
        $tests = @(Get-ChildItem tests/*_test.cpp)
        if ($tests.Count -eq 0) { Write-Host 'Nenhum teste encontrado.'; exit 1 }
        # Codigo comum compilado uma vez; os testes compilam e rodam em paralelo.
        $objs = @()
        if ($core.Count + $reader.Count -gt 0) {
            Remove-Item build/obj/shared -Recurse -Force -ErrorAction Ignore
            New-Item -ItemType Directory -Force build/obj/shared | Out-Null
            & cl @flags /MP /c ($core + $reader) /Fobuild/obj/shared/ | Out-Host
            if ($LASTEXITCODE -ne 0) { Write-Host 'FALHARAM: codigo comum (compilacao)'; exit 1 }
            $objs = @(Get-ChildItem build/obj/shared/*.obj | ForEach-Object FullName)
        }
        $results = $tests | ForEach-Object -ThrottleLimit 4 -Parallel {
            Set-Location $using:PSScriptRoot
            $name = $_.BaseName; $exe = "build/$name.exe"; $f = $using:flags; $o = $using:objs
            New-Item -ItemType Directory -Force "build/obj/$name" | Out-Null
            Remove-Item $exe -ErrorAction Ignore
            $text = & cl @f $_.FullName @o "/Fobuild/obj/$name/" "/Fe$exe" 2>&1 | Out-String
            $bad = if ($LASTEXITCODE -ne 0) { "$name (compilacao)" } else {
                $text += & "./$exe" 2>&1 | Out-String
                if ($LASTEXITCODE -ne 0) { $name }
            }
            [pscustomobject]@{ Name = $name; Text = $text; Bad = $bad }
        }
        $results | Sort-Object Name | ForEach-Object { Write-Host $_.Text.TrimEnd() }
        $failed = @($results | Where-Object Bad | ForEach-Object Bad)
        if ($failed) { Write-Host "FALHARAM: $($failed -join ', ')"; exit 1 }
        if (@($results).Count -ne $tests.Count) { Write-Host 'FALHARAM: nem todos os testes rodaram'; exit 1 }
        Write-Host "Todos os testes passaram ($($tests.Count) programas)"
        exit 0
    }
    'tool' {
        if (Invoke-Cl 'tool' (@((Resolve-Path tools/save/main.cpp).Path) + $core + $reader) 'build/esgoto_save.exe') { exit 0 } else { exit 1 }
    }
    'plugin' {
        if (Invoke-Cl 'plugin' (@((Resolve-Path src/plugin/plugin.cpp).Path) + $core) 'build/SewageSlopePlanner.dll' @('/LD', 'user32.lib')) { exit 0 } else { exit 1 }
    }
}
