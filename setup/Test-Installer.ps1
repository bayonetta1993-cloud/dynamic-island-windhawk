# Test only the decision logic. No certificate, package or network operations.
$ErrorActionPreference = 'Stop'
$text = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'Setup.ps1'))
$errors = $null
$ast = [Management.Automation.Language.Parser]::ParseInput($text,[ref]$null,[ref]$errors)
if ($errors) { throw $errors[0] }
$functions = $ast.FindAll({param($n) $n -is [Management.Automation.Language.FunctionDefinitionAst]},$true)
foreach ($fn in $functions) {
    if ($fn.Name -in 'Install-Bridge','Get-Bundle','Set-Trust') {
        . ([scriptblock]::Create($fn.Extent.Text.Replace('exit 2',"throw 'cancelled'")))
    }
}
function Ask { $script:answer }
function Fingerprint { 'bad' }
function Start-Process { throw 'Unexpected elevation' }
function Invoke-WebRequest { $script:downloaded = $true }
function Get-FileHash { @{Hash='bad'} }
function Expand-Archive { throw 'Unexpected extraction' }
$pin = 'A' * 64
$bundleHash = 'B' * 64
$stage = $PSScriptRoot
$answer = $false
$downloaded = $false
try { Install-Bridge; throw 'Missing cancellation' } catch { if ($_.Exception.Message -ne 'cancelled') { throw } }
if ($downloaded) { throw 'Downloaded before consent' }
$answer = $true
try { Install-Bridge; throw 'Missing hash check' } catch { if ($_.Exception.Message -notlike '*ZIP-Pr*') { throw } }
if (!$downloaded) { throw 'Skipped download' }
try { Set-Trust $null $false; throw 'Missing certificate check' } catch { if ($_.Exception.Message -ne 'Falsches Zertifikat.') { throw } }
Write-Host 'OK: refusal, archive mismatch, certificate mismatch'
