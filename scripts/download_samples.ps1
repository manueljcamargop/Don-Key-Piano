param(
    [string]$SamplesDir = (Join-Path (Split-Path -Parent $PSScriptRoot) "assets\samples")
)

$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"
New-Item -ItemType Directory -Force -Path $SamplesDir | Out-Null

$uprightArchive = Join-Path $SamplesDir "UprightPianoKW.7z"
$salamanderArchive = Join-Path $SamplesDir "SalamanderGrandPiano.tar.gz"

Write-Host "Downloading FreePats Upright Piano KW (CC0 1.0)..."
if (Get-Command "curl.exe" -ErrorAction SilentlyContinue) {
    & curl.exe -fL -A "DonKeyPiano/1.0" -o $uprightArchive "https://freepats.zenvoid.org/Piano/UprightPianoKW/UprightPianoKW-SFZ+FLAC-20220221.7z"
} else {
    Invoke-WebRequest -Uri "https://freepats.zenvoid.org/Piano/UprightPianoKW/UprightPianoKW-SFZ+FLAC-20220221.7z" -OutFile $uprightArchive
}

if (Get-Command "7z" -ErrorAction SilentlyContinue) {
    & 7z x -y "-o$SamplesDir" $uprightArchive | Out-Null
} elseif (Test-Path "C:\Program Files\7-Zip\7z.exe") {
    & "C:\Program Files\7-Zip\7z.exe" x -y "-o$SamplesDir" $uprightArchive | Out-Null
} else {
    throw "7-Zip (7z) is required to extract UprightPianoKW.7z"
}
Remove-Item $uprightArchive -Force

Write-Host "Downloading Salamander Grand Piano V3 SFZ+FLAC (CC-BY 3.0)..."
if (Get-Command "curl.exe" -ErrorAction SilentlyContinue) {
    & curl.exe -fL -A "DonKeyPiano/1.0" -o $salamanderArchive "https://freepats.zenvoid.org/Piano/SalamanderGrandPiano/SalamanderGrandPiano-SFZ+FLAC-V3+20200602.tar.gz"
} else {
    Invoke-WebRequest -Uri "https://freepats.zenvoid.org/Piano/SalamanderGrandPiano/SalamanderGrandPiano-SFZ+FLAC-V3+20200602.tar.gz" -OutFile $salamanderArchive
}
& tar -xzf $salamanderArchive -C $SamplesDir
Remove-Item $salamanderArchive -Force

Write-Host "Done! Samples installed in: $SamplesDir"
