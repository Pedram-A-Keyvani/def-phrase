# Installs def-phrase on Windows, in PowerShell:
#
#     irm https://github.com/Pedram-A-Keyvani/def-phrase/releases/latest/download/install.ps1 | iex
#
# It downloads def-phrase with the C compiler it uses, checks it, puts it in a folder of your own
# (%LOCALAPPDATA%\Programs\def-phrase), and puts that folder on your PATH. It installs Git for Windows with winget when there
# is no git, as def-phrase fetches packages with it. It says all it does. Run it again for a newer version.
# DEF_PHRASE_FOLDER is another folder to put it in; DEF_PHRASE_FROM, another address or folder to take it from.
& {
    $ErrorActionPreference = 'Stop'
    $ProgressPreference = 'SilentlyContinue' # showing it makes a download many times slower
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
    $from = if ($env:DEF_PHRASE_FROM) { $env:DEF_PHRASE_FROM } else { 'https://github.com/Pedram-A-Keyvani/def-phrase/releases/latest/download' }
    $folder = if ($env:DEF_PHRASE_FOLDER) { $env:DEF_PHRASE_FOLDER } else { Join-Path $env:LOCALAPPDATA 'Programs\def-phrase' }
    $file = 'def-phrase-windows-x64.zip'
    $here = Join-Path ([IO.Path]::GetTempPath()) ('def-phrase-' + [guid]::NewGuid())
    New-Item -ItemType Directory $here | Out-Null
    try {
        Write-Host "Downloading $file..."
        foreach ($name in $file, 'SHA256SUMS') {
            if ($from -like 'http*') { Invoke-WebRequest "$from/$name" -OutFile (Join-Path $here $name) -UseBasicParsing }
            else { Copy-Item (Join-Path $from $name) $here }
        }
        $line = Get-Content (Join-Path $here 'SHA256SUMS') | Where-Object { $_ -match "\s\*?$([regex]::Escape($file))$" }
        if (-not $line -or ($line -split '\s')[0] -ne (Get-FileHash (Join-Path $here $file) -Algorithm SHA256).Hash) {
            throw "def-phrase is not installed: $file is not what was released. Try again."
        }
        Write-Host 'Unpacking it...'
        $new = Join-Path $here 'new'
        New-Item -ItemType Directory $new | Out-Null
        $tar = Join-Path $env:SystemRoot 'System32\tar.exe' # much faster, where Windows has it
        if (Test-Path $tar) { & $tar -xf (Join-Path $here $file) -C $new; if ($LASTEXITCODE) { throw "$file could not be unpacked" } }
        else { Expand-Archive (Join-Path $here $file) $new }
        # only what an earlier one put there goes, whatever else is in the folder
        New-Item -ItemType Directory $folder -Force | Out-Null
        foreach ($part in Get-ChildItem (Join-Path $new 'def-phrase')) {
            $old = Join-Path $folder $part.Name
            if (Test-Path $old) { Remove-Item $old -Recurse -Force }
            Move-Item $part.FullName $old
        }
    } finally { Remove-Item $here -Recurse -Force -ErrorAction SilentlyContinue }
    $version = & (Join-Path $folder 'def-phrase.exe') --version
    Write-Host "Installed $version in $folder."

    # the PATH of your account as it is written, with its %NAMES%
    $key = Get-Item 'HKCU:\Environment'
    $path = [string]$key.GetValue('Path', '', 'DoNotExpandEnvironmentNames')
    if (($path -split ';') -notcontains $folder) {
        New-ItemProperty 'HKCU:\Environment' Path -Value (($path.TrimEnd(';'), $folder | Where-Object { $_ }) -join ';') -PropertyType ExpandString -Force | Out-Null
        [Environment]::SetEnvironmentVariable('DEF_PHRASE_INSTALLING', $null, 'User') # tells the programs that are open
        Write-Host 'Put it on your PATH.'
    }
    if (($env:Path -split ';') -notcontains $folder) { $env:Path = "$folder;$env:Path" }

    if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
        if (Get-Command winget -ErrorAction SilentlyContinue) {
            Write-Host 'Installing Git for Windows, which def-phrase fetches packages with...'
            winget install --id Git.Git -e --source winget --accept-source-agreements --accept-package-agreements | Out-Host
            $env:Path += ";$env:ProgramFiles\Git\cmd"
        }
        if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
            Write-Host 'def-phrase also needs Git, to fetch packages. Install it from https://git-scm.com/download/win'
        }
    }
    Write-Host ''
    Write-Host 'Now, here or in a new window (start VS Code again if it is open):'
    Write-Host '    def-phrase new my-app from github.com/Pedram-A-Keyvani/def-phrase-lib'
    Write-Host '    def-phrase run my-app'
}
