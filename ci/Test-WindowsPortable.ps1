[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string] $PortableRoot,
    [ValidateRange(5, 300)]
    [int] $TimeoutSeconds = 60
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$portablePath = (Resolve-Path -LiteralPath $PortableRoot).Path
$programPath = Join-Path $portablePath "Program"
$executablePath = Join-Path $programPath "StepMania.exe"

$requiredFiles = @(
    "Portable.ini",
    "Program/StepMania.exe",
    "Program/StepMania.vdi",
    "Program/avcodec-55.dll",
    "Program/avformat-55.dll",
    "Program/avutil-52.dll",
    "Program/swscale-2.dll",
    "Program/parallel_lights_io.dll",
    "Data/splash.png",
    "Data/Defaults.ini",
    "Data/Footnotes/dancer.js",
    "Themes/_fallback/Sounds/GameplayAssist step click.wav",
    "Songs/instructions.txt"
)

$requiredDirectories = @(
    "Announcers",
    "Data",
    "NoteSkins",
    "Scripts",
    "Songs/StepMania 5",
    "Themes/_fallback",
    "Themes/default",
    "Themes/chiikawa"
)

$missing = [System.Collections.Generic.List[string]]::new()
foreach ($relativePath in $requiredFiles) {
    $candidate = Join-Path $portablePath $relativePath
    if (-not (Test-Path -LiteralPath $candidate -PathType Leaf)) {
        $missing.Add($relativePath)
    }
}
foreach ($relativePath in $requiredDirectories) {
    $candidate = Join-Path $portablePath $relativePath
    if (-not (Test-Path -LiteralPath $candidate -PathType Container)) {
        $missing.Add("$relativePath/")
    }
}

if ($missing.Count -gt 0) {
    throw "Portable layout is missing required paths:`n - $($missing -join "`n - ")"
}

# Validate the executable without relying on a Visual Studio environment in PATH.
$stream = [System.IO.File]::OpenRead($executablePath)
$reader = [System.IO.BinaryReader]::new($stream)
try {
    if ($reader.ReadUInt16() -ne 0x5a4d) {
        throw "StepMania.exe does not have an MZ executable header."
    }

    $stream.Position = 0x3c
    $peOffset = $reader.ReadInt32()
    if ($peOffset -lt 0x40 -or $peOffset -gt ($stream.Length - 6)) {
        throw "StepMania.exe has an invalid PE header offset: $peOffset"
    }

    $stream.Position = $peOffset
    if ($reader.ReadUInt32() -ne 0x00004550) {
        throw "StepMania.exe does not have a PE signature."
    }

    $machine = $reader.ReadUInt16()
    if ($machine -ne 0x8664) {
        throw ("StepMania.exe is not an x64 PE image (machine 0x{0:x4})." -f $machine)
    }
}
finally {
    $reader.Dispose()
    $stream.Dispose()
}

$fileVersion = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($executablePath)
if (
    $fileVersion.FileMajorPart -ne 6 -or $fileVersion.FileMinorPart -ne 0 `
    -or $fileVersion.ProductMajorPart -ne 6 -or $fileVersion.ProductMinorPart -ne 0
) {
    throw "StepMania.exe has unexpected Windows version metadata: $($fileVersion.FileVersion)"
}

Write-Host "Portable layout, x64 PE, and Windows 6.0 version validation passed."

$smokeXmlPath = Join-Path $portablePath "Lua.xml"
$runtimeGeneratedPaths = @(
    $smokeXmlPath,
    (Join-Path $portablePath "Cache"),
    (Join-Path $portablePath "Logs"),
    (Join-Path $portablePath "Save"),
    (Join-Path $portablePath "Screenshots"),
    (Join-Path $portablePath "crashinfo.txt")
)

# Run the same headless child used by the dashboard, with the bundled DLLs.
$movieTest = Join-Path ([IO.Path]::GetTempPath()) ("StepMania movie " + [guid]::NewGuid())
New-Item -ItemType Directory -Path $movieTest | Out-Null
try {
    $fixtures = Join-Path $PSScriptRoot "../src/tests/fixtures"
    $movies = @(
        @{ Name = "blue MP4"; Extension = "mp4"; Width = 96; Height = 36; Channel = 2 },
        @{ Name = "green Xvid AVI"; Extension = "avi"; Width = 160; Height = 50; Channel = 1 },
        @{ Name = "empty AVI"; Extension = "avi"; Width = 0 }
    )
    foreach ($movie in $movies) {
        $extension = $movie.Extension
        $source = Join-Path $movieTest "source.$extension"
        if ($movie.Width) {
            Copy-Item -LiteralPath (Join-Path $fixtures "dashboard-banner.$extension") -Destination $source
        }
        else { [IO.File]::WriteAllBytes($source, [byte[]]::new(0)) }
        Write-Host "Checking dashboard thumbnail for $($movie.Name)."
        $worker = Start-Process -FilePath $executablePath -WorkingDirectory $movieTest `
            -ArgumentList "--dashboard-movie-thumbnail", $extension -PassThru
        try {
            if (-not $worker.WaitForExit(15000)) {
                $worker.Kill($true)
                $worker.WaitForExit()
                throw "Dashboard movie worker timed out on $extension."
            }
            $framePath = Join-Path $movieTest "frame"
            if ($movie.Width) {
                if ($worker.ExitCode -ne 0) {
                    $bytes = if (Test-Path -LiteralPath $framePath) { (Get-Item -LiteralPath $framePath).Length } else { 0 }
                    throw "Movie worker for $($movie.Name) exited with code $($worker.ExitCode) after writing $bytes bytes."
                }
                $frame = [IO.File]::ReadAllBytes($framePath)
                if ($frame.Length -ne (8 + $movie.Width * $movie.Height * 4) -or
                    [BitConverter]::ToUInt32($frame, 0) -ne $movie.Width -or
                    [BitConverter]::ToUInt32($frame, 4) -ne $movie.Height -or $frame[8 + $movie.Channel] -lt 200) {
                    throw "The dashboard worker returned the wrong frame for $($movie.Name)."
                }
                foreach ($channel in (0..2)) {
                    if ($channel -ne $movie.Channel -and $frame[8 + $channel] -gt 40) {
                        throw "Unexpected pixel color for $($movie.Name)."
                    }
                }
            }
            elseif ($worker.ExitCode -ne 2 -or (Get-Item -LiteralPath $framePath).Length -eq 0) {
                throw "The dashboard worker did not report the empty AVI as unreadable."
            }
            Remove-Item -LiteralPath $framePath, $source
        }
        finally { $worker.Dispose() }
    }
    Write-Host "Dashboard movie thumbnail and unreadable AVI checks passed."
}
finally { Remove-Item -LiteralPath $movieTest -Recurse -Force }

foreach ($generatedPath in $runtimeGeneratedPaths) {
    if (Test-Path -LiteralPath $generatedPath) {
        throw "The freshly staged portable tree is not clean: $generatedPath already exists."
    }
}

# Avoid creating a GUI splash window in the hosted runner. Because Portable.ini
# is present, this preference file is also evidence that user state is being
# read from the staged tree instead of the runner profile.
$smokeSavePath = Join-Path $portablePath "Save"
New-Item -ItemType Directory -Path $smokeSavePath -Force | Out-Null
[System.IO.File]::WriteAllText(
    (Join-Path $smokeSavePath "Preferences.ini"),
    "[Options]`nShowLoadingWindow=0`nLogToDisk=1`nForceLogFlush=1`n",
    [System.Text.UTF8Encoding]::new($false)
)

$process = $null
try {
    $process = Start-Process `
        -FilePath $executablePath `
        -ArgumentList "--ExportLuaInformation" `
        -WorkingDirectory $portablePath `
        -PassThru

    if (-not $process.WaitForExit($TimeoutSeconds * 1000)) {
        $process.Kill($true)
        $process.WaitForExit()
        throw "StepMania runtime smoke test timed out after $TimeoutSeconds seconds."
    }

    if ($process.ExitCode -ne 0) {
        throw "StepMania runtime smoke test exited with code $($process.ExitCode)."
    }

    if (-not (Test-Path -LiteralPath $smokeXmlPath -PathType Leaf)) {
        throw "StepMania exited successfully but did not create Lua.xml."
    }

    [xml] $luaDocument = Get-Content -LiteralPath $smokeXmlPath -Raw
    $namespaceUri = "http://www.stepmania.com"
    $namespaceManager = [System.Xml.XmlNamespaceManager]::new($luaDocument.NameTable)
    $namespaceManager.AddNamespace("sm", $namespaceUri)
    $versionNode = $luaDocument.SelectSingleNode("/sm:Lua/sm:Version", $namespaceManager)
    if (
        $luaDocument.DocumentElement.LocalName -ne "Lua" `
        -or $luaDocument.DocumentElement.NamespaceURI -ne $namespaceUri `
        -or $null -eq $versionNode `
        -or [string]::IsNullOrWhiteSpace($versionNode.InnerText)
    ) {
        throw "The generated Lua.xml has an unexpected schema or no populated Version element."
    }

    if ($versionNode.InnerText -notmatch '^StepMania6\.0(?:[.-]|$)') {
        throw "The runtime still reports an unexpected version: $($versionNode.InnerText)"
    }
    if ($null -eq $luaDocument.SelectSingleNode(
        "/sm:Lua/sm:Classes/sm:Class[@name='SongOptions']/sm:Function[@name='AssistStepClick']", $namespaceManager
    )) {
        throw "The executable does not expose the Step Click option required by the packaged Assist menu."
    }

    # The smoke preferences deliberately omit Theme. Check what startup selected
    # rather than only checking that the Chiikawa files were packaged.
    $runtimeLog = Get-Content -LiteralPath (Join-Path $portablePath "Logs/log.txt") -Raw
    $themeLoads = [regex]::Matches(
        $runtimeLog, 'ThemeManager::SwitchThemeAndLanguage: "([^"]+)"'
    )
    if ($themeLoads.Count -eq 0 -or $themeLoads[$themeLoads.Count - 1].Groups[1].Value -ne "chiikawa") {
        throw "A fresh portable installation did not start with the Chiikawa theme."
    }

    Write-Host "Runtime smoke test passed: $($versionNode.InnerText); fresh default theme: chiikawa"
}
finally {
    if ($null -ne $process -and -not $process.HasExited) {
        $process.Kill($true)
        $process.WaitForExit()
    }

    # Keep transient smoke-test state out of the distributed portable archive.
    foreach ($generatedPath in $runtimeGeneratedPaths) {
        if (Test-Path -LiteralPath $generatedPath) {
            Remove-Item -LiteralPath $generatedPath -Recurse -Force
        }
    }
}
