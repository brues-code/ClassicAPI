# Markdown helpers shared by the docs/api generators (Update-ApiIndex.ps1,
# Update-CVarList.ps1). Dot-source it: `. (Join-Path $PSScriptRoot 'ApiDocs.Common.ps1')`.

$utf8 = New-Object System.Text.UTF8Encoding($false)

# GitHub's heading anchor: link and image syntax reduced to its text,
# lowercased, everything but letters, marks, digits, connector punctuation,
# hyphens and spaces dropped, spaces turned into hyphens. A repeated anchor
# gets -1, -2, ... in document order.
function Get-Anchor([string] $text, [hashtable] $seen) {
    $text = $text -replace '!?\[([^\]]*)\]\([^)]*\)', '$1'
    $base = ($text.ToLowerInvariant() -replace '[^\p{L}\p{M}\p{N}\p{Pc}\- ]', '') -replace ' ', '-'
    $anchor = $base
    if ($seen.ContainsKey($base)) {
        do {
            $seen[$base]++
            $anchor = "$base-$($seen[$base])"
        } while ($seen.ContainsKey($anchor))
    }
    $seen[$anchor] = 0
    return $anchor
}

# The lines of one page outside fenced code blocks. Each is
# { Level; Text }: Level 1..6 and the heading's text for a heading (which may
# sit in a blockquote, `> ## ...`, which GitHub still anchors), Level 0 and
# the whole line for any other line.
function Get-MarkdownLines([string] $path) {
    $lines = [IO.File]::ReadAllText($path, $utf8) -split "`n"
    $fence = $null
    foreach ($line in $lines) {
        $line = $line.TrimEnd("`r")
        if ($line -match '^\s*(`{3,}|~{3,})') {
            $mark = $Matches[1]
            if ($null -eq $fence) { $fence = $mark; continue }
            if ($mark[0] -eq $fence[0] -and $mark.Length -ge $fence.Length -and $line.Trim() -eq $mark) {
                $fence = $null
            }
            continue
        }
        if ($null -ne $fence) { continue }
        if ($line -match '^(?:>\s*)?(#{1,6})\s+(.*?)\s*#*\s*$') {
            [pscustomobject]@{ Level = $Matches[1].Length; Text = $Matches[2] }
        } else {
            [pscustomobject]@{ Level = 0; Text = $line }
        }
    }
}

# The headings of one page, outside fenced code blocks.
function Get-Headings([string] $path) {
    Get-MarkdownLines $path | Where-Object { $_.Level -gt 0 }
}

# Every docs/api page but the generated README index, in ordinal order so
# Windows and Linux runners agree.
function Get-ApiPages([string] $apiDir) {
    $pages = [IO.Directory]::GetFiles($apiDir, '*.md') |
        Where-Object { [IO.Path]::GetFileName($_) -ne 'README.md' }
    [Array]::Sort($pages, [StringComparer]::OrdinalIgnoreCase)
    return $pages
}

# Writes `$content` to `$path` (shown as `$label`), or with -Check only
# compares. Returns 0, or 1 for -Check when the file is out of date or
# missing.
#
# The compare is ordinal. -ne compares by culture, and under ICU
# (PowerShell 7 on Linux, what CI runs) that ignores control characters, so
# two texts that differ only in one would compare equal.
function Update-GeneratedFile([string] $path, [string] $label, [string] $content,
                              [string] $script, [switch] $Check) {
    $current = if ([IO.File]::Exists($path)) {
        [IO.File]::ReadAllText($path, $utf8) -replace "`r`n", "`n"
    } else { $null }
    $same = $null -ne $current -and [string]::Equals($content, $current, [StringComparison]::Ordinal)
    if ($Check) {
        if (-not $same) {
            Write-Host "$label is out of date. Run ./tools/$script and commit the result."
            return 1
        }
        Write-Host "$label is up to date."
        return 0
    }
    if (-not $same) {
        [IO.File]::WriteAllText($path, $content, $utf8)
        Write-Host "$label updated."
    } else {
        Write-Host "$label already up to date."
    }
    return 0
}

# Replaces everything after the line `$marker` (a `## ` heading) in the
# docs/api page `$path` with `$generated` (lines, the heading first), through
# Update-GeneratedFile. The marker search is ordinal, as the compare is
# (String.IndexOf(string) compares by culture).
function Update-GeneratedTail([string] $path, [string] $marker, [string[]] $generated,
                              [string] $script, [switch] $Check) {
    $name = [IO.Path]::GetFileName($path)
    $current = [IO.File]::ReadAllText($path, $utf8) -replace "`r`n", "`n"
    $at = $current.IndexOf("`n$marker`n", [StringComparison]::Ordinal)
    if ($at -lt 0) { throw "${name} has no '$marker' heading" }
    $result = $current.Substring(0, $at + 1) + ($generated -join "`n") + "`n"
    return Update-GeneratedFile $path "docs/api/$name" $result $script -Check:$Check
}
