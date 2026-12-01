param([switch]$Installer)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    $out = (New-Item -ItemType Directory -Force dist).FullName
    $obj = Join-Path $env:TEMP ("DesktopVine-" + [guid]::NewGuid() + ".obj")
    try {
        & windres -I src src/art.rc -O coff -o $obj
        if ($LASTEXITCODE) { throw "Resource compilation failed." }
        & g++ -std=c++17 -Os -s -static -municode -mwindows src/main.cpp $obj -o "$out/DesktopVine.exe" -lcomctl32 -lgdiplus -lgdi32 -lshell32 -ladvapi32 -luser32 -lshlwapi -lole32 -luuid -lshcore
        if ($LASTEXITCODE) { throw "C++ compilation failed." }
    } finally {
        if (Test-Path -LiteralPath $obj) { Remove-Item -LiteralPath $obj }
    }
    $test = Start-Process "$out/DesktopVine.exe" -ArgumentList '/verify' -Wait -PassThru
    if ($test.ExitCode -ne 0) { throw "Self-test failed ($($test.ExitCode))." }
    if ($Installer) {
        $iscc = (Get-Command ISCC.exe -ErrorAction SilentlyContinue).Source
        if (!$iscc) {
            $iscc = @("$env:LOCALAPPDATA/Programs/Inno Setup 6/ISCC.exe","${env:ProgramFiles(x86)}/Inno Setup 6/ISCC.exe") |
                Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
        }
        if (!$iscc) { throw "Install Inno Setup 6 first." }
        $translation = Join-Path $env:TEMP 'DesktopVine-ChineseSimplified.isl'
        $expected = '7D544B9BB1D142CFA11F2E5D3CC8ABE2E55F8E066C5124E3772675AA236E1278'
        if (!(Test-Path $translation) -or (Get-FileHash $translation).Hash -ne $expected) {
            Invoke-WebRequest 'https://raw.githubusercontent.com/jrsoftware/issrc/is-6_7_3/Files/Languages/Unofficial/ChineseSimplified.isl' -UseBasicParsing -OutFile $translation
        }
        if ((Get-FileHash $translation).Hash -ne $expected) { throw "Unexpected translation file hash." }
        & $iscc /Qp "/DChineseMessages=$translation" packaging/setup.iss
        if ($LASTEXITCODE) { throw "Installer compilation failed." }
        $hashes = foreach ($name in @('DesktopVine-Setup-x64.exe','DesktopVine.exe')) {
            (Get-FileHash "$out/$name").Hash.ToLowerInvariant() + '  ' + $name
        }
        $hashes | Set-Content "$out/SHA256SUMS.txt" -Encoding ascii
    }
} finally { Pop-Location }
