[CmdletBinding()]
param(
    [string]$IntroSequenceDir,
    [string]$LoadingSequenceDir,
    [string]$IntroSource,
    [string]$LoadingSource,
    [string]$OutputDir,
    [string]$OutputPrefix = '',
    [int]$Crf = 18,
    [string]$MaxRate = '10M',
    [switch]$SkipIntroLogo,
    [switch]$NoUpscale
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$outDir = if ($OutputDir) {
    if ([IO.Path]::IsPathRooted($OutputDir)) { $OutputDir } else { Join-Path $root $OutputDir }
} else {
    Join-Path $root 'Content/Movies'
}
$logo = Join-Path $root 'ArtSource/UI/V2/Branding/T_Official_Dominonline.png'
if (!(Test-Path -LiteralPath $logo)) { throw "Official logo not found: $logo" }

$ffmpeg = Get-Command ffmpeg -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
$ffprobe = Get-Command ffprobe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
if (!$ffmpeg -or !$ffprobe) { throw 'Install FFmpeg with winget install Gyan.FFmpeg, then reopen PowerShell.' }
[IO.Directory]::CreateDirectory($outDir) | Out-Null

function Get-PngSequencePattern([string]$dir) {
    $resolved = if ([IO.Path]::IsPathRooted($dir)) { $dir } else { Join-Path $root $dir }
    $first = Get-ChildItem -LiteralPath $resolved -Filter '*.png' | Sort-Object Name | Select-Object -First 1
    if (!$first) { throw "No PNG frames found in $resolved" }
    if ($first.Name -match '^(.*?)(\d+)\.png$') {
        $prefix = $Matches[1]
        $digits = $Matches[2].Length
        $startNum = [int]$Matches[2]
        return @{
            Pattern = Join-Path $resolved ("${prefix}%0${digits}d.png")
            StartNumber = $startNum
            Count = (Get-ChildItem -LiteralPath $resolved -Filter '*.png' | Measure-Object).Count
        }
    }
    throw "Unrecognized PNG sequence filename format: $($first.Name)"
}

function Probe-Video([string]$path) {
    $json = & $ffprobe.Source -v error -select_streams v:0 -show_entries stream=width,height,r_frame_rate,codec_name,profile,pix_fmt,bit_rate:format=duration,size,bit_rate -of json $path | ConvertFrom-Json
    return $json
}

function Encode-BrandingVideo([string]$kind, [string]$seqDir, [string]$videoSrc) {
    $isLoading = ($kind -eq 'Loading')
    $target = Join-Path $outDir ("${OutputPrefix}${kind}.mp4")
    $temp = Join-Path $outDir ('.' + [guid]::NewGuid() + '.mp4')

    $inputs = @('-nostdin', '-hide_banner', '-loglevel', 'error')
    $durationSec = 0.0

    if ($seqDir) {
        $seq = Get-PngSequencePattern $seqDir
        $durationSec = [double]$seq.Count / 30.0
        $inputs += @('-framerate', '30', '-start_number', "$($seq.StartNumber)", '-i', $seq.Pattern)
    } elseif ($videoSrc) {
        $resolvedSrc = (Get-Item -LiteralPath $videoSrc).FullName
        $probe = Probe-Video $resolvedSrc
        $inW = [int]$probe.streams[0].width
        $inH = [int]$probe.streams[0].height
        $durationSec = [double]::Parse($probe.format.duration, [cultureinfo]::InvariantCulture)
        if ($NoUpscale -and ($inW -lt 1920 -or $inH -lt 1080)) {
            throw "$kind source is ${inW}x${inH}, below 1920x1080 and -NoUpscale is set."
        }
        $inputs += @('-i', $resolvedSrc)
    } else {
        throw "Provide either -${kind}SequenceDir or -${kind}Source."
    }

    $scaleFilter = if ($NoUpscale) {
        'fps=30,setsar=1'
    } else {
        'scale=1920:1080:force_original_aspect_ratio=increase:flags=lanczos,crop=1920:1080,fps=30,setsar=1'
    }

    $args = @() + $inputs
    if (!$isLoading -and !$SkipIntroLogo) {
        # Smoothly fade in a subtle warm scrim and the official Dominonline logo
        # during the final ~1.5s of the intro so the last frame is a crisp logo hold card.
        $logoStart = [math]::Max(0.5, $durationSec - 1.55)
        $logoFadeDur = 0.45
        $stStr = $logoStart.ToString('0.###', [cultureinfo]::InvariantCulture)
        $fdStr = $logoFadeDur.ToString('0.###', [cultureinfo]::InvariantCulture)
        $scrimEnd = ($logoStart + $logoFadeDur).ToString('0.###', [cultureinfo]::InvariantCulture)

        $args += @('-loop', '1', '-framerate', '30', '-i', $logo)
        $graph = "[0:v]${scaleFilter},fade=in:st=0:d=0.30,format=rgba[base];"
        $graph += "color=c=0x100B07@0.58:s=1920x1080:r=30,format=rgba,fade=in:st=${stStr}:d=${fdStr}:alpha=1[scrim];"
        $graph += "[base][scrim]overlay=0:0:shortest=1[dimmed];"
        $graph += "[1:v]scale=520:520:flags=lanczos,format=rgba,fade=in:st=${stStr}:d=${fdStr}:alpha=1[mark];"
        $graph += "[dimmed][mark]overlay=(W-w)/2:(H-h)/2-20:shortest=1,format=yuv420p[out]"
        $args += @('-filter_complex', $graph, '-map', '[out]')
    } else {
        $args += @('-map', '0:v:0', '-vf', "${scaleFilter},format=yuv420p")
    }

    $args += @(
        '-an',
        '-c:v', 'libx264',
        '-profile:v', 'high',
        '-level:v', '4.1',
        '-pix_fmt', 'yuv420p',
        '-preset', 'slow',
        '-crf', "$Crf",
        '-maxrate', $MaxRate,
        '-bufsize', '20M',
        '-movflags', '+faststart',
        $temp
    )

    try {
        & $ffmpeg.Source @args
        if ($LASTEXITCODE) { throw "FFmpeg failed encoding $kind." }

        if (!$isLoading) {
            # Extract 1920x1080 IntroHold.png from the final frame of Intro.
            $holdPath = Join-Path $outDir ("${OutputPrefix}IntroHold.png")
            & $ffmpeg.Source -y -v error -sseof -0.1 -i $temp -map '0:v:0' -frames:v 1 -update 1 $holdPath
            if ($LASTEXITCODE -or !(Test-Path -LiteralPath $holdPath)) { throw "FFmpeg failed extracting $holdPath." }
        }

        if ([IO.File]::Exists($target)) {
            [IO.File]::Replace($temp, $target, ($temp + '.bak'))
            [IO.File]::Delete($temp + '.bak')
        } else {
            [IO.File]::Move($temp, $target)
        }
        return (Get-Item -LiteralPath $target)
    } finally {
        if ([IO.File]::Exists($temp)) { [IO.File]::Delete($temp) }
    }
}

$written = @()
if ($IntroSequenceDir -or $IntroSource) {
    $written += Encode-BrandingVideo 'Intro' $IntroSequenceDir $IntroSource
}
if ($LoadingSequenceDir -or $LoadingSource) {
    $written += Encode-BrandingVideo 'Loading' $LoadingSequenceDir $LoadingSource
}
if ($written.Count -eq 0) {
    throw 'Specify -IntroSequenceDir / -LoadingSequenceDir or -IntroSource / -LoadingSource.'
}

$totalBytes = ($written | Measure-Object -Property Length -Sum).Sum
foreach ($f in $written) {
    Write-Output ("Encoded: {0} ({1:N2} MB)" -f $f.FullName, ($f.Length / 1MB))
}
if ($written.Count -ge 2) {
    Write-Output ("Combined size: {0:N2} MB (limit: 15.00 MB)" -f ($totalBytes / 1MB))
    if ($totalBytes -ge 15728640) {
        throw ("Combined video size {0:N2} MB exceeds 15 MB budget." -f ($totalBytes / 1MB))
    }
}
