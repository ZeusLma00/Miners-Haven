from PIL import Image, ImageDraw, ImageFont
import random, math
FONT="/mnt/project-files/3D MinersHaven/tools/fonts/Nunito.ttf"
atlas=Image.open("/tmp/w/mock/atlas.ppm").convert("RGB")
ORE=[(60,40,25),(120,120,120),(35,35,40),(205,165,140),(215,120,50),(190,200,210),(95,100,135),(210,20,20),(235,195,40),(90,225,235),(30,80,200)]
NAMES=["Dirt","Stone","Coal","Iron","Copper","Tin","Lead","Ardite","Gold","Diamond","Cobalt"]
def ore(i,s=16):
    x,y=(i%16)*16,(i//16)*16; return atlas.crop((x,y,x+15,y+15)).resize((s,s),Image.NEAREST)
fc={}
def F(sc):
    px=max(7,round(sc*27))
    if px not in fc:
        f=ImageFont.truetype(FONT,px)
        try: f.set_variation_by_name("ExtraBold")
        except Exception: pass
        fc[px]=f
    return fc[px]
W=(255,255,255);G=(205,205,222);GO=(255,200,70);GR=(130,238,130);PU=(225,175,255)
def T(d,x,y,sc,col,s,al="l"):
    f=F(sc); w=d.textlength(s,font=f)
    if al=="c": x-=w/2
    elif al=="r": x-=w
    d.text((x,y),s,font=f,fill=col,stroke_width=1,stroke_fill=(15,10,8))
def R(d,x,y,w,h,c): d.rectangle((x,y,x+w-1,y+h-1),fill=c)
def panel(d,x,y,w,h,title=None):
    R(d,x,y,w,h,(34,26,22));R(d,x,y,w,2,(200,150,60));R(d,x,y+h-2,w,2,(14,10,8))
    if title: T(d,x+5,y+3,0.34,GO,title)
def bar(d,x,y,w,h,f,c): R(d,x,y,w,h,(18,16,26)); R(d,x,y,max(1,int(w*f)),h,c)
def header(d,l,r,rc=GO,rsc=0.42):
    R(d,0,0,272,20,(60,40,24));R(d,0,20,272,2,(200,150,60));T(d,5,3,0.42,W,l);T(d,267,3 if rsc>0.4 else 5,rsc,rc,r,"r")
def rail(d,tab):
    R(d,272,0,48,240,(22,16,14));R(d,272,0,2,240,(200,150,60))
    for i,n in enumerate(["Home","Bag","Floor","Quests","Pets"]):
        y=i*48;on=i==tab
        R(d,275,y+2,43,44,(92,66,34) if on else (44,34,28))
        if on: R(d,275,y+2,3,44,(255,200,70))
        T(d,296.5,y+17,0.36,(255,230,150) if on else (GO if i==3 else G),n,"c")
    R(d,272+48-9,3*48+5,4,4,(255,200,70))
def base():
    im=Image.new("RGB",(320,240),(16,14,24)); return im,ImageDraw.Draw(im)
random.seed(7)
GRID=[[0 if (r<3 or (r<6 and 4<=c<=9) or random.random()<0.07) else random.choice([1,1,1,2,2,3,4,5,8]) for c in range(14)] for r in range(15)]
GRID[10][11]=-1  # chest
INV=[(8,9),(4,40),(3,96),(5,22),(2,148),(9,3),(6,17),(10,6),(7,2),(1,30)]
VAL={1:1,2:4,3:7,4:11,5:20,6:30,7:65,8:120,9:150,10:95}
def worth(t,n): return n*VAL[t]*6
def money(v): return f"{v/1000:.1f}K" if v>=10000 else f"{v:,}"
INV.sort(key=lambda a:-worth(*a))
def home():
    im,d=base(); header(d,"Haven World","Floor 23  -  121 m deep")
    panel(d,2,24,132,104); T(d,7,27,0.34,GO,"BACKPACK 58/72"); bar(d,7,40,122,5,58/72,(120,200,255))
    for i,(t,n) in enumerate(INV[:9]):
        x=7+(i%3)*42;y=49+(i//3)*22; im.paste(ore(t),(x,y)); T(d,x+18,y+2,0.36,W,str(n))
    T(d,7,114,0.34,GR,"Worth $18.4K")
    panel(d,138,24,132,104,"THIS FLOOR"); mx,my,cs=143,37,6
    for r in range(15):
        for c in range(14):
            t=GRID[r][c]
            if t==0: R(d,mx+c*cs,my+r*cs,cs,cs,(40,32,30))
            else: R(d,mx+c*cs,my+r*cs,cs-1,cs-1,(255,200,70) if t==-1 else ORE[t])
    for r in (3,6,9,12): R(d,mx,my+r*cs-1,84,1,(0,0,0))
    d.rectangle((mx+6*cs-1,my+5*cs-1,mx+7*cs,my+6*cs),outline=(255,215,80))
    sx=mx+84+4; T(d,sx,38,0.5,W,"96"); T(d,sx,54,0.3,G,"blocks"); T(d,sx,63,0.3,G,"left"); T(d,sx,80,0.32,GO,"Chest!"); T(d,sx,100,0.3,PU,"Reb. 2")
    h=106
    panel(d,2,132,86,h,"PET"); T(d,7,145,0.3,W,"Baby Dragon")
    R(d,9,157,16,12,(230,90,60)); R(d,12,155,6,4,(150,90,200)); T(d,34,158,0.32,G,"Lv 7"); bar(d,7,172,76,4,0.6,(255,170,80)); T(d,7,180,0.3,G,"mining row 5")
    panel(d,92,132,88,h,"BOOSTS")
    T(d,97,146,0.3,GO,"Money x2"); T(d,176,146,0.3,W,"3:12","r"); T(d,97,158,0.3,GO,"Luck x3"); T(d,176,158,0.3,W,"0:48","r")
    T(d,97,170,0.3,(255,220,90),"Gold Rush"); T(d,97,220,0.3,GO,"Combo x1.2"); bar(d,152,223,24,5,0.55,(255,215,80))
    panel(d,184,132,86,h,"QUEST"); T(d,189,146,0.28,W,"Mine 200 Gold"); bar(d,189,171,76,4,0.6,(120,220,110)); T(d,189,179,0.3,G,"120 / 200")
    rail(d,0); return im
def bag():
    im,d=base(); header(d,"Backpack 58/72","$18.4K",GR)
    for i,(t,n) in enumerate(INV):
        x=int(3+(i%5)*53.6);y=25+(i//5)*52
        R(d,x,y,51,49,(34,26,22));R(d,x,y,51,2,(200,150,60)); im.paste(ore(t),(x+17,y+4))
        T(d,x+25,y+21,0.28,W,NAMES[t],"c"); T(d,x+25,y+29,0.32,GO,f"x{n}","c"); T(d,x+25,y+39,0.26,GR,"$"+money(worth(t,n)),"c")
    T(d,136,224,0.32,GR,"Mine cart ON: sells when you're full (Select)","c")
    rail(d,1); return im
def floor():
    im,d=base()
    R(d,0,0,48,240,(52,44,38))
    for y in range(0,240,8):
        for x in range(0,48,8):
            if (x//8+y//8)%3==0: R(d,x,y,8,8,(60,50,42))
    for r in range(15):
        for c in range(14):
            t=GRID[r][c]; x=48+c*16;y=r*16
            if t==0: R(d,x,y,16,16,(46,36,30)); R(d,x,y,16,1,(38,30,26))
            elif t==-1: R(d,x,y,15,15,(70,45,22)); R(d,x+1,y+6,13,8,(150,95,45)); R(d,x+1,y+6,13,1,(255,205,60)); R(d,x+6,y+5,3,4,(255,225,110))
            else:
                im.paste(ore(t),(x,y))
                reach = r<9 and (GRID[r-1][c]==0 if r>0 else True) or r in (3,4,5)
                if not reach: d.rectangle((x,y,x+15,y+15),fill=None)
    ov=Image.new("RGBA",(320,240),(0,0,0,0)); od=ImageDraw.Draw(ov)
    for r in range(15):
        for c in range(14):
            t=GRID[r][c]
            exposed = t!=0 and any(0<=r+a<15 and 0<=c+b<14 and GRID[r+a][c+b]==0 for a,b in ((1,0),(-1,0),(0,1),(0,-1)))
            if t!=0 and not exposed: od.rectangle((48+c*16,r*16,48+c*16+15,r*16+15),fill=(0,0,0,100))
    im=Image.alpha_composite(im.convert("RGBA"),ov).convert("RGB"); d=ImageDraw.Draw(im)
    for r in (3,6,9,12): R(d,48,r*16-1,224,2,(0,0,0))
    d.rectangle((48+6*16-1,5*16-1,48+7*16,6*16),outline=(255,215,80))
    R(d,2,3,44,34,(0,0,0)); T(d,24,5,0.34,G,"BLOCKS","c"); T(d,24,17,0.5,W,"96","c")
    R(d,4,44,40,186,(10,8,8)); T(d,24,46,0.32,(200,200,220),"COMBO","c"); R(d,16,61,16,142,(70,70,90)); R(d,17,62,14,140,(18,18,28)); R(d,17,140,14,62,(110,220,120)); T(d,24,206,0.5,(110,220,120),"x1.1","c")
    rail(d,2); return im
def quests():
    im,d=base(); header(d,"Today's quests","new in 5h 12m",G,0.32)
    Q=[("Mine 200 Gold",0.6,"120 / 200","Reward: $25,000",GR,(170,120,60)),("Break 1,500 blocks",1.0,"1,500 / 1,500","Done! Claim it at the Quest Board",GO,(255,200,70)),("Clear 5 floors",1.0,"5 / 5","Claimed",G,(90,90,90))]
    ch=(238-26)/3
    for i,(t,f,p,rw,rc,sc) in enumerate(Q):
        y=int(25+i*ch); panel(d,3,y,266,int(ch-4)); R(d,3,y+2,3,int(ch-8),sc)
        T(d,11,y+4,0.36,G if i==2 else W,t); bar(d,11,y+20,160,6,f,(120,220,110)); T(d,176,y+16,0.32,G,p); T(d,11,y+30,0.32,rc,rw)
    rail(d,3); return im
def pets():
    im,d=base(); header(d,"Pets","3 of 5 adopted",G,0.32)
    P=[("Mole",4,0.3,True,"Treasure Nose at Lv 5",G,(140,100,80)),("Bat",6,0.8,False,"Echo Screech",GR,(90,70,120)),("Baby Dragon",7,0.6,True,"Fire Breath",GR,(230,90,60))]
    y=25
    for n,lv,f,out,ab,ac,col in P:
        panel(d,3,y,266,36)
        if out: R(d,3,y+2,3,32,(255,200,70))
        R(d,12,y+11,16,13,col); R(d,24,y+13,3,3,(20,20,20))
        T(d,38,y+3,0.38,(255,230,150) if out else W,n); T(d,262,y+4,0.32,GO if out else G,f"Lv {lv}  OUT" if out else f"Lv {lv}","r")
        bar(d,38,y+18,90,4,f,(255,170,80)); T(d,134,y+15,0.28,ac,ab); y+=39
    rail(d,4); return im
pages=[("Home (dashboard)",home()),("Bag",bag()),("Floor (tap to mine)",floor()),("Quests",quests()),("Pets",pets())]
S=2; cols=3; pw,ph=320*S,240*S; gap=24
sheet=Image.new("RGB",(cols*pw+(cols+1)*gap,2*(ph+56)+gap),(10,10,14)); sd=ImageDraw.Draw(sheet)
for i,(n,im) in enumerate(pages):
    x=gap+(i%cols)*(pw+gap); y=gap+(i//cols)*(ph+56)
    sd.text((x,y),n,font=ImageFont.truetype(FONT,26),fill=(255,215,110)); sheet.paste(im.resize((pw,ph),Image.NEAREST),(x,y+38))
sx=gap+2*(pw+gap); sy=gap+(ph+56)+38
for k,l in enumerate(["Tabs: tap them on the right edge.","Gold dot = needs you (quest ready,","backpack full).","Next Floor button shows on every page.","Co-op: tabs shrink to leave the co-op","strip at the bottom free."]):
    sd.text((sx,sy+k*36),l,font=ImageFont.truetype(FONT,24),fill=(205,205,222))
sheet.save("/tmp/w/mock/bottom_pages.png"); print(sheet.size)
