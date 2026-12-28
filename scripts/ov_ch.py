import sys,glob,json
from PIL import Image,ImageDraw
sk,outp=sys.argv[1],sys.argv[2]; tiles=[]
for n in sys.argv[3:]:
    jp=sorted(glob.glob(f"{sk}/ed-audio-{n}-*.json"))[0]; d=json.load(open(jp)); im=Image.open(jp[:-5]+".png").convert("RGBA"); bg=Image.new("RGBA",im.size,(70,70,70,255)); bg.alpha_composite(im)
    for c in d.get("choices",[]):
        x0,y0=int(c["x"]-30),int(c["y"]-20); x1,y1=int(c["x"]+c["w"]+30),int(c["y"]+c["h"]+20); cr=bg.convert("RGB").crop((x0,y0,x1,y1)).resize(((x1-x0)*2,(y1-y0)*2)); g=ImageDraw.Draw(cr)
        X=lambda v:(v-x0)*2; Y=lambda v:(v-y0)*2
        g.rectangle((X(c["x"]),Y(c["y"]),X(c["x"]+c["w"]),Y(c["y"]+c["h"])),outline=(0,255,0)); p=c["pill"]; g.rectangle((X(p[0]),Y(p[1]),X(p[0]+p[2]),Y(p[1]+p[3])),outline=(255,0,0))
        for s in c["segs"]: g.line((X(s),Y(c["y"]),X(s),Y(c["y"]+c["h"])),fill=(0,160,255))
        t=Image.new("RGB",(cr.width,cr.height+14)); ImageDraw.Draw(t).text((4,0),n+" "+c["name"],fill=(255,255,255)); t.paste(cr,(0,14)); tiles.append(t)
W=max(t.width for t in tiles); H=sum(t.height for t in tiles); sh=Image.new("RGB",(W,H)); y=0
for t in tiles: sh.paste(t,(0,y)); y+=t.height
sh.save(outp)
