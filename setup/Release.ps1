param([switch]$UnsignedOnly)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$work = Join-Path $root ('artifacts\' + [guid]::NewGuid())
$raw = Join-Path $work 'build'
$payload = Join-Path $work 'payload'
$out = Join-Path $work 'release'
New-Item -ItemType Directory -Path $raw,$payload,$out | Out-Null
$kit = Join-Path $root 'unsigned'
$msix = Join-Path $payload 'IslandBridge.msix'
if (Test-Path -LiteralPath $kit) {
    if ($UnsignedOnly) { throw 'CI must build from source.' }
    $checks = Get-Content -LiteralPath (Join-Path $kit 'files.json') -Raw | ConvertFrom-Json
    foreach ($item in $checks) {
        if ($item.Name -notmatch '^(IslandBridge\.msix|Microsoft\.[a-z0-9._-]+\.appx)$') { throw 'Unexpected file.' }
        $file = Join-Path $kit $item.Name
        if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $item.Hash) { throw 'Package checksum mismatch.' }
        Copy-Item -LiteralPath $file -Destination $payload
    }
    if (!(Test-Path -LiteralPath $msix)) { throw 'Missing MSIX.' }
} else {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $studio = & $vswhere -latest -products '*' -requires Microsoft.Component.MSBuild -property installationPath
    if (!$studio) { throw 'MSBuild und UWP-Tools fehlen.' }
    $msbuild = Join-Path $studio 'MSBuild\Current\Bin\MSBuild.exe'
    $project = Join-Path $root 'notification-bridge\IslandNotificationBridge.csproj'
    & $msbuild $project /restore /t:Rebuild /p:Platform=x64 /p:Configuration=Release /p:AppxBundle=Never /p:GenerateAppxPackageOnBuild=true /p:AppxPackageSigningEnabled=false /p:UapAppxPackageBuildMode=SideloadOnly "/p:AppxPackageDir=$raw\\"
    if ($LASTEXITCODE) { throw 'UWP build failed.' }
    $packages = @(Get-ChildItem $raw -Recurse -File | Where-Object { $_.Extension -in '.appx','.msix' -and $_.FullName -notmatch '\\Dependencies\\' })
    if ($packages.Count -ne 1) { throw 'Expected exactly one UWP application package.' }
    $msix = Join-Path $payload 'IslandBridge.msix'
    Copy-Item -LiteralPath $packages[0].FullName -Destination $msix
    Get-ChildItem $raw -Recurse -Filter '*.appx' | Where-Object { $_.FullName -match '\\Dependencies\\(x64\\|neutral\\)?[^\\]+$' } | ForEach-Object {
        Copy-Item -LiteralPath $_.FullName -Destination $payload
    }
}
if ($UnsignedOnly) {
    $target = Join-Path $work 'signing-kit'
    New-Item -ItemType Directory -Path "$target\setup" | Out-Null
    Copy-Item $payload "$target\unsigned" -Recurse
    Get-ChildItem $payload -File | ForEach-Object {
        [pscustomobject]@{Name=$_.Name; Hash=(Get-FileHash $_.FullName -Algorithm SHA256).Hash}
    } | ConvertTo-Json | Set-Content "$target\unsigned\files.json" -Encoding ASCII
    foreach ($f in 'Release.cmd','SIGNING.md','dynamic-island-overlay.wh.cpp','setup\Release.ps1','setup\Setup.ps1') {
        Copy-Item (Join-Path $root $f) (Join-Path $target $f)
    }
    return
}
if ($env:GITHUB_ACTIONS) { throw 'Release signing requires a local Windows account.' }
$tool = Get-ChildItem (Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\bin\10.*\x64\signtool.exe') -ErrorAction SilentlyContinue | Sort-Object FullName -Descending | Select-Object -First 1
if (!$tool) {
    if ((Read-Host 'SignTool von Microsoft via NuGet in den Arbeitsordner laden? [JA]') -cne 'JA') { throw 'Abgebrochen.' }
    $tools = Join-Path $work 'tools.zip'
    Invoke-WebRequest -UseBasicParsing -Uri 'https://api.nuget.org/v3-flatcontainer/microsoft.windows.sdk.buildtools/10.0.22621.1/microsoft.windows.sdk.buildtools.10.0.22621.1.nupkg' -OutFile $tools
    if ((Get-FileHash $tools -Algorithm SHA256).Hash -ne 'D2AA44FA42CA3971D26697357B8BB5A1EFA9F2E3CD5AD8F42B09E0BE32903BBD') { throw 'SignTool archive mismatch.' }
    Expand-Archive -LiteralPath $tools -DestinationPath "$work\tools"
    $tool = Get-Item "$work\tools\bin\10.0.22621.0\x64\signtool.exe"
}
$signature = Get-AuthenticodeSignature -LiteralPath $tool.FullName
if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'O=Microsoft Corporation(,|$)') { throw 'SignTool verification failed.' }
$name = 'CN=IslandNotificationBridge'
$found = @(Get-ChildItem Cert:\CurrentUser\My -CodeSigningCert | Where-Object { $_.Subject -eq $name -and $_.HasPrivateKey })
if (!$found.Count) {
    if ((Read-Host 'Neues nicht exportierbares Signaturzertifikat nur für die Island Bridge erstellen? [JA]') -cne 'JA') { throw 'Abgebrochen.' }
    $cert = New-SelfSignedCertificate -Subject $name -Type CodeSigningCert -KeyAlgorithm RSA -KeyLength 3072 -HashAlgorithm SHA256 -KeyExportPolicy NonExportable -KeyUsage DigitalSignature -TextExtension @('2.5.29.19={critical}{text}ca=0') -CertStoreLocation Cert:\CurrentUser\My -NotAfter (Get-Date).AddYears(2)
} elseif ($found.Count -eq 1) { $cert = $found[0] } else { throw 'Mehrere mögliche Signaturzertifikate.' }
if ($cert.NotAfter -le (Get-Date).AddDays(30)) { throw 'Zertifikat erneuern und Wechsel dokumentieren.' }
$cer = Join-Path $payload 'IslandBridge.cer'
Export-Certificate -Cert $cert -FilePath $cer -Type CERT | Out-Null
$pin = (Get-FileHash $cer -Algorithm SHA256).Hash
Write-Host "SHA-256 $pin"
if ((Read-Host 'Dieses Zertifikat für das Paket verwenden? [JA]') -cne 'JA') { throw 'Abgebrochen.' }
& $tool.FullName sign /fd SHA256 /sha1 $cert.Thumbprint $msix
if ($LASTEXITCODE) { throw 'SignTool failed.' }
$zip = Join-Path $out 'IslandBridge.zip'
Compress-Archive -Path "$payload\*" -DestinationPath $zip
$hash = (Get-FileHash $zip -Algorithm SHA256).Hash
$mod = 'dynamic-island-overlay.wh.cpp'
$cpp = [IO.File]::ReadAllText((Join-Path $root $mod))
$script = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'Setup.ps1'))
if (!$cpp.Replace([string][char]13,'').Contains($script.Replace([string][char]13,'')) -or !$cpp.Contains('CERT_SHA256') -or !$cpp.Contains('ZIP_SHA256')) { throw 'Run setup/embed.py before packaging.' }
[IO.File]::WriteAllText((Join-Path $out $mod),$cpp.Replace('CERT_SHA256',$pin).Replace('ZIP_SHA256',$hash))
Copy-Item $cer $out
Get-ChildItem $out -File | ForEach-Object { (Get-FileHash $_.FullName -Algorithm SHA256).Hash + '  ' + $_.Name } | Set-Content (Join-Path $out 'SHA256SUMS.txt') -Encoding ASCII
Write-Host "Release: $out"
Start-Process explorer.exe -ArgumentList ('"' + $out + '"')
