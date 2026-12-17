# Shared release notes and asset validation for the release scripts.
function Get-WinLuachReleaseNotes {
    param([string]$ChangelogPath, [string]$Version, [string]$BuildDate)

    if (-not (Test-Path -LiteralPath $ChangelogPath -PathType Leaf)) {
        throw "Changelog not found: $ChangelogPath"
    }
    $content = Get-Content -LiteralPath $ChangelogPath -Raw
    $sections = [regex]::Matches($content, '(?ms)^##\s+([^\r\n]+)\r?\n(.*?)(?=^##\s+|\z)')
    $section = $sections | Where-Object { $_.Groups[1].Value.Trim() -eq $Version } | Select-Object -First 1
    if (-not $section) {
        $section = $sections | Where-Object { $_.Groups[1].Value.Trim() -eq 'Unreleased' } | Select-Object -First 1
    }
    $notes = "Release $Version`nBuilt $BuildDate"
    if ($section -and $section.Groups[2].Value.Trim()) {
        $notes += "`n`n" + $section.Groups[2].Value.Trim()
    }
    return $notes
}
