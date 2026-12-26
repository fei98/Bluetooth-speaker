param([string]$Sdk=$env:ANDROID_HOME)
$ErrorActionPreference = 'Stop'
$build = Join-Path $env:LOCALAPPDATA 'PixelShopTools\android'
$keys = Join-Path $env:LOCALAPPDATA 'PixelShopTools\signing'
$release = Join-Path $PSScriptRoot '..\local'
$tools = Join-Path $Sdk 'build-tools\35.0.0'
$android = Join-Path $Sdk 'platforms\android-35\android.jar'
$store = Join-Path $keys 'pixel-clock.p12'
$secret = Join-Path $keys 'clock-pass.dpapi'
$apk = Join-Path $release 'PixelClock.apk'
$classes = Join-Path $build 'classes'
foreach ($dir in @($build,$keys,$release,$classes)) {
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
}
function Invoke-AndroidBuildTool {
    param([string]$Tool,[string[]]$Arguments)
    & $Tool @Arguments
    if ($LASTEXITCODE) {throw "Build tool failed: $Tool"}
}
Push-Location $build
try {
    # Avoid non-ASCII paths in Windows build tools.
    New-Item -ItemType Directory -Force -Path 'res\drawable' | Out-Null
    Copy-Item -LiteralPath "$PSScriptRoot\res\drawable\planet.xml" -Destination 'res\drawable\planet.xml'
    Copy-Item -LiteralPath "$PSScriptRoot\AndroidManifest.xml" -Destination 'AndroidManifest.xml'
    Invoke-AndroidBuildTool "$tools\aapt2.exe" @('compile','--dir','res','-o','res.zip')
    Invoke-AndroidBuildTool "$tools\aapt2.exe" @('link','-o','app.apk','-I',$android,'--manifest','AndroidManifest.xml','--version-code','2','--version-name','1.3','res.zip')
    $sources=(Get-ChildItem "$PSScriptRoot\src\*.java").FullName
    Invoke-AndroidBuildTool 'javac.exe' (@('-encoding','UTF-8','-source','8','-target','8','-bootclasspath',"$tools\core-lambda-stubs.jar;$android",'-d',$classes)+$sources)
    Invoke-AndroidBuildTool 'jar.exe' @('cf','classes.jar','-C',$classes,'.')
    Invoke-AndroidBuildTool "$tools\d8.bat" @('--lib',$android,'--min-api','26','--output',$build,'classes.jar')
    Invoke-AndroidBuildTool 'jar.exe' @('uf','app.apk','classes.dex')
    Invoke-AndroidBuildTool "$tools\zipalign.exe" @('-f','4','app.apk','aligned.apk')
    if (!(Test-Path $secret)) {
        if (Test-Path $store) {throw 'Missing local signing credential'}
        $bytes=New-Object byte[] 32
        [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($bytes)
        ConvertTo-SecureString ([Convert]::ToBase64String($bytes)) -AsPlainText -Force | ConvertFrom-SecureString | Set-Content $secret -Encoding ASCII
    }
    $protected=Get-Content $secret | ConvertTo-SecureString
    $env:PIXELCLOCK_SIGN=([Net.NetworkCredential]::new('', $protected)).Password
    if (!(Test-Path $store)) {
        Invoke-AndroidBuildTool 'keytool.exe' @('-genkeypair','-storetype','PKCS12','-keystore',$store,'-storepass:env','PIXELCLOCK_SIGN','-alias','clock','-dname','CN=Pixel Clock','-keyalg','RSA','-keysize','3072','-validity','10000')
    }
    Invoke-AndroidBuildTool "$tools\apksigner.bat" @('sign','--ks',$store,'--ks-pass','env:PIXELCLOCK_SIGN','--out','signed.apk','aligned.apk')
    Invoke-AndroidBuildTool "$tools\apksigner.bat" @('verify','--verbose','signed.apk')
    Invoke-AndroidBuildTool "$tools\aapt.exe" @('dump','permissions','signed.apk')
    Copy-Item -LiteralPath 'signed.apk' -Destination $apk
    Write-Output "APK ready: $apk"
} finally {
    Remove-Item Env:PIXELCLOCK_SIGN -ErrorAction SilentlyContinue
    Pop-Location
}
