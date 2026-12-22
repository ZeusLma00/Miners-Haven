# Miner's Haven - the menu icons, 14 x 14 pixels each (make_ui.py adds the dark edge).
# One letter = one color; "." = nothing. ui.c draws them 1:1 or doubled.
COL = {
    "w": (248, 246, 240), "l": (206, 208, 220), "g": (146, 148, 166), "d": (88, 88, 108), "k": (40, 34, 46),
    "y": (255, 218, 96), "Y": (255, 244, 180), "o": (208, 142, 46), "b": (150, 100, 58), "n": (96, 60, 36),
    "r": (228, 72, 64), "R": (150, 34, 40), "p": (255, 154, 142), "c": (134, 222, 255), "u": (70, 136, 226),
    "U": (38, 76, 156), "e": (120, 220, 108), "E": (50, 138, 66), "v": (190, 134, 255), "V": (108, 62, 184),
    "s": (242, 202, 162), "t": (226, 190, 134), "a": (255, 152, 62), "m": (120, 246, 200),
}
ICONS = {}


def icon(name, art):
    rows = [r.strip() for r in art.strip().splitlines()]
    assert len(rows) <= 14, name
    assert all(len(r) <= 14 for r in rows), (name, [len(r) for r in rows])
    w = max(len(r) for r in rows)
    lead = (14 - w) // 2
    rows = ["." * lead + r + "." * (14 - lead - len(r)) for r in rows]
    top = (14 - len(rows)) // 2
    ICONS[name] = ["." * 14] * top + rows + ["." * 14] * (14 - top - len(rows))


icon("PICK", """
...lwwwwl.....
.lllllllwwl...
gg.....bblwl..
g.....bbn.lwl.
.....bbn...lw.
....bbn....llw
...bbn......lw
..bbn.......gl
.bbn.........g
bbn..........g
bn............
""")
icon("PLAY", """
yy........
yYyy......
yYYyyy....
yYYYYyyy..
yYYYYYYyyy
yyyyyyyyyy
yyyyyyyyoo
yyyyyyoo..
yyyyoo....
yyoo......
oo........
""")
icon("COOP", """
..yyy....rrr..
.yyyyy..rrrrr.
.yYyyy..rprrr.
.sssss..sssss.
.sksks..sksks.
.sssss..sssss.
..sss....sss..
.uuuuu..eeeee.
uucuuuueeweeee
uUuuuUeEeeeEEe
sUuuuUsEeeeEss
.UU.UU..EE.EE.
.nn.nn..nn.nn.
.nn.nn..nn.nn.
""")
icon("GEAR", """
.....ll.......
.....llg......
.ll.llllg.ll..
.lllwwlllllg..
..lwllllllgg..
..lwlgkkglg...
lllllk..kllggg
llllgk..kllggg
..lllgkkglg...
..llllllllgg..
.lllllllggggg.
.lg.llgg..gg..
.....lgg......
.....gg.......
""")
icon("DOOR", """
.nnnnnnnn.....
.nbbbbbbn.....
.nbtttbbn.....
.nbtbbbbn..r..
.nbtbbbbn..rr.
.nbtbbbbnrrrrr
.nbbbbybnrrrrr
.nbbbbobn..rr.
.nbtttbbn..r..
.nbtbbbbn.....
.nbtbbbbn.....
.nbbbbbbn.....
nnnnnnnnnn....
""")
icon("HOUSE", """
......rr......
.....rrRR.....
....rrrRRR....
...rrrrRRRR...
..rrrrrRRRRR..
.rrrrrrRRRRRR.
..tttttttttt..
..tYYtttnntt..
..tYYttnbbnt..
..ttttttbbnt..
..tttttnbynt..
..tttttnbbnt..
..tttttnbbnt..
""")
icon("CAMERA", """
....lllll.....
...ldddddl....
lllllllllllll.
lwwllllllllrl.
lllkkkkkklldd.
llkccuuukkldd.
llkcwuuuUklgg.
llkcuuuUUklgg.
llkuuuUUUklgg.
lllkkUUkkllgg.
ggggggggggggg.
ddddddddddddd.
""")
icon("EYE", """
....wwwwww....
..wwwcuuwwww..
.wwwcuuuuwwww.
wwwuukkuUUwwww
wwwuukwuUUwwww
.wwwuuuUUwwww.
..wwwUUUwwww..
....llllll....
""")
icon("PAD", """
....llllll....
....lwllld....
....lllkld....
lllllllkllllll
lwllllllllllld
llkkllllllkkld
llkkllllllkkld
llllllllllllld
ddddllkllldddd
....llkldd....
....llllld....
....dddddd....
""")
icon("SIGN", """
nttttttttttn
ntYttttttttn
ntnnntnnnttn
nttttttttttn
ntnntnnnnttn
nbbbbbbbbbbn
.....bn.....
.....bn.....
.....bn.....
.....bn.....
....ebne....
..EeebneeE..
""")
icon("POPS", """
.......y......
.......yy.....
..e....yyy....
..e.....yyo...
eeeee...yo....
..e...........
..e.ggggggg...
...glllllldd..
...glyylcldd..
...gloylUldd..
...glllllldd..
...glrllyodd..
...gddddddd...
""")
icon("AIM", """
.....ll.....
.....ll.....
.....ll.....
............
......... ..
lll.rr..lll.
lll.rr..lll.
............
............
.....ll.....
.....ll.....
.....ll.....
""".replace(" ", "."))
icon("SHAKE", """
a..........a
.a.gggggg.a.
a.gllllldd.a
.aglwlllkd..
a.gllllkkd.a
.aglllkkld..
a.gllkklld.a
.aglllkkld..
a.glllllkd.a
.aglllllld..
a.gdddddd..a
""")
icon("TURN", """
.....cccc.....
...cccccccc...
..ccuu..uuccc.
.ccu......uccc
.cu...ll...cc.
.cu..lwwl..c..
.....lwwl.....
.....lwwl.....
..c..lwwl..uc.
.cc...ll...uc.
cccu......ucc.
.cccuu..uucc..
...cccccccc...
.....cccc.....
""")
icon("FLIP", """
....e.......
...eee......
..eeeee.....
.eeeeeee....
...eee......
...eee..aaa.
...eee..aaa.
...eee..aaa.
........aaa.
......aaaaaaa
.......aaaaa.
........aaa..
.........a...
""")
icon("CUBE", """
......cc......
....ccwwcc....
..ccwwwwwwcc..
.cwwwwwwwwwwc.
.ucwwwwwwwwcU.
.uuuccwwccUUU.
.uuuuuccUUUUU.
.uuuuuuUUUUUU.
.uuuuuuUUUUUU.
.uuuuuuUUUUUU.
..uuuuuUUUUU..
....uuuUUU....
......uU......
""")
icon("NOTE", """
....yyyyyyyy
....yYyyyyoo
....yyyyyyoo
....yo....yo
....yo....yo
....yo....yo
....yo....yo
.yyyyo.yyyyo
yYyyyoyYyyyo
yyyyooyyyyoo
.oooo..oooo.
""")
icon("SOUND", """
.....ll...c...
....lll....c..
...llll..c..c.
lllllld...c.c.
lwllldd...c..c
lwllldd.c.c..c
llllldd.c.c..c
llllldd...c..c
lddlldd...c.c.
...lldd..c..c.
....ldd....c..
.....dd...c...
""")
icon("SCREEN", """
nbbbbbbbbbbbbn
bccccccccyyccb
bcccwwcccyyccb
bccwwwwccccccb
bcccccceeccccb
bccceeeeeecccb
bceeeeeeeeeecb
beeeEEEEEEeeeb
bEEEEEEEEEEEEb
nbbbbbbbbbbbbn
.....nbbn.....
....nbbbbn....
""")
icon("METER", """
....eeyyaa....
..eeeeyyaaaa..
.eee......aar.
.ee........rr.
ee.......w..rr
ee......w...rr
ee.....w....rr
......lw......
......ll......
.gggggggggggg.
.dddddddddddd.
""")
icon("RESET", """
.....yyyy..y
...yyyyyyyyy
..yyoo..oyyy
.yyo....yyyy
.yo....yyyyy
yyo.........
yyo.........
yyo........y
.yyo.......y
.yyoo....yyo
..yyyyyyyyo.
...oyyyyoo..
.....ooo....
""")
icon("HOST", """
.c....yy....c.
c..c..yy..c..c
c.c..yyyy..c.c
c.c..yYyo..c.c
c..c.yyyo.c..c
.c...nbbn...c.
.....bnnb.....
....nb..bn....
....bnnnnb....
...nb....bn...
...bnnnnnnb...
..nb......bn..
..bn......nb..
""")
icon("JOIN", """
.......lllllll
.......ldddddl
...e...ldkkkdl
...ee..ldkkkdl
eeeeee.ldkkkdl
eweeeeeldkkydl
eeeeeeEldkkydl
EEEEEE.ldkkkdl
...EE..ldkkkdl
...E...ldkkkdl
.......ldkkkdl
.......lllllll
""")
icon("REFRESH", """
....eeeee..e
..eeeeeeeeee
.eeE....Eeee
.eE....eeeee
eeE.........
............
.........Eee
eeeee....Ee.
eeeE....Eee.
eeeeeeeeeeE.
eE.eeeeeEE..
""")
icon("CHECK", """
..........ee
.........eee
........eeeE
.......eeeE.
ee....eeeE..
eee..eeeE...
.eeeeeeE....
..eeeeE.....
...eeE......
....E.......
""")
icon("CROSS", """
rr......rr
rrr....rrr
.rrr..rrrR
..rrrrrrR.
...rrrrR..
...rrrrR..
..rrrrrrR.
.rrrRRrrrR
rrrR..RrrR
rrR....RrR
.R......R.
""")
icon("LOCK", """
...llll...
..llwwll..
.ll....ld.
.ll....ld.
yyyyyyyyyy
yYyyyyyyyo
yyyykkyyyo
yyyykkyyyo
yyyyykyyyo
yyyyykyyyo
yyyyyyyyyo
oooooooooo
""")
icon("TRASH", """
.....rr.....
rrrrrrrrrrrr
rpprrrrrrrrR
............
.llllllllll.
.lwldlldldl.
.lwldlldldl.
.lwldlldldl.
.lwldlldldl.
.lwldlldldl.
.lwldlldldl.
..lllllldd..
""")
icon("COPY", """
.ttttttt....
tYYYYYYYt...
tYnnnnnYt...
tYYYYYYYYYYt
tYnnttttttttt
tYYtwwwwwwwwt
tYntwnnnnnnwt
tYYtwwwwwwwwt
tYYtwnnnnnnwt
.tttwwwwwwwwt
...twnnnnwwwt
...twwwwwwwwt
...tttttttttt
""")
icon("PLUS", """
....ee....
...eeee...
...eeeE...
.eeeeeeee.
eewweeeeeE
eeeeeeeeeE
.EEeeeEEE.
...eeeE...
...eeeE...
....EE....
""")
icon("CLOCK", """
....llll....
..llwwwwll..
.lwwwwwwwwl.
.lwwwkwwwwd.
lwwwwkwwwwwd
lwwwwkwwwwwd
lwwwwkkkkwwd
lwwwwwwwwwwd
.lwwwwwwwwd.
.lwwwwwwwwd.
..ddwwwwdd..
....dddd....
""")
icon("COIN", """
....yyyy....
..yyYYYYyy..
.yYYyyyyyyo.
.yYyyooyyyo.
yYyyoYYoyyyo
yYyyoYyyyyyo
yYyyyooYyyyo
yYyyoyyYoyyo
.yyyyoooyyo.
.yyyyyyyyyo.
..ooyyyyoo..
....oooo....
""")
icon("STAIRS", """
ggg.........
lllg........
llldggg.....
lllllllg....
llllllldggg.
lllllllllllg
gggggggllll.
......ggggg.
......r.....
......r.....
....rrrrr...
.....rrr....
......r.....
""")
icon("SIGNAL", """
..........ee
..........eE
..........eE
......ee..eE
......eE..eE
......eE..eE
..ee..eE..eE
..eE..eE..eE
ee.E..eE..eE
""".replace("ee.E", "..eE"))
icon("PEOPLE", """
....yyyy....
...yyyyyy...
...yYyyyy...
...ssssss...
...skssks...
...ssssss...
....ssss....
..uuuuuuuu..
.uucuuuuuuU.
.uUuuuuuuUu.
.sUuuyyuuUs.
...UUUUUU...
...nn..nn...
...nn..nn...
""")
icon("HEART", """
..rr....rr..
.rrrr..rrrr.
rrpprrrrrrrR
rpprrrrrrrrR
rprrrrrrrrrR
rrrrrrrrrrrR
.rrrrrrrrrR.
..rrrrrrrR..
...rrrrrR...
....rrrR....
.....rR.....
""")
icon("CHAT", """
.wwwwwwwwww.
wwwwwwwwwwwl
wwkkwkkwkkwl
wwkkwkkwkkwl
wwwwwwwwwwwl
wwwwwwwwwwwl
.lwwwwwllll.
..wwwl......
..wwl.......
..wl........
""")
icon("SCALES", """
......yy......
......yy......
.oyyyyyyyyyyo.
..y...yo...y..
.y.y..yo..y.y.
.y.y..yo..y.y.
y...y.yo.y...y
yyyyy.yoyyyyyy
.yyo..yo..yyo.
......yo......
......yo......
....yyyyoo....
...yyyyyyoo...
""")
icon("POTION", """
....bbb....
....lcl....
....lcl....
....lcl....
...llcll...
..lwccccl..
.lwcvvvvvl.
.lwvvvvvVl.
lwvvpvvvvVl
lvvvvvvpVVl
lvvpvvvvVVl
.lvvvvVVVl.
..lllllll..
""")
icon("PAW", """
...tt..tt...
...tt..tt...
tt.tt..tt.tt
tt........tt
tt..tttt..tt
...tttttt...
..tttttttt..
..tttttttb..
..ttttttbb..
...tb..bb...
""")
icon("GLOBE", """
....cccc....
..ccceeucc..
.cceeeeuuuu.
.ceeeeuuueu.
ccceeuuueeeu
cuuueuuueeeu
cuuuuuuueeEU
cuueeuuuuEuU
.ueeeeuuuuU.
.uueeEuuuUU.
..UUuEuUUU..
....UUUU....
""")
icon("STAR", """
.....yy.....
.....yy.....
....yYyo....
....yYyo....
yyyyYYyyyyyo
.yYYYYyyyyo.
..yYYyyyyo..
...yyyyyo...
..yyyyyyoo..
..yyyooyyo..
.yyo....oyo.
.yo......oo.
""")
icon("CHART", """
........rr..
........rR..
........rR..
....yy..rR..
....yo..rR..
....yo..rR..
cc..yo..rR..
cu..yo..rR..
cu..yo..rR..
cu..yo..rR..
llllllllllll
gggggggggggg
""")
icon("TROPHY", """
..yyyyyyyy..
yyyYyyyyyoyy
y.yYyyyyyo.y
y.yYyyyyyo.y
.yyYyyyyyoy.
...yYyyyo...
....yyyo....
.....yo.....
.....yo.....
....yyyo....
...nnnnnn...
...nttttn...
...nnnnnn...
""")
icon("SHIRT", """
...uu..uu...
.uuuUssUuuu.
uucuuUUuuuuu
ucuuuuuuuuuU
uuUuuuuuuUuU
uU.uuuuuU.UU
...ucuuuU...
...ucuuuU...
...ucuuuU...
...uuuuuU...
...UUUUUU...
""")
icon("BAG", """
....nnnn....
...n....n...
..bbbbbbbb..
.bttbbbbbbn.
.btbbbbbbbn.
.bbbbbbbbbn.
nnnnnyynnnnn
.bbbbyobbbn.
.btbbbbbbbn.
.btbbbbbbbn.
.bbbbbbbbnn.
..nnnnnnnn..
""")
icon("FISH", """
......cc......
....cccccc..c.
..ccwwwcccccuc
.cckwwccccccu.
.ccccccccuuu..
cccccccccuuuu.
.ppccccccu.uu.
..uuuuuuu...u.
....uuuu......
......u.......
""")
icon("BELL", """
.....yy.....
....yyyy....
...yYyyyo...
..yYyyyyyo..
..yYyyyyyo..
..yYyyyyyo..
..yYyyyyyo..
.yYyyyyyyyo.
yyyyyyyyyyyo
oooooooooooo
....nyyn....
.....nn.....
""")
icon("SCROLL", """
.tttttttttt.
tYYYYYYYYYYt
bttttttttttb
.tYnnnnnYYt.
.tYYYYYYYYt.
.tYnnnnnnYt.
.tYYYYYYYYt.
.tYnnnnYYYt.
.tYYYYYYYYt.
.tYYYYrrYYt.
btttttrrtttb
tYYYYYRRYYYt
.tttttttttt.
""")
icon("CHEST", """
..bbbbbbbbbb..
.btbbbbbbbbbn.
bttbbbbbbbbbbn
btbbbbyybbbbbn
yyyyyyyyyyyyyy
oooooykkyooooo
bbbbbykkybbbbn
btbbbboobbbbbn
btbbbbbbbbbbbn
btbbbbbbbbbbbn
nnnnnnnnnnnnnn
""")
icon("SHIELD", """
yyyyyyyyyyyy
yuuuuucccccy
yuuuuucccccy
yuuwwwwwwccy
yuuuuwwccccy
yuuuuwwccccy
ouUuuwwcccuo
.oUuuwwccuo.
.oUUuwwcuuo.
..oUUuuuuo..
...oUUuuo...
....oooo....
""")
icon("BOLT", """
......yyyy
.....yYyy.
....yYyy..
...yYyy...
..yYyyyyy.
.yYyyyyo..
....yyo...
...yyo....
..yyo.....
..yo......
.yo.......
.o........
""")
icon("KEY", """
.yyyy.........
yYYYYo........
yY..oyyyyyyyyy
yY..yYYYYYYYYo
yy..oooooyoyoo
yyyyoo...o.o..
.oooo....o....
""")
icon("SKULL", """
...wwwwwww...
..wwwwwwwwl..
.wwwwwwwwwwl.
.wwwwwwwwwwl.
.wkkkwwkkkwl.
.wkrkwwkrkwl.
.wkkkwwkkkwl.
.lwwwkkwwwlg.
..lwwwwwwlg..
...wkwkwkl...
...wkwkwkl...
...lglglgg...
""")
icon("REBORN", """
....vvvvvv....
..vvvVVVVvvv..
.vvVV....VVvv.
.vV..vvvv..Vv.
vvV.vvVVvv.Vvv
vV..vV..Vv..Vv
vV.vv.ww.v..Vv
vV.vV.ww.v..Vv
vV.vV...vv..Vv
vv..vvvvV..Vvv
.vV..VVV...Vv.
.vvV.....VVvv.
..vvvVVVVvvv..
....vvvvvv....
""")
icon("HAT", """
.....yyyy.....
...yyYwwyoo...
..yyYYkkyyoo..
..yYYYyyyyoo..
.yyYYyyyyyyoo.
.yYYyyyyyyyoo.
.yYyyyyyyyyoo.
yyyyyyyyyyyyyy
yYYYYYYYyyyyoo
.oooooooooooo.
""")
icon("MINER", """
....yyyyy....
...yYYwyyo...
..yyyyyyyyo..
..nssssssn...
..nsksskss...
..sssssssss..
...ssssss....
..uussssuu...
.uuuUuuUuuu..
.uuuUuuUuuu..
.ss.UUUU.ss..
....UUUU.....
....UU.UU....
....nn.nn....
""")
icon("SHARD", """
......w.......
......w.......
.....www......
.....wvw......
....wwvvw.....
..wwwvvvvvw...
wwvvvvYYvvvvvv
..vvvvYYvvVV..
....vvvvV.....
.....vvV......
.....vVV......
......V.......
......V.......
""")
icon("GIFT", """
...rr..rr.....
..r..rr..r....
..rr.rr.rr....
vvvvvyyvvvvvv.
vpppvyyvpppvV.
vvvvvyyvvvvvV.
.vvvvyyvvvvV..
.vvvvyyvvvvV..
.vvvvyyvvvvV..
.vvvvyyvvvvV..
.vvvvyyvvvvV..
.VVVVooVVVVV..
""")
