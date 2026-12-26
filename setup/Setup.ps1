# Release values are pinned by Release.ps1 in the generated Windhawk file.
$ErrorActionPreference = 'Stop'
$title = 'Dynamic Island – Island Bridge'
$root = Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'WindhawkIsland'
$stage = Join-Path $root $runId
$source = 'https://github.com/bayonetta1993-cloud/dynamic-island-windhawk'
$url = $source + '/releases/download/v0.8.0/IslandBridge.zip'
$nl = [Environment]::NewLine
Add-Type -AssemblyName System.Windows.Forms
function Ask($text) {
    [Windows.Forms.MessageBox]::Show($text,$title,'YesNo','Question','Button2','DefaultDesktopOnly') -eq 'Yes'
}
function Info($text) {
    [void][Windows.Forms.MessageBox]::Show($text,$title,'OK','Information','Button1','DefaultDesktopOnly')
}
function Fingerprint($cert) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try { [BitConverter]::ToString($sha.ComputeHash($cert.RawData)).Replace('-','') }
    finally { $sha.Dispose() }
}
function Find-Bridge {
    Get-AppxPackage -Name IslandNotificationBridge | Where-Object {
        $_.Publisher -eq 'CN=IslandNotificationBridge' -and $_.Status -eq 'Ok'
    } | Select-Object -First 1
}
function Get-Trusted {
    Get-ChildItem Cert:\LocalMachine\TrustedPeople | Where-Object { (Fingerprint $_) -eq $pin } | Select-Object -First 1
}
function Set-Trust($cert,[bool]$remove) {
    # Pass immutable DER data, never a user-writable file path, across elevation.
    if ((Fingerprint $cert) -ne $pin) { throw 'Falsches Zertifikat.' }
    $der = [Convert]::ToBase64String($cert.RawData)
    $op = if ($remove) { 'Remove' } else { 'Add' }
    $code = @'
$ErrorActionPreference='Stop'
$c=[Security.Cryptography.X509Certificates.X509Certificate2]::new([Convert]::FromBase64String('DERDATA'))
$s=[Security.Cryptography.X509Certificates.X509Store]::new('TrustedPeople','LocalMachine')
$s.Open('ReadWrite')
try { $s.OPERATION($c) } finally { $s.Close() }
'@
    $code = $code.Replace('DERDATA',$der).Replace('OPERATION',$op)
    $q = [string][char]34
    $argsLine = '-NoProfile -NonInteractive -Command ' + $q + $code + $q
    $p = Start-Process -FilePath (Join-Path $PSHOME 'powershell.exe') -ArgumentList $argsLine -Verb RunAs -Wait -PassThru
    if ($p.ExitCode -ne 0 -or ([bool](Get-Trusted) -eq $remove)) { throw 'Windows konnte das Zertifikat nicht ändern.' }
}
function Get-Bundle($path) {
    if (!(Ask ('Die Bridge verarbeitet Windows-Mitteilungen lokal. Für unser Projekt nutzen wir ein selbstsigniertes Zertifikat ohne externe Identitätsprüfung. Vor dem Vertrauen fragt Windows gesondert nach.' + $nl + $nl + 'Quellcode und Download auf GitHub' + $nl + $source + $nl + $nl + 'IslandBridge.zip herunterladen oder lokal auswählen?'))) { exit 2 }
    if (Ask 'Von GitHub herunterladen? Mit Nein kannst du die lokale ZIP-Datei auswählen.') {
        try {
            $ProgressPreference = 'SilentlyContinue'
            Invoke-WebRequest -UseBasicParsing -Uri $url -OutFile $path -TimeoutSec 120
        } catch { throw 'Download fehlgeschlagen. Prüfe den Release oder wähle beim nächsten Versuch die lokale ZIP-Datei.' }
    } else {
        $dialog = New-Object Windows.Forms.OpenFileDialog
        $dialog.Filter = 'Island Bridge (*.zip)|*.zip'
        if ($dialog.ShowDialog() -ne 'OK') { exit 2 }
        Copy-Item -LiteralPath $dialog.FileName -Destination $path
    }
    if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $bundleHash) { throw 'Die ZIP-Prüfsumme passt nicht zu dieser Mod-Version. Installation abgebrochen.' }
}
function Install-Bridge {
    $zip = Join-Path $stage 'IslandBridge.zip'
    Get-Bundle $zip
    $dir = Join-Path $stage 'payload'
    Expand-Archive -LiteralPath $zip -DestinationPath $dir
    $file = Join-Path $dir 'IslandBridge.msix'
    $cert = [Security.Cryptography.X509Certificates.X509Certificate2]::new((Join-Path $dir 'IslandBridge.cer'))
    if ((Fingerprint $cert) -ne $pin -or $cert.Subject -ne 'CN=IslandNotificationBridge' -or
        $cert.HasPrivateKey -or $cert.NotAfter -le (Get-Date) -or $cert.NotBefore -gt (Get-Date)) { throw 'Zertifikat ungültig oder abgelaufen.' }
    $deps = @(Get-ChildItem -LiteralPath $dir -File -Filter '*.appx' | ForEach-Object {
        $signature = Get-AuthenticodeSignature -LiteralPath $_.FullName
        if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch '(^|, )O=Microsoft Corporation(,|$)') { throw 'Ungültige Microsoft-Abhängigkeit.' }
        $_.FullName
    })
    $added = $false
    try {
        if (!(Get-Trusted)) {
            if (Ask 'Möchtest du das Zertifikat vor der Entscheidung anzeigen?') {
                [Security.Cryptography.X509Certificates.X509Certificate2UI]::DisplayCertificate($cert)
            }
            if (!(Ask ('Diesem Zertifikat auf dem ganzen Computer vertrauen? Windows kann auch andere damit signierte Pakete akzeptieren. Speicherort „Vertrauenswürdige Personen“.' + $nl + $nl + 'SHA-256' + $nl + $pin + $nl + $nl + 'Zertifikat hinzufügen und Bridge installieren?'))) { exit 2 }
            Set-Trust $cert $false
            $added = $true
        }
        $sig = Get-AuthenticodeSignature -LiteralPath $file
        if ($sig.Status -ne 'Valid' -or (Fingerprint $sig.SignerCertificate) -ne $pin) { throw 'Die MSIX-Signatur ist ungültig.' }
        $options = @{Path=$file}
        if ($deps.Count) { $options.DependencyPath = $deps }
        Add-AppxPackage @options
    } catch {
        if ($added -and (Ask 'Installation fehlgeschlagen. Das gerade hinzugefügte Zertifikat wieder entfernen?')) { Set-Trust $cert $true }
        throw
    }
}
try {
    $app = Find-Bridge
    if ($removeBridge) {
        if ($app -and (Ask 'Island Bridge und ihre lokalen App-Daten für dieses Windows-Konto löschen?')) {
            Remove-AppxPackage -Package $app.PackageFullName
        } elseif ($app) { exit 2 }
        $trusted = Get-Trusted
        if ($trusted -and (Ask ('Auch das Zertifikat für alle Windows-Konten entfernen? Andere Konten können betroffen sein.' + $nl + $pin))) { Set-Trust $trusted $true }
        exit 2
    }
    if (!$app -or [version]$app.Version -lt [version]'1.3.0.0') {
        if ($pin -notmatch '^[A-F0-9]{64}$' -or $bundleHash -notmatch '^[A-F0-9]{64}$') {
            throw 'Dieser Quellstand enthält noch keine Release-Prüfsummen. Bitte die Mod-Datei aus dem signierten Release verwenden.'
        }
        Install-Bridge
        $app = Find-Bridge
        if (!$app -or [version]$app.Version -lt [version]'1.3.0.0') { throw 'Windows hat die Bridge nicht registriert.' }
    }
    [IO.File]::WriteAllText((Join-Path $stage 'family.txt'),$app.PackageFamilyName,[Text.Encoding]::ASCII)
    exit 0
} catch {
    Info ($_.Exception.Message + $nl + 'Zum Wiederholen Aus speichern und erneut aktivieren.')
    exit 3
} finally {
    if (Test-Path -LiteralPath (Join-Path $stage 'payload')) { Remove-Item -LiteralPath (Join-Path $stage 'payload') -Recurse -Force -ErrorAction SilentlyContinue }
}
