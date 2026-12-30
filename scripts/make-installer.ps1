param(
    [Parameter(Mandatory = $true)][string]$Compiler,
    [string]$StageDirectory = "dist/windows",
    [string]$Output = "dist/AI-Launcher-Setup.exe",
    [string]$Version = ""
)
$ErrorActionPreference = "Stop"
$project = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
if (-not $Version) {
    $cmake = Get-Content -LiteralPath (Join-Path $project "CMakeLists.txt") -Raw
    if ($cmake -notmatch 'project\(AILauncher VERSION ([0-9.]+)') { throw "Project version not found." }
    $Version = $Matches[1]
}
$stage = (Resolve-Path $StageDirectory).Path
$compilerPath = (Resolve-Path $Compiler).Path
$outputPath = [System.IO.Path]::GetFullPath($Output)
if (-not (Test-Path -LiteralPath (Join-Path $stage "AI Launcher.exe"))) {
    throw "The staged application is missing."
}
$work = Join-Path $project "build/installer"
New-Item -ItemType Directory -Force $work, ([System.IO.Path]::GetDirectoryName($outputPath)) | Out-Null
$list = Join-Path $work "uninstall-files.nsh"
$lines = [System.Collections.Generic.List[string]]::new()
foreach ($file in Get-ChildItem -LiteralPath $stage -Recurse -File) {
    $relative = $file.FullName.Substring($stage.Length).TrimStart('\').Replace('$', '$$')
    $lines.Add(('Delete "$INSTDIR\{0}"' -f $relative))
}
foreach ($dir in Get-ChildItem -LiteralPath $stage -Recurse -Directory | Sort-Object { $_.FullName.Length } -Descending) {
    $relative = $dir.FullName.Substring($stage.Length).TrimStart('\').Replace('$', '$$')
    $lines.Add(('RMDir "$INSTDIR\{0}"' -f $relative))
}
Set-Content -LiteralPath $list -Value $lines -Encoding utf8
& $compilerPath /V2 "/DSTAGEDIR=$stage" "/DUNINSTALL_LIST=$list" "/DOUTFILE=$outputPath" "/DVERSION=$Version" "/DICON=$(Join-Path $project 'resources/ai-launcher.ico')" (Join-Path $project "packaging/windows/installer.nsi")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Output "Installer created at $outputPath"
