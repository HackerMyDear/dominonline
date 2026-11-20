[CmdletBinding()]
param(
    [ValidateNotNullOrEmpty()][string]$LoadingSource,
    [ValidateNotNullOrEmpty()][string]$IntroSource,
    [ValidateNotNullOrEmpty()][string]$HiggsfieldIntroSource
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$movies = Join-Path $root 'Content/Movies'
$logo = Join-Path $root 'ArtSource/UI/V2/Branding/T_Official_Dominonline.png'
$ffmpeg = Get-Command ffmpeg -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
if (!$ffmpeg) { throw 'Install FFmpeg with winget install Gyan.FFmpeg, then reopen PowerShell.' }
[IO.Directory]::CreateDirectory($movies) | Out-Null

function Write-Movie($name, $source) {
    $loading = $name -eq 'Loading'
    $target = Join-Path $movies "$name.mp4"
    # Stage beside the target so the source may be the existing movie itself.
    $temp = Join-Path $movies ('.' + [guid]::NewGuid() + '.mp4')
    $options = @('-nostdin','-hide_banner','-loglevel','error')
    if (!$loading -and $HiggsfieldIntroSource) {
        # Freeze the composed shot for the last 1.2 seconds of the startup slot.
        # Construct Azerbaijani characters explicitly for Windows PowerShell 5.1.
        $creatorRole = "Oyun yarad$([char]0x0131)c$([char]0x0131)s$([char]0x0131)"
        $creatorName = "$([char]0x018F)hm$([char]0x0259)dov S$([char]0x0259)nan"
        $fonts = (Join-Path $env:WINDIR 'Fonts').Replace('\','/').Replace(':','\:')
        $card = "drawbox=x=100:y=148:w=378:h=406:color=0x100C09@0.88:t=fill:enable='gte(n,54)',"
        $card += "drawbox=x=252:y=365:w=74:h=2:color=0xD9A754:t=fill:enable='gte(n,54)',"
        $card += "drawtext=fontfile='${fonts}/segoeui.ttf':text='${creatorRole}':fontsize=23:fontcolor=0xE8C98D:x=289-tw/2:y=389:enable='gte(n,54)',"
        $card += "drawtext=fontfile='${fonts}/segoeuib.ttf':text='${creatorName}':fontsize=37:fontcolor=0xFFF5E7:x=289-tw/2:y=428:enable='gte(n,54)',"
        $skipLabel = "$([char]0x00D6)t$([char]0x00FC)rm$([char]0x0259)k $([char]0x00FC)$([char]0x00E7)$([char]0x00FC)n toxun"
        $card += "drawtext=fontfile='${fonts}/segoeui.ttf':text='${skipLabel}':fontsize=19:fontcolor=0xDED3C3:x=289-tw/2:y=499:enable='gte(n,54)*lt(mod(n-54,18),13)'"
        # Trim the tiny DEV badge at the edge of the game reference.
        $graph = "[0:v]setpts=0.75*(PTS-STARTPTS),fps=30,scale=1280:720:force_original_aspect_ratio=increase,crop=1280:720,crop=1184:666:48:0,scale=1280:720:flags=lanczos,setsar=1,trim=end_frame=54,tpad=stop_mode=clone:stop=36,fade=in:d=0.18,${card}[scene];[1:v]scale=192:192[logo];[scene][logo]overlay=x=193:y=164:enable='gte(n,55)'[out]"
        $options += @('-i',$HiggsfieldIntroSource,'-loop','1','-framerate','30','-i',$logo,'-filter_complex',$graph,'-map','[out]','-frames:v',90,'-an')
    } elseif ($source) {
        $inputFile = (Get-Item -LiteralPath $source).FullName
        $options += @('-i',$inputFile,'-map','0:V:0','-vf',
            'scale=1280:720:force_original_aspect_ratio=increase:reset_sar=1,crop=1280:720,fps=30')
        if ($loading) { $options += '-an' }
        else { $options += @('-map','0:a:0?','-c:a','aac','-b:a','128k') }
    } else {
        $screens = Join-Path $root 'Saved/PremiumGameplayTable1/Screens'
        $shots = @('08_Gameplay_FourChairs_BrightCafe','02_Gameplay_Seat0_Landscape','07_Gameplay_LongChain_Landscape')
        foreach ($shot in $shots) {
            $options += @('-i',(Join-Path $screens ($shot+'_1280x720.png')))
        }
        $options += @('-loop','1','-framerate','30','-i',$logo)
        # Render the camera move before the dissolves. The cafe shot runs
        # continuously beneath the loading cutaway and returns to its start.
        $camera = "x='iw/2-iw/zoom/2':y='ih/2-ih/zoom/2':s=1280x720:fps=30"
        $wide = "[0:v]scale=2560:-1,zoompan=z='1.02+0.06*(1-cos(2*PI*clip((on-3)/113,0,1)))':d=120:${camera},setsar=1"
        $seat = "[1:v]scale=2560:-1,zoompan=z='1.15+on*0.0018':d=120:${camera},setsar=1"
        $chain = "[2:v]scale=2560:-1,zoompan=z='1.37+on*0.0025':d=120:${camera},setsar=1"
        if ($loading) {
            $frames = 120
            $graph = "${wide},split=2[a][again];${chain}[b];[a][b]xfade=duration=0.4:offset=1.05[m];[again]trim=start_frame=84,setpts=PTS-STARTPTS[c];[m][c]xfade=duration=0.4:offset=2.8[bg];[3:v]scale=150:150[mark];[bg][mark]overlay=W-w-48:(H-h)*0.5"
        } else {
            $frames = 90
            $graph = "${wide}[a];${seat}[b];${chain}[c];[a][b]xfade=duration=0.14:offset=0.72[m];[m][c]xfade=duration=0.16:offset=1.55,fade=in:st=0:d=0.25,drawbox=color=black@0.55:t=fill:enable='gte(t,2.1)'[bg];[3:v]scale=350:350,format=rgba,fade=in:st=1.98:d=0.30:alpha=1[mark];[bg][mark]overlay=(W-w)/2:(H-h)/2"
        }
        $options += @('-filter_complex_threads','2','-filter_complex',($graph+'[out]'),'-map','[out]','-frames:v',$frames,'-an')
    }
    try {
        & $ffmpeg.Source @options -c:v libx264 -profile:v main -pix_fmt yuv420p -preset medium -crf 19 -movflags +faststart $temp
        if ($LASTEXITCODE) { throw "FFmpeg failed encoding $name." }
        if ($source -and $loading) {
            $seconds = & ffprobe -v error -show_entries format=duration -of default=nw=1:nk=1 $temp
            if ($LASTEXITCODE) { throw 'ffprobe failed to measure Loading duration.' }
            $duration = [double]::Parse($seconds, [cultureinfo]::InvariantCulture)
            if ($duration -lt 3 -or $duration -gt 8) { Write-Warning "Loading duration is $duration seconds (expected 3 to 8)." }
            if ((Get-Item -LiteralPath $temp).Length -gt 12000000) { throw 'Loading output exceeds 12 MB.' }
        }
        if (!$loading) {
            # Write only the tail. With -update 1, the final decoded video
            # frame wins, even when an intro has a longer audio stream.
            $videoSeconds = & ffprobe -v error -select_streams v:0 -show_entries stream=duration -of default=nw=1:nk=1 $temp
            if ($LASTEXITCODE) { throw 'ffprobe failed to measure Intro video duration.' }
            $duration = [double]::Parse($videoSeconds, [cultureinfo]::InvariantCulture)
            $tail = [math]::Max(0, $duration - 0.15).ToString([cultureinfo]::InvariantCulture)
            & $ffmpeg.Source -y -v error -ss $tail -i $temp -map '0:v:0' -update 1 (Join-Path $movies 'IntroHold.png')
            if ($LASTEXITCODE) { throw 'FFmpeg failed extracting the intro hold frame.' }
        }
        if ([IO.File]::Exists($target)) { [IO.File]::Replace($temp,$target,($temp+'.bak')); [IO.File]::Delete($temp+'.bak') }
        else { [IO.File]::Move($temp,$target) }
        Write-Output $target
    } finally { [IO.File]::Delete($temp) }
}

if ($IntroSource -and $HiggsfieldIntroSource) { throw 'Choose one intro source.' }
if ($LoadingSource -or (!$IntroSource -and !$HiggsfieldIntroSource)) { Write-Movie 'Loading' $LoadingSource }
if ($IntroSource -or $HiggsfieldIntroSource -or !$LoadingSource) { Write-Movie 'Intro' $IntroSource }
