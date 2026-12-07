from PIL import Image, ImageDraw, ImageFont
import random, math
FONT = "/mnt/project-files/3D MinersHaven/tools/fonts/Nunito.ttf"
atlas = Image.open("/tmp/w/mock/atlas.ppm").convert("RGB")
def ore(i, size):
    x, y = (i % 16) * 16, (i // 16) * 16
    return atlas.crop((x, y, x + 15, y + 15)).resize((size, size), Image.NEAREST)
def F(px):
    f = ImageFont.truetype(FONT, px); 
    try: f.set_variation_by_name("ExtraBold")
    except Exception: pass
    return f
GOLD=(255,200,70); WHITE=(255,255,255); GREY=(190,190,210); GREEN=(130,238,130); PURPLE=(225,175,255); RED=(255,125,120)
def txt(d, xy, s, px, col, anchor="la"):
    d.text(xy, s, font=F(px), fill=col, anchor=anchor, stroke_width=1, stroke_fill=(20,12,8))
def panel(d, box, title=None):
    x0,y0,x1,y1 = box
    d.rectangle(box, fill=(34,26,22)); d.rectangle((x0,y0,x1,y0+1), fill=(200,150,60))
    d.rectangle((x0,y1-1,x1,y1), fill=(14,10,8))
    if title: txt(d,(x0+5,y0+3),title,10,GOLD)
def header(d, left, right):
    d.rectangle((0,0,319,21), fill=(60,40,24)); d.rectangle((0,22,319,23), fill=(200,150,60))
    txt(d,(6,3),left,13,WHITE); txt(d,(314,3),right,13,GOLD,"ra")
def bar(d, box, frac, col):
    x0,y0,x1,y1=box; d.rectangle(box, fill=(18,16,26)); d.rectangle((x0,y0,x0+int((x1-x0)*frac),y1), fill=col)
def bg():
    im = Image.new("RGB",(320,240),(16,14,24)); return im, ImageDraw.Draw(im)
random.seed(4)
INV = [(2,148,"Coal"),(3,96,"Iron"),(4,40,"Copper"),(5,22,"Tin"),(8,9,"Gold"),(9,3,"Diamond"),(6,17,"Lead"),(10,6,"Cobalt"),(7,2,"Ardite")]

def floor_map(im, d, ox, oy, cell):
    for r in range(15):
        for c in range(14):
            dug = (r < 6 and 3 <= c <= 10) or (r<3) or random.random()<0.08
            if dug: d.rectangle((ox+c*cell,oy+r*cell,ox+c*cell+cell-1,oy+r*cell+cell-1), fill=(40,32,30))
            else:
                t = random.choice([1,1,1,2,2,3,4,5,8])
                im.paste(ore(t,cell), (ox+c*cell, oy+r*cell))
    for r in (3,6,9,12): d.rectangle((ox,oy+r*cell-1,ox+14*cell-1,oy+r*cell), fill=(0,0,0))
    d.rectangle((ox+7*cell-1,oy+6*cell-1,ox+8*cell,oy+7*cell), outline=GOLD)            # aim
    im.paste(ore(26 if 26<41 else 8,cell),(ox+11*cell,oy+9*cell))

# ---- A: dashboard ----
def mockA():
    im,d = bg(); header(d,"Haven World","Floor 23/100  -  121 m deep")
    panel(d,(4,28,158,150),"BACKPACK  58/72")
    bar(d,(10,44,152,50),58/72,(120,200,255))
    for i,(t,n,name) in enumerate(INV):
        x=10+(i%3)*48; y=56+(i//3)*30
        im.paste(ore(t,18),(x,y)); txt(d,(x+21,y+2),str(n),11,WHITE)
    txt(d,(10,136),"Worth $18.4K",10,GREEN)
    panel(d,(162,28,316,150),"THIS FLOOR")
    floor_map(im,d,170,44,7)
    txt(d,(274,46),"96",14,WHITE); txt(d,(274,62),"blocks",9,GREY); txt(d,(274,72),"left",9,GREY)
    txt(d,(274,92),"Chest",9,GOLD); im.paste(ore(8,10),(276,104))
    panel(d,(4,154,104,236),"PET")
    txt(d,(10,170),"Baby Dragon",11,WHITE); txt(d,(10,186),"Lv 7",10,GREY); bar(d,(10,202,98,207),0.6,(255,170,80))
    txt(d,(10,214),"mining row 4",9,GREY)
    panel(d,(108,154,212,236),"POTIONS")
    txt(d,(114,170),"Damage x2",10,GOLD); txt(d,(206,170),"3:12",10,WHITE,"ra")
    txt(d,(114,186),"Luck x3",10,GOLD); txt(d,(206,186),"0:48",10,WHITE,"ra")
    txt(d,(114,208),"Combo",9,GREY); bar(d,(150,211,206,216),0.7,(255,215,80))
    panel(d,(216,154,316,236),"QUEST")
    txt(d,(222,170),"Mine 200 Gold",10,WHITE); bar(d,(222,188,310,194),0.6,GREEN); txt(d,(222,198),"120 / 200",10,GREY)
    txt(d,(222,216),"+$25K reward",9,GOLD)
    return im

# ---- B: tabbed pages ----
def mockB():
    im,d = bg(); header(d,"Backpack  58/72","Worth $18.4K")
    for i,(t,n,name) in enumerate(INV + [(11,1,"Ruby")]):
        x=8+(i%5)*62; y=30+(i//5)*78
        d.rectangle((x,y,x+56,y+72), fill=(34,26,22)); d.rectangle((x,y,x+56,y+1), fill=(200,150,60))
        im.paste(ore(t,30),(x+13,y+6)); txt(d,(x+28,y+40),name,9,WHITE,"ma"); txt(d,(x+28,y+54),"x%d"%n,11,GOLD,"ma")
    txt(d,(160,190),"Tap an ore to see its price and where it is found",9,GREY,"ma")
    tabs=["Bag","Floor","Quests","Pets","Stats"]
    for i,tb in enumerate(tabs):
        x=i*64; on=i==0
        d.rectangle((x+1,208,x+62,238), fill=(92,66,34) if on else (40,32,28))
        if on: d.rectangle((x+1,208,x+62,209), fill=GOLD)
        txt(d,(x+32,216),tb,12,(255,230,150) if on else GREY,"ma")
    return im

# ---- C: world map / radar ----
def mockC():
    im,d = bg(); header(d,"Map","Floor 23  -  121 m deep")
    d.rectangle((4,28,204,236), fill=(26,40,28))
    # town (top), cliff, tunnel down
    d.rectangle((4,28,204,100), fill=(56,96,52))
    for (x,y,c,name) in [(20,40,(200,140,90),"Market"),(20,58,(110,140,200),"Shop"),(20,76,(160,110,200),"Alch."),(118,40,(220,90,90),"Worlds"),(118,58,(190,120,255),"Rebirth"),(84,36,(230,220,180),"Hall")]:
        d.rectangle((x,y,x+12,y+10), fill=c); txt(d,(x+16,y-1),name,9,WHITE)
    d.rectangle((176,30,204,100), fill=(60,110,170)); txt(d,(178,88),"River",8,WHITE)
    d.rectangle((4,100,204,104), fill=(90,80,70))
    d.rectangle((98,104,110,226), fill=(52,40,34))
    for k in range(12):
        y=110+k*10; d.rectangle((94,y,114,y), fill=(110,90,60)); 
        if k%3==0: txt(d,(118,y-6),"F%d"%(12+k),8,GREY)
    d.rectangle((90,222,118,232), fill=(120,110,100)); txt(d,(124,222),"Dig face (F23)",9,GOLD)
    d.ellipse((100,170,108,178), fill=GOLD); txt(d,(60,168),"You",9,GOLD)
    d.ellipse((100,206,108,214), fill=(120,220,255)); txt(d,(46,204),"Partner",9,(120,220,255))
    panel(d,(208,28,316,236),"TRIP")
    txt(d,(214,46),"To dig face",9,GREY); txt(d,(214,58),"52 m",14,WHITE)
    txt(d,(214,82),"To Marketplace",9,GREY); txt(d,(214,94),"69 m",14,WHITE)
    txt(d,(214,120),"Backpack",9,GREY); bar(d,(214,134,310,140),58/72,(120,200,255)); txt(d,(214,144),"58/72",10,WHITE)
    txt(d,(214,168),"Cart ride",9,GREY); txt(d,(214,180),"X on the rails",10,GOLD)
    txt(d,(214,204),"Blocks left",9,GREY); txt(d,(214,214),"96",14,WHITE)
    return im

shots=[("A: Dashboard (everything at a glance)",mockA()),("B: Tabbed pages (one big page at a time)",mockB()),("C: Map + trip info (where you are)",mockC())]
W=3*640+4*24; H=480+80
sheet=Image.new("RGB",(W,H),(10,10,14)); d=ImageDraw.Draw(sheet)
for i,(cap,im) in enumerate(shots):
    x=24+i*(640+24)
    sheet.paste(im.resize((640,480),Image.NEAREST),(x,56))
    d.text((x,16),cap,font=F(24),fill=(255,215,110))
    im.resize((640,480),Image.NEAREST).save("/tmp/w/mock/bottom_%s.png"%"ABC"[i])
sheet.save("/tmp/w/mock/bottom_screen_mockups.png")
print("ok")
