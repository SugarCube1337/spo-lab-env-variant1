param(
    [string]$Manager,
    [string]$Info,
    [string]$Listing,
    [switch]$Reuse,
    [string]$InputFile,
    [switch]$Interactive,
    [switch]$Trace
)
$ErrorActionPreference = 'Stop'
if ($Interactive -and $InputFile) { throw 'Choose -Interactive or -InputFile.' }
if ($InputFile) { $inputPath = (Resolve-Path -LiteralPath $InputFile).Path }
$root = Split-Path -Parent $PSScriptRoot
$client = 'Portable.RemoteTasks.Manager.exe'
if (!$Manager) {
    $Manager = Join-Path $env:LOCALAPPDATA "SPO-Lab3/RemoteTasks/$client"
    $legacy = Join-Path $root "build/remote/$client"
    if (!(Test-Path -LiteralPath $Manager -PathType Leaf) -and (Test-Path -LiteralPath $legacy -PathType Leaf)) {
        $Manager = $legacy
    }
}
if (!(Test-Path -LiteralPath $Manager -PathType Leaf)) {
    throw "RemoteTasks not found: $Manager. Extract RemoteTasks.zip to %LOCALAPPDATA%\SPO-Lab3\RemoteTasks or pass -Manager with the full .exe path."
}
$Manager = (Resolve-Path -LiteralPath $Manager).Path
$ssl = Join-Path (Split-Path $Manager) 'ssl-cfg.yaml'
if (!(Test-Path -LiteralPath $ssl -PathType Leaf)) { throw "Missing SSL configuration: $ssl" }
if (!$Info -and !$Listing -and ($Interactive -or $InputFile)) {
    $Listing = Join-Path $root 'build/linux/lab3/calculator.asm'
    Push-Location -LiteralPath $root
    try {
        & wsl.exe -d Ubuntu -- make -s lab3-example INPUT=examples/lab3/calculator.spo
        if ($LASTEXITCODE) { throw 'Calculator build failed in Ubuntu. Check wsl.exe -d Ubuntu -- make doctor.' }
    } finally {
        Pop-Location
    }
}
if ($Listing -and !(Test-Path -LiteralPath $Listing -PathType Leaf)) {
    throw "Listing not found: $Listing. Run wsl.exe -d Ubuntu -- make lab3, or use ./tools/remote.ps1 -Interactive to build the calculator."
}
$profileFile = Join-Path $env:LOCALAPPDATA 'SPO-Lab3/RemoteTasks.xml'
$oldLogin = $env:Portable_RemoteTasks_Manager_Login
$oldPassword = $env:Portable_RemoteTasks_Manager_Password
function Start-LabTask([string]$Name, [string[]]$Parameters) {
    $result = & $Manager -sslcfg $ssl -s $Name -w -id @Parameters
    $task = [regex]::Match(($result -join ''), '[0-9a-fA-F-]{36}').Value
    if (!$task) { throw "$Name failed. $result" }
    Write-Host "$Name $task"
    return $task
}
function Save-LabResult($Task, $Name, $Path) {
    $tmp = "$Path.$Task.tmp"
    foreach ($attempt in 1..2) {
        & $Manager -sslcfg $ssl -g $Task -r $Name -o $tmp
        if (!$LASTEXITCODE -and (Test-Path -LiteralPath $tmp)) {
            Move-Item -LiteralPath $tmp -Destination $Path -Force
            return
        }
    }
    & $Manager -sslcfg $ssl -g $Task
    throw "Cannot get $Name"
}
try {
    if (!$oldLogin -or !$oldPassword) {
        if (!(Test-Path $profileFile)) { throw 'Run ./tools/remote-login.ps1 first.' }
        $saved = Import-Clixml -LiteralPath $profileFile
        $env:Portable_RemoteTasks_Manager_Login = [Net.NetworkCredential]::new('', $saved.Login).Password
        $env:Portable_RemoteTasks_Manager_Password = [Net.NetworkCredential]::new('', $saved.Password).Password
    }
    if ($Info) { & $Manager -sslcfg $ssl -t $Info; return }
    if (!$Listing) { & $Manager -sslcfg $ssl -a; return }
    $target = (Resolve-Path "$PSScriptRoot/../vm/spo17.target.pdsl").Path
    $asm = (Resolve-Path -LiteralPath $Listing).Path
    $name = [IO.Path]::GetFileNameWithoutExtension($asm)
    $folder = Join-Path $PSScriptRoot "../build/lab3/$name"
    $null = New-Item -ItemType Directory -Force -Path $folder
    $model = @('definitionFile', $target, 'archName', 'spo17')
    $stamp = Join-Path $folder 'inputs.txt'
    $inputs = ((Get-FileHash -LiteralPath $asm, $target).Hash -join ' ')
    $binary = Join-Path $folder "$name.ptptb"
    if (!$Reuse) {
        $id = Start-LabTask Assemble ($model + @('asmListing', $asm))
        Save-LabResult $id 'out.ptptb' $binary
        Set-Content -LiteralPath $stamp -Value $inputs -Encoding ascii
    } elseif (!(Test-Path $binary) -or !(Test-Path $stamp) -or (Get-Content $stamp) -ne $inputs) {
        throw 'Missing or stale binary. Run without -Reuse.'
    }
    if (!(Get-Item $binary).Length) { throw 'Empty binary' }
    $run = $model + @('binaryFileToRun', $binary, 'ipRegStorageName', 'ip',
             'codeRamBankName', 'ram', 'finishMnemonicName', 'hlt',
             'stdinRegStName', 'inp', 'stdoutRegStName', 'outp')
    Write-Host "Binary $binary"
    if ($Interactive) {
        Write-Host 'Interactive mode. Enter one expression, e.g. 17 + 25'
        & $Manager -sslcfg $ssl -s ExecuteBinaryWithInteractiveInput -il @run
        if ($LASTEXITCODE) { throw 'Interactive session failed.' }
    } elseif ($InputFile) {
        $job = Start-LabTask ExecuteBinaryWithInput ($run + @('inputFile', $inputPath))
        Save-LabResult $job 'stdout.txt' "$folder/stdout.txt"
        Save-LabResult $job 'stderr.txt' "$folder/stderr.txt"
        if ($Trace) { Save-LabResult $job 'trace.txt' "$folder/trace.txt" }
        if ((Get-Item "$folder/stderr.txt").Length) { throw (Get-Content "$folder/stderr.txt" -Raw) }
        Get-Content "$folder/stdout.txt" -Raw
    }
} finally {
    $env:Portable_RemoteTasks_Manager_Login = $oldLogin
    $env:Portable_RemoteTasks_Manager_Password = $oldPassword
}
