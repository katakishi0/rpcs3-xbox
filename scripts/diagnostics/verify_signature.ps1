param([Parameter(Mandatory)][string]$PackagePath,
      [Parameter(Mandatory)][string]$CertificatePath,
      [Parameter(Mandatory)][string]$OutputPath)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
try { Add-Type -AssemblyName System.Security.Cryptography.Pkcs }
catch { Add-Type -AssemblyName System.Security }
$expected = New-Object Security.Cryptography.X509Certificates.X509Certificate2((Resolve-Path -LiteralPath $CertificatePath).Path)
$zip = [IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $PackagePath).Path)
try {
    $entry = $zip.GetEntry('AppxSignature.p7x')
    if (!$entry) { throw 'Missing AppxSignature.p7x' }
    $stream = $entry.Open()
    $buffer = New-Object IO.MemoryStream
    try { $stream.CopyTo($buffer); $bytes = $buffer.ToArray() }
    finally { $stream.Dispose(); $buffer.Dispose() }
    if ([Text.Encoding]::ASCII.GetString($bytes, 0, 4) -ne 'PKCX') { throw 'Invalid signature header' }
    $cms = New-Object Security.Cryptography.Pkcs.SignedCms
    $cms.Decode([byte[]]$bytes[4..($bytes.Length - 1)])
    $cms.CheckSignature($true)
    if ($cms.SignerInfos.Count -ne 1 -or $cms.SignerInfos[0].Certificate.Thumbprint -ne $expected.Thumbprint) {
        throw 'Signature does not match the supplied public certificate'
    }
    @{ signature = 'PASS'; thumbprint = $expected.Thumbprint; subject = $expected.Subject;
       signed_content_base64 = [Convert]::ToBase64String($cms.ContentInfo.Content);
       trust_store_modified = $false; certificate_chain_trust_checked = $false } |
        ConvertTo-Json | Set-Content -LiteralPath $OutputPath -Encoding UTF8
    Write-Output 'MSIX_CMS_SIGNATURE_PASS'
} finally { $zip.Dispose(); $expected.Dispose() }
