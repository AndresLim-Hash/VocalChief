# Crea dist\Instalar VocalChief <version>.exe con el VST3, el CLAP y el programa independiente compilados, la guia y MASTER LINK.
#   powershell -ExecutionPolicy Bypass -File empaquetar.ps1
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$version = [regex]::Match((Get-Content "$root\CMakeLists.txt" -Raw), 'project\(VocalChief VERSION ([\d.]+)').Groups[1].Value
$iscc = @("$env:LOCALAPPDATA\Programs\Inno Setup 7\ISCC.exe", "$env:ProgramFiles\Inno Setup 7\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw 'No encuentro Inno Setup 7 (ISCC.exe): https://jrsoftware.org/isdl.php' }
$art = "$root\build\VocalChief_artefacts\Release"; $guia = "$root\docs\manual\VocalChief-Guia.pdf"; $link = "$root\tools\instalador\master_link"
$bin = "$art\VST3\VocalChief.vst3\Contents\x86_64-win\VocalChief.vst3"
foreach ($f in $bin, "$art\CLAP\VocalChief.clap", "$art\Standalone\VocalChief.exe", "$link\MASTER LINK.amxd") { if (-not (Test-Path $f)) { throw "Falta $f. Compila antes con build.bat." } }
if (-not (Test-Path $guia) -or (Get-Item $guia).Length -eq 0) { throw 'Falta la guia: python docs\manual\construir.py' }
if ((Get-Item $bin).VersionInfo.FileVersion -notlike "$version*") { throw "El VST3 compilado no es la version $version (KI-022)." }
if ((Get-Item "$art\CLAP\VocalChief.clap").LastWriteTime -lt (Get-Item $bin).LastWriteTime.AddMinutes(-30)) { throw 'El CLAP es de otra compilacion.' }

$stage = Join-Path $env:TEMP ('VocalChiefInno_' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force "$root\dist", "$stage\VST3", "$stage\CLAP", "$stage\App", "$stage\Manual" | Out-Null
try {
    Copy-Item "$art\VST3\VocalChief.vst3" "$stage\VST3" -Recurse
    New-Item -ItemType Directory -Force "$stage\VST3\VocalChief.vst3\Contents\Resources" | Out-Null
    Copy-Item "$art\CLAP\VocalChief.clap" "$stage\CLAP"
    Copy-Item "$art\Standalone\VocalChief.exe" "$stage\App"
    Copy-Item $guia "$stage\Manual"; Copy-Item $guia "$stage\VST3\VocalChief.vst3\Contents\Resources" -Force
    [IO.File]::WriteAllText("$stage\licencia.txt", (Get-Content "$root\tools\instalador\licencia.txt" -Raw -Encoding UTF8), (New-Object Text.UTF8Encoding $true))
    # La fecha del dispositivo decide si se cambia el que ya haya en Live: la suya, no la de cuando git lo escribio.
    (Get-Item "$link\MASTER LINK.amxd").LastWriteTime = [datetime] (Get-Content "$link\fecha.txt").Trim()
    & $iscc /Q "/DVersion=$version" "/DOrigen=$stage" "/DSalida=$root\dist" "$root\tools\instalador\vocalchief.iss"
    if ($LASTEXITCODE -ne 0) { throw "Inno Setup fallo ($LASTEXITCODE)" }
}
finally { Remove-Item $stage -Recurse -Force }
Get-Item "$root\dist\Instalar VocalChief $version.exe" | Select-Object FullName, Length
