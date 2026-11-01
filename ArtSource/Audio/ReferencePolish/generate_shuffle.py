"""Original deterministic scraping/clack synthesis; no recordings, network or third-party audio."""
import random,math,struct,wave,json
from pathlib import Path
out=Path(__file__).resolve().parent;rate=24000;rows=[]
for name,duration in [('SW_V2_ShuffleScrape',1.6),('SW_V2_ShuffleSettle',.23)]:
    rng=random.Random(514);samples=[];smooth=0.0
    for i in range(round(rate*duration)):
        t=i/rate;smooth=.78*smooth+.22*rng.uniform(-1,1)
        fade=min(1,t/.025,(duration-t)/.06)
        if 'Scrape' in name:
            sweep=.45+.55*math.sin(t*math.pi*3)**2
            value=smooth*.18*sweep+math.sin(t*math.tau*730)*.007
        else:value=(smooth*.21+math.sin(t*math.tau*1340)*.05)*math.exp(-t*21)
        samples.append(round(max(-.7,min(.7,value*fade))*32767))
    with wave.open(str(out/(name+'.wav')),'wb') as f:f.setparams((1,2,rate,len(samples),'NONE','not compressed'));f.writeframes(struct.pack('<'+'h'*len(samples),*samples))
    rows.append({'name':name,'duration':duration,'channels':1,'sample_rate':rate,'peak_pcm':max(abs(x) for x in samples)})
(out/'shuffle_audio_manifest.json').write_text(json.dumps({'original_procedural_source':True,'sounds':rows},indent=2))
print(json.dumps(rows))
