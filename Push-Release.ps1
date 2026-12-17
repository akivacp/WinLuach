# ==============================================================================
# Push-Release.ps1
# Commits pending changes, pushes to GitHub, tags, and creates a release.
# Does NOT build - use Build-Release.ps1 for a full build+publish cycle.
# Run from the WinLuach project root.
# ==============================================================================

param(
    [switch]$Publish
)

$ErrorActionPreference = 'Stop'

# --- 1. Show that no build is performed ---
Write-Host "Push-Release: skipping build (use Build-Release.ps1 to build)." -ForegroundColor Cyan

# --- 2. Read version from Version.h ---
$versionHeader = Join-Path $PSScriptRoot "WinLuach\Version.h"
$major = (Select-String '#define WINLUACH_VERSION_MAJOR\s+(\d+)' $versionHeader).Matches[0].Groups[1].Value
$minor = (Select-String '#define WINLUACH_VERSION_MINOR\s+(\d+)' $versionHeader).Matches[0].Groups[1].Value
$build = (Select-String '#define WINLUACH_VERSION_BUILD\s+(\d+)' $versionHeader).Matches[0].Groups[1].Value
$version = "$major.$minor.$build"
$tag     = "v$version"
$dateMatch = Select-String '#define WINLUACH_BUILD_DATE_TEXT\s+L"([^"]+)"' $versionHeader
$buildDate = if ($dateMatch) { $dateMatch.Matches[0].Groups[1].Value } else { "unknown" }
$changelogPath = Join-Path $PSScriptRoot 'CHANGELOG.md'
. (Join-Path $PSScriptRoot 'ReleaseNotes.ps1')
$releaseNotes = Get-WinLuachReleaseNotes $changelogPath $version $buildDate
Write-Host "Version: $tag (built $buildDate)" -ForegroundColor Cyan

# --- 3. Find the existing release binary ---
$exeOut = Join-Path $PSScriptRoot "x64\Release\WinLuach.exe"

if (-not (Test-Path $exeOut)) {
    Write-Error "Release binary not found. Run Build-Release.ps1 first."
}

# --- Stop if this version is already released (this script does not build) ---
try {
    $null = Invoke-RestMethod "https://api.github.com/repos/akivacp/WinLuach/releases/tags/$tag" -ErrorAction Stop
    Write-Host "$tag is already released on GitHub. Nothing was committed or published." -ForegroundColor Red
    Write-Host "Push-Release.ps1 does not build a new version. To publish your changes, run:" -ForegroundColor Yellow
    Write-Host "  powershell -ExecutionPolicy Bypass -File .\Build-Release.ps1 -Publish"
    Write-Host "`nPress any key to exit..."
    $null = $Host.UI.RawUI.ReadKey("NoEcho,IncludeKeyDown")
    return
} catch {
    # 404 = not released yet, which is what we want; any other error: carry on
}

# --- 4. Ask whether to publish ---
Write-Host ""
if (-not $Publish) {
    $answer = Read-Host "Publish $tag to GitHub Releases? [Y/N]"
    $Publish = $answer -match '^[Yy]'
}
if (-not $Publish) {
    Write-Host "Skipped GitHub publish." -ForegroundColor Cyan
    Write-Host "`nPress any key to exit..."
    $null = $Host.UI.RawUI.ReadKey("NoEcho,IncludeKeyDown")
    return
}

# --- 6. Commit and push any pending source changes ---
git add -- CHANGELOG.md AGENTS.md ReleaseNotes.ps1
if ($LASTEXITCODE -ne 0) { throw 'Could not stage release documentation.' }
$pendingChanges = git status --porcelain --untracked-files=no
if ($LASTEXITCODE -ne 0) { Write-Error "git status failed." }
if ($pendingChanges) {
    Write-Host "Committing pending source changes ..." -ForegroundColor Yellow
    # New files must be staged explicitly before publishing.
    git add -u
    if ($LASTEXITCODE -ne 0) { Write-Error "git add failed." }

    # Guard: never publish personal data, local tooling, or nested repos
    $newFiles = @(git diff --cached --name-only --diff-filter=A)
    $nested   = @(git diff --cached --raw | Where-Object { $_ -match '^:\S+ 160000 ' } | ForEach-Object { ($_ -split "`t")[-1] })
    $blocked  = @($newFiles | Where-Object {
        $_ -match '(^|/)(settings|events|locations)\.json$' -or
        $_ -match '(^|/)WinLuach_.*backup.*\.json$' -or
        $_ -match '(^|/)\.(claude|codex)/' -or $_ -match '^temp-clone/' -or $_ -match '\.log$'
    }) + $nested
    if ($blocked.Count -gt 0) {
        git reset -q
        Write-Error "Refusing to publish private/local files (nothing was committed):`n  $($blocked -join "`n  ")"
    }
    if ($newFiles.Count -gt 0) {
        Write-Host "These NEW files will be published to GitHub:" -ForegroundColor Yellow
        $newFiles | ForEach-Object { Write-Host "  $_" }
        $ok = Read-Host "Publish these new files? [Y/N]"
        if ($ok -notmatch '^[Yy]') {
            git reset -q
            Write-Error "Publish cancelled. Nothing was committed."
        }
    }

    git commit -m "Release $version"
    if ($LASTEXITCODE -ne 0) { Write-Error "git commit failed." }
}
Write-Host "Pushing source to origin ..." -ForegroundColor Yellow
git push -u origin HEAD
if ($LASTEXITCODE -ne 0) { Write-Error "git push failed." }

# --- 7. Create and push git tag ---
$existingTag = git tag -l $tag
if ($existingTag) {
    Write-Host "Tag $tag already exists locally - skipping tag creation." -ForegroundColor Yellow
} else {
    git tag $tag
    if ($LASTEXITCODE -ne 0) { Write-Error "Failed to create git tag $tag." }
}

Write-Host "Pushing tag $tag ..." -ForegroundColor Yellow
git push origin $tag
if ($LASTEXITCODE -ne 0) { Write-Error "Failed to push tag $tag to origin." }

# --- 8. Create the GitHub release (gh CLI if installed, otherwise the browser) ---
if (Get-Command gh -ErrorAction SilentlyContinue) {
    if ($exeOut) {
        Write-Host "Creating GitHub release $tag and uploading WinLuach.exe ..." -ForegroundColor Yellow
        gh release create $tag $exeOut $changelogPath `
            --title "WinLuach $version" `
            --notes $releaseNotes
    } else {
        Write-Host "Creating GitHub release $tag (no asset) ..." -ForegroundColor Yellow
        gh release create $tag `
            --title "WinLuach $version" `
            --notes $releaseNotes
    }

    if ($LASTEXITCODE -ne 0) { Write-Error "gh release create failed." }

    Write-Host "Published: https://github.com/akivacp/WinLuach/releases/tag/$tag" -ForegroundColor Green
} else {
    # Code and tag are pushed; the release (with the exe the updater downloads)
    # is finished on the GitHub page, pre-filled with tag, title and notes.
    $query = "tag=$tag&title=" + [uri]::EscapeDataString("WinLuach $version") +
             "&body=" + [uri]::EscapeDataString($releaseNotes)
    $newReleaseUrl = "https://github.com/akivacp/WinLuach/releases/new?$query"
    Write-Host "Code and tag pushed. gh CLI not found, so finish the release in the browser:" -ForegroundColor Yellow
    Write-Host "  1. Upload WinLuach.exe and $changelogPath to the page"
    Write-Host "  2. Click 'Publish release'"
    Write-Host "  $newReleaseUrl"
    Start-Process $newReleaseUrl
    if ($exeOut) { Start-Process explorer.exe "/select,`"$exeOut`"" }
}

Write-Host "`nPress any key to exit..."
$null = $Host.UI.RawUI.ReadKey("NoEcho,IncludeKeyDown")
