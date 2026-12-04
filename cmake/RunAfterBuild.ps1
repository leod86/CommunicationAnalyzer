param(
    [Parameter(Mandatory = $true)]
    [string]$Executable,

    [Parameter(Mandatory = $true)]
    [string]$QtBinDir
)

if (-not (Test-Path -LiteralPath $Executable -PathType Leaf)) {
    throw "CommunicationAnalyzer executable does not exist: $Executable"
}

$executableDirectory = Split-Path -Parent $Executable
$env:Path = "$executableDirectory;$QtBinDir;$env:Path"

Start-Process -FilePath $Executable -WorkingDirectory $executableDirectory
