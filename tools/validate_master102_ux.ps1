param([switch]$Capture,[string]$Editor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe',[string]$HeaderEvidence='')
$ErrorActionPreference='Stop'
if($HeaderEvidence){
    # Measure the rendered title glyph and the two visible edges of the back
    # button. Fail closed if the expected UI colors or outlines are missing.
    Add-Type -AssemblyName System.Drawing
    function IsHeaderBorder($c){return $c.R -ge 125 -and $c.R -le 175 -and $c.G -ge 125 -and $c.G -le 175 -and $c.B -ge 82 -and $c.B -le 125 -and ($c.R-$c.B) -ge 26 -and ($c.G-$c.B) -ge 24}
    function GetHeaderGeometry([string]$path){
        $image=New-Object System.Drawing.Bitmap -ArgumentList $path
        try{
            $width=$image.Width;$height=$image.Height
            $limitY=[Math]::Min(190,[int]($height*.24))
            $edges=[Collections.Generic.List[object]]::new()
            for($x=[int]($width*.60);$x -lt [int]($width*.95);$x++){
                $start=-1
                for($y=15;$y -le $limitY;$y++){
                    $isBorder=($y -lt $limitY) -and (IsHeaderBorder $image.GetPixel($x,$y))
                    if($isBorder -and $start -lt 0){$start=$y}
                    if(-not $isBorder -and $start -ge 0){
                        if(($y-$start) -ge 25){$edges.Add([pscustomobject]@{X=$x;Top=$start;Bottom=$y-1;Length=$y-$start})}
                        $start=-1
                    }
                }
            }
            $best=$null
            for($i=0;$i -lt $edges.Count;$i++){
                for($j=$i+1;$j -lt $edges.Count;$j++){
                    $a=$edges[$i];$b=$edges[$j];$span=$b.X-$a.X
                    if($span -lt 40 -or $span -gt $width*.4 -or [Math]::Abs($a.Top-$b.Top) -gt 2 -or [Math]::Abs($a.Bottom-$b.Bottom) -gt 2){continue}
                    $score=[Math]::Min($a.Length,$b.Length)
                    if($null -eq $best -or $score -gt $best.Score){$best=[pscustomobject]@{Left=$a.X;Right=$b.X;Top=[Math]::Min($a.Top,$b.Top);Bottom=[Math]::Max($a.Bottom,$b.Bottom);Score=$score}}
                }
            }
            if($null -eq $best){throw "Cannot locate both back-button edges: $path"}
            $horizontal=New-Object 'System.Collections.Generic.List[int]'
            $span=$best.Right-$best.Left-19
            foreach($y in (([Math]::Max(0,$best.Top-20))..($best.Top-1))+(($best.Bottom+1)..([Math]::Min($height-1,$best.Bottom+20)))){
                $count=0
                for($x=$best.Left+10;$x -le $best.Right-10;$x++){if(IsHeaderBorder $image.GetPixel($x,$y)){$count++}}
                if($count -gt $span*.6){$horizontal.Add($y)}
            }
            $top=@($horizontal|Where-Object{$_ -lt $best.Top}|Sort-Object -Descending|Select-Object -First 1)
            $bottom=@($horizontal|Where-Object{$_ -gt $best.Bottom}|Sort-Object|Select-Object -First 1)
            if($top.Count -ne 1 -or $bottom.Count -ne 1){throw "Cannot locate back-button top/bottom: $path"}
            $xStart=if($width -lt $height){[int]($width*.03)}else{[int]($width*.19)}
            $glyphStart=-1;$glyphEnd=-1;$glyphTop=$height;$glyphBottom=0
            for($x=$xStart;$x -lt $best.Left-10;$x++){
                $ys=New-Object 'System.Collections.Generic.List[int]'
                for($y=$top[0];$y -le $bottom[0];$y++){
                    $c=$image.GetPixel($x,$y)
                    if($c.R -ge 239 -and $c.R -le 245 -and $c.G -ge 199 -and $c.G -le 205 -and $c.B -ge 77 -and $c.B -le 83){$ys.Add($y)}
                }
                if($ys.Count -ge 2){
                    if($glyphStart -lt 0){$glyphStart=$x};$glyphEnd=$x
                    foreach($y in $ys){$glyphTop=[Math]::Min($glyphTop,$y);$glyphBottom=[Math]::Max($glyphBottom,$y)}
                }elseif($glyphStart -ge 0){
                    if(($glyphEnd-$glyphStart+1) -ge 3 -and ($glyphBottom-$glyphTop+1) -ge 8){break}
                    $glyphStart=-1;$glyphEnd=-1;$glyphTop=$height;$glyphBottom=0
                }
            }
            if($glyphStart -lt 0 -or ($glyphBottom-$glyphTop+1) -lt 8){throw "Cannot locate title glyph: $path"}
            return [pscustomobject]@{TitleCap=$glyphBottom-$glyphTop+1;BackWidth=$best.Right-$best.Left+1;BackHeight=$bottom[0]-$top[0]+1}
        }finally{$image.Dispose()}
    }
    $failure=$false
    foreach($size in @('540x960','1280x720')){
        $account=GetHeaderGeometry (Join-Path $HeaderEvidence "Menu_${size}_Account.png")
        $menu=GetHeaderGeometry (Join-Path $HeaderEvidence "Menu_${size}_PlayModes.png")
        $cap=[Math]::Abs($account.TitleCap-$menu.TitleCap)
        $backW=[Math]::Abs($account.BackWidth-$menu.BackWidth);$backH=[Math]::Abs($account.BackHeight-$menu.BackHeight)
        Write-Output ("$size account cap=$($account.TitleCap), back=$($account.BackWidth)x$($account.BackHeight); menu cap=$($menu.TitleCap), back=$($menu.BackWidth)x$($menu.BackHeight); differences=$cap/${backW}/${backH}px")
        if($cap -gt 2 -or $backW -gt 2 -or $backH -gt 2){$failure=$true}
    }
    if($failure){throw 'Account/menu header geometry differs by more than two pixels.'}
    Write-Output 'Header geometry PASS'
    return
}
if(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue){throw 'Run Unreal workflows sequentially.'}
$projectRoot=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$runRoot=Join-Path $projectRoot ('Saved\Master10_2\'+$(if($Capture){'Rendered-'}else{'Regression-'})+[DateTime]::UtcNow.ToString('yyyyMMddTHHmmssZ')+'-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $runRoot|Out-Null
if($Capture){
    $screens=Join-Path $runRoot 'Screens';New-Item -ItemType Directory -Path $screens|Out-Null
    $argsText='"{0}\Dominonline.uproject" /Game/Maps/CafeGameplay_V2 -game -d3d11 -Windowed -ForceRes -ResX=1280 -ResY=720 -RenderOffscreen -NoShaderWorker -unattended -nosound -nop4 -nosplash -NoAutoSave -culture=az -DominoNetworkFixture -Master100Visual -Master102Visual -Master100Screens="{1}" -ExecCmds="Automation RunTests ^Dominonline.Master10.Visual.Runtime$" -TestExit="Automation Test Queue Empty" -ReportExportPath="{2}\Automation" -abslog="{2}\unreal.log"' -f $projectRoot,$screens,$runRoot
}else{
    $selection='^Dominonline.Master10_2.+^Dominonline.CafeV2.+^Dominonline.PremiumMenu2.+^Dominonline.MobileUsability.+^Dominonline.PremiumGameplay.FurnitureAndTransitions$+^Dominonline.PremiumGameplay.PlacementAlignment$+^Dominonline.PremiumGameplay.LightingScalability$+^Dominonline.AndroidHotfix.Unit.+^Dominonline.Branding.AssetAndLocalization$+^Dominonline.CharacterPresentation.IdentityAssets$+^Dominonline.Master9_6.Unit.PublicRoundPrivacy$+^Dominonline.Transport.ProtocolValidation$+^Dominonline.Master9.Unit.EndpointIsolation$+^Dominonline.Master95.Unit.AndroidStagingAccountConfiguration$'
    $argsText='"{0}\Dominonline.uproject" -game -NullRHI -unattended -nosound -nop4 -nosplash -NoAutoSave -DominoNetworkFixture -ExecCmds="Automation RunTests {1}" -TestExit="Automation Test Queue Empty" -ReportExportPath="{2}\Automation" -abslog="{2}\unreal.log"' -f $projectRoot,$selection,$runRoot
}
$p=Start-Process -FilePath $Editor -ArgumentList $argsText -WorkingDirectory $projectRoot -WindowStyle Hidden -PassThru
try{
    if(-not $p.WaitForExit(600000)){Stop-Process -InputObject $p -Force;throw 'Unreal validation timeout; evidence preserved.'}
    $p.Refresh()
    $result=Get-Content -LiteralPath (Join-Path $runRoot 'Automation\index.json') -Raw|ConvertFrom-Json
    if($p.ExitCode -ne 0 -or $result.failed -ne 0 -or ([int]$result.succeeded+[int]$result.succeededWithWarnings) -eq 0){throw ('Unreal validation failed: '+$runRoot)}
    $summary=[ordered]@{status='PASS';succeeded=[int]$result.succeeded;succeededWithWarnings=[int]$result.succeededWithWarnings;failed=[int]$result.failed;scope=if($Capture){'Win64 D3D11 local fixture, not Android/live multiplayer'}else{'NullRHI local UI and protocol regressions'};evidence=$runRoot}
    if($Capture){
        Add-Type -AssemblyName System.Drawing
        $images=@(Get-ChildItem -LiteralPath $screens -File -Filter '*.png')
        if($images.Count -ne 52){throw 'Expected exactly 52 screenshots.'}
        $manifest=@(foreach($file in $images){
            $bitmap=[Drawing.Image]::FromFile($file.FullName)
            try{
                if($file.Name -notmatch '_(\d+)x(\d+)_'){throw 'Screenshot size label missing'}
                if($bitmap.Width -ne [int]$Matches[1] -or $bitmap.Height -ne [int]$Matches[2]){throw 'Screenshot dimensions differ from requested viewport'}
                [ordered]@{file=$file.Name;width=$bitmap.Width;height=$bitmap.Height;bytes=$file.Length}
            }finally{$bitmap.Dispose()}
        })
        $manifest|ConvertTo-Json -Depth 4|Set-Content -LiteralPath (Join-Path $runRoot 'screenshot-manifest.json') -Encoding utf8
        $summary.screenshots=$images.Count
    }
    $summary|ConvertTo-Json -Depth 5|Set-Content -LiteralPath (Join-Path $runRoot 'summary.json') -Encoding utf8
    $summary|ConvertTo-Json -Depth 5
}finally{if(-not $p.HasExited){Stop-Process -InputObject $p -Force};$p.Dispose()}
