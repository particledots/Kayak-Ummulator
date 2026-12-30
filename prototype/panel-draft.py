import math, base64, sys
from PIL import ImageFont
F='/home/claude/ref/Anamnesis-/plugin/Fonts/'
W,H=900,806
GOLD='#B08D57';GT='#D4B27A';TX='#E8E1D0';SOFT='#B5AC98';MUT='#A39886';LAMP='#4C9BFF';SK='#121212';SKL='#2E2A22';CAP='#E9E2D2';CAPL='#BFB6A2';PT='#161514';BG='#0B0B0C'
o=[];boxes=[];cache={}
def fnt(file,size):
    k=(file,size)
    if k not in cache: cache[k]=ImageFont.truetype(F+file,int(size*20))
    return cache[k]
def tw(s,size,sp,file='SpaceGrotesk-Regular.ttf'): return fnt(file,size).getlength(s)/20+sp*len(s)
def text(s,x,y,c=TX,size=10,sp=1.2,a='middle',fam='SG',log=True,op=1):
    w=tw(s,size,sp,'Marcellus-Regular.ttf' if fam=='MC' else 'SpaceGrotesk-Regular.ttf')-sp
    x0={'middle':x-w/2,'start':x,'end':x-w}[a]
    if log: boxes.append((s,x0,y-size*.72,x0+w,y+size*.05))
    e=s.replace('&','&amp;')
    o.append(f'<text x="{x0:.2f}" y="{y}" font-family="{fam}" font-size="{size}" letter-spacing="{sp}" fill="{c}" opacity="{op}">{e}</text>')
def line(pts,op=1,dash=''): o.append(f'<polyline points="{" ".join(f"{a},{b}" for a,b in pts)}" fill="none" stroke="{GOLD}" stroke-width=".9" opacity="{op}" {f"stroke-dasharray={chr(34)}{dash}{chr(34)}" if dash else ""}/>')
def dot(x,y,r=1.8): o.append(f'<circle cx="{x}" cy="{y}" r="{r}" fill="{GOLD}"/>')
def node(x,y): o.append(f'<circle cx="{x}" cy="{y}" r="2.6" fill="{BG}" stroke="{GOLD}" stroke-width=".9"/>')
def arrow(x,y,d='d'):
    p={'d':[(x-3,y-4.5),(x,y),(x+3,y-4.5)],'u':[(x-3,y+4.5),(x,y),(x+3,y+4.5)],'r':[(x-4.5,y-3),(x,y),(x-4.5,y+3)],'l':[(x+4.5,y-3),(x,y),(x+4.5,y+3)]}[d]; line(p)
def frame(x,y,w,h,t):
    tl=tw(t,11,2)
    o.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="10" fill="none" stroke="{GOLD}" stroke-width=".9"/>')
    o.append(f'<rect x="{x+12}" y="{y-3}" width="{tl+11}" height="6" fill="{BG}"/>')
    text(t,x+18,y+4,GT,11,2,'start')
def knob(x,y,v,label,val='',big=False,op=1,ly=None):
    R=22 if big else 14.5; u=R/31
    o.append(f'<g opacity="{op}">')
    d=R*.7071
    o.append(f'<path d="M{x-d:.2f},{y+d:.2f} A{R},{R} 0 1 1 {x+d:.2f},{y+d:.2f}" fill="none" stroke="{GOLD}" stroke-width=".9"/>')
    dot(x-d,y+d);dot(x+d,y+d)
    o.append(f'<circle cx="{x}" cy="{y}" r="{22*u:.2f}" fill="{SK}" stroke="{SKL}" stroke-width="{1.2*u:.2f}"/><circle cx="{x}" cy="{y}" r="{16*u:.2f}" fill="{CAP}" stroke="{CAPL}" stroke-width="{.8*u:.2f}"/>')
    a=math.radians(-135+270*v);sx,sy=math.sin(a),-math.cos(a)
    o.append(f'<line x1="{x+5*u*sx:.2f}" y1="{y+5*u*sy:.2f}" x2="{x+15*u*sx:.2f}" y2="{y+15*u*sy:.2f}" stroke="{PT}" stroke-width="{max(2*u,1.3):.2f}" stroke-linecap="round"/>')
    b=y+R+(13 if big else 12)
    text(label,x,b,TX,9.5,1.0)
    if val: text(val,x,b+11.5,MUT,9.5,.3)
    o.append('</g>')
def lamp(x,y,on,label='',size=9.5,c=None):
    if on: o.append(f'<circle cx="{x}" cy="{y}" r="7" fill="{LAMP}" opacity=".22"/><circle cx="{x}" cy="{y}" r="3.2" fill="{LAMP}"/>')
    else: o.append(f'<circle cx="{x}" cy="{y}" r="2.9" fill="{BG}" stroke="{MUT}" stroke-width=".9"/>')
    if label: text(label,x+9,y+3.4,TX if on else SOFT,size,1.0,'start')
def pills(x,y,w,labels,sel,h=19):
    o.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{h/2}" fill="none" stroke="{GOLD}" stroke-width=".8"/>')
    ws=[tw(l,9.5,.8)+(20 if True else 0) for l in labels];s=w/sum(ws);cx=x
    for i,l in enumerate(labels):
        cw=ws[i]*s
        if i: line([(cx,y),(cx,y+h)])
        t=tw(l,9.5,.8)
        if i==sel:
            o.append(f'<circle cx="{cx+cw/2-t/2-1.5}" cy="{y+h/2}" r="5" fill="{LAMP}" opacity=".22"/><circle cx="{cx+cw/2-t/2-1.5}" cy="{y+h/2}" r="2.3" fill="{LAMP}"/>')
            text(l,cx+cw/2+5,y+h/2+3.4,TX,9.5,.8)
        else: text(l,cx+cw/2,y+h/2+3.4,MUT,9.5,.8)
        cx+=cw
def menu(x,y,w,s,h=19):
    o.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{h/2}" fill="none" stroke="{GOLD}" stroke-width=".8"/>')
    text(s,x+(w-14)/2,y+h/2+3.6,TX,10,.2)
    cx,cy=x+w-13,y+h/2;line([(cx-4,cy-2.5),(cx,cy+2.5),(cx+4,cy-2.5)])
def button(x,y,l,on=False):
    o.append(f'<circle cx="{x}" cy="{y}" r="11" fill="{SK}" stroke="{GOLD}" stroke-width=".9"/><circle cx="{x}" cy="{y}" r="6.6" fill="{CAP}" stroke="{CAPL}" stroke-width=".9"/>'); text(l,x,y+22,TX,9.5,1.0)
def screen(x,y,w,h): o.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="4" fill="#0F0F11" stroke="{GOLD}" stroke-opacity=".45" stroke-width=".8"/>')
def curve(p,op=.85,w=1.1,c=TX): o.append(f'<polyline points="{" ".join(f"{a:.2f},{b:.2f}" for a,b in p)}" fill="none" stroke="{c}" stroke-width="{w}" opacity="{op}" stroke-linejoin="round"/>')
S=lambda x:math.sin(2*math.pi*x);C=lambda x:math.cos(2*math.pi*x)

# header
text('PARTICLEDOTS',22,30,MUT,10,2.4,'start')
line([(170,26),(262,26)]);o.append(f'<path d="M262,22.6 l3.4,3.4 -3.4,3.4 -3.4,-3.4z" fill="{GOLD}"/>')
line([(638,26),(730,26)]);o.append(f'<path d="M638,22.6 l3.4,3.4 -3.4,3.4 -3.4,-3.4z" fill="{GOLD}"/>')
text('KAYAK UMMULATOR',450,34,GT,24,5,fam='MC')
menu(790,16,96,'ZOOM 100%',21)
frame(14,56,872,36,'PRESET · QUALITY')
menu(30,64,590,'Init',21); text('QUALITY',706,78,GT,10,1.5,'end'); menu(720,64,150,'4x',21)

# row A : UFG, delta-sigma
y=110
frame(14,y,436,158,'UFG')
knob(52,y+44,.42,'TIME','2.0 Hz',True)
knob(112,y+38,.5,'WALK','0%'); knob(166,y+38,.35,'SKEW','35%'); knob(224,y+38,.5,'SKEW MOD','0%'); knob(284,y+38,.66,'SHAPE','Raised')
screen(322,y+16,114,64)
p=[]
for i in range(201):
    t=i/100%1;x=t/.35 if t<.35 else (1-t)/.65;p.append((328+i*.51,y+74-(.5-.5*math.cos(math.pi*x))*50))
curve(p)
pills(30,y+112,142,['LOOP','ONE-SHOT'],0)
menu(184,y+112,146,'Hard sync')
lamp(38,y+145,True,'KEYS TRIGGER')
text('TRIGGER TYPE',250,y+146,SOFT,9,1.0)
button(394,y+116,'TRIGGER')
frame(458,y,428,158,'DELTA-SIGMA')
screen(472,y+16,400,52)
import random;random.seed(4);tot=.2;vals=[]
for i in range(32): tot=(tot+.5+.5*S(i*.93))%1;vals.append(tot)
o.append(f'<rect x="{476+8*12.25:.1f}" y="{y+18}" width="{8*12.25:.1f}" height="48" fill="{LAMP}" opacity=".10"/>')
for i,v in enumerate(vals):
    inn=8<=i<16;cur=i==11
    o.append(f'<rect x="{478.5+i*12.25:.1f}" y="{y+64-4-v*38:.1f}" width="7" height="{4+v*38:.1f}" fill="{LAMP if cur else TX}" opacity="{1 if cur else (.8 if inn else .25)}"/>')
for xx in (476+8*12.25,476+16*12.25): line([(xx,y+18),(xx,y+66)])
knob(500,y+94,.5,'LENGTH','8 steps'); knob(566,y+94,.2,'SMOOTH','20%'); knob(632,y+94,0,'CHANCE','0%')
button(708,y+96,'NEW STEP'); button(782,y+96,'NEW ALL'); button(846,y+96,'UNDO')
text('CLOCK: UFG',742,y+146,MUT,9,1.0); text('DATA: MOD',818,y+146,MUT,9,1.0)

# row B : ROOT, MOD
yb=290
frame(14,yb,436,130,'ROOT')
knob(52,yb+44,.5,'ROOT','0 st',True); knob(112,yb+38,0,'FINE','0.00')
text('STEPS',160,yb+33.5,SOFT,9,1.0,'start'); pills(206,yb+20,228,['FREE','SEMITONES','OCTAVES'],1)
text('SCALE',160,yb+61.5,SOFT,9,1.0,'start'); pills(206,yb+48,228,['OFF','12-TET','JUST'],1)
menu(206,yb+76,228,'08  Dorian pentatonic')
text('SEND TO',160,yb+115,SOFT,9,1.0,'start'); lamp(222,yb+112,True,'OSC'); lamp(286,yb+112,False,'UFG')
frame(458,yb,428,130,'MOD')
knob(502,yb+44,.5,'HARMONIC','x 1',True); knob(568,yb+38,.5,'ORDER','All'); knob(626,yb+38,.53,'DETUNE','+4 ct')
text('FOLLOWS',664,yb+33.5,SOFT,9,1.0,'start'); pills(722,yb+20,150,['ROOT','OSC','UFG'],1)
knob(690,yb+72,.5,'AMOUNT','0%'); 
text('FROM',742,yb+75.5,SOFT,9,1.0,'end'); pills(752,yb+62,120,['UFG','D-S'],0)
screen(752,yb+88,120,34)
curve([(756+i*.56,yb+105-12*(.6*S(i/100)+.4*S(2*i/100))) for i in range(201)])

# row C
yc=442;hc=246
frame(14,yc,214,hc,'PITCH · PULSAR')
knob(60,yc+44,.5,'FREQ','0 st',True); 
knob(60,yc+116,.5,'AMOUNT','0%'); pills(98,yc+104,116,['UFG','D-S'],1); lamp(108,yc+137,False,'Q-TRIG')
text('PITCH MOD',156,yc+95,SOFT,9,1.0)
knob(134,yc+38,0,'STRETCH','x 1.0'); 
knob(60,yc+202,.3,'','',True)
text('DAMPED / PULSAR',94,yc+199,TX,9.5,1.0,'start'); text('30%',94,yc+211,MUT,9.5,.3,'start')
line([(30,yc+167),(212,yc+167)],.4)
frame(236,yc,236,hc,'MORPH')
cx,cy=354,yc+91
names=['FMNT','FBPM2','2OP2','XPM2','ASYM','XPM','2OP','FBPM']
o.append(f'<circle cx="{cx}" cy="{cy}" r="52" fill="none" stroke="{GOLD}" stroke-width=".9"/>')
for i,n in enumerate(names):
    a=math.radians(45*i);X,Y=cx+52*math.sin(a),cy-52*math.cos(a)
    o.append(f'<circle cx="{X:.2f}" cy="{Y:.2f}" r="8" fill="{BG}"/>')
    lamp(X,Y,i==7)
    c=TX if i==7 else SOFT
    if i==0: text(n,cx,Y-12,c,9.5,1)
    elif i==4: text(n,cx,Y+19,c,9.5,1)
    elif i<4: text(n,X+11,Y+3.4,c,9.5,1,'start')
    else: text(n,X-11,Y+3.4,c,9.5,1,'end')
o.append('<g>');R=22;knobY=cy
# endless knob: full ring
u=26/31
o.append(f'<circle cx="{cx}" cy="{cy}" r="{22*u:.1f}" fill="{SK}" stroke="{SKL}"/><circle cx="{cx}" cy="{cy}" r="{16*u:.1f}" fill="{CAP}" stroke="{CAPL}" stroke-width=".7"/>')
a=math.radians(-45);o.append(f'<line x1="{cx+5*u*math.sin(a):.2f}" y1="{cy-5*u*math.cos(a):.2f}" x2="{cx+15*u*math.sin(a):.2f}" y2="{cy-15*u*math.cos(a):.2f}" stroke="{PT}" stroke-width="1.8" stroke-linecap="round"/></g>')
knob(284,yc+199,.5,'AMOUNT','0%'); pills(324,yc+199,130,['UFG','D-S'],0); text('MORPH MOD',389,yc+190,SOFT,9,1.0)
frame(480,yc,254,hc,'SHAPING')
for i,(n,v,val,am,avl,src) in enumerate([('SHIFT',0,'0%',.5,'0%',0),('DEPTH',.35,'35%',.72,'+44%',0),('SHAPE',.2,'20%',.5,'0%',1)]):
    x=524+i*83
    knob(x,yc+44,v,n,val,True)
    line([(x,yc+96),(x,yc+113)],.7); arrow(x,yc+95,'u')
    knob(x,yc+132,am,'AMOUNT',avl)
    pills(x-37.5,yc+180,75,['UFG','D-S'],src)
text('ASYM SIDE',500,yc+226.5,SOFT,9,1.0,'start'); pills(580,yc+213,140,['BELOW','ABOVE'],1)
frame(742,yc,144,hc,'SINE / COSINE')
screen(756,yc+18,116,116)
P=[]
for i in range(1201):
    t=i/1200*3;b=.35*S(t+.16*S(t))
    P.append((814+44*(C(t+.12*S(t))*.8+.2*C(4*t+.3*S(t)+.03*i/400)),yc+76-44*(S(t+.12*S(t))*.8+.2*S(4*t+.3*S(t)+.03*i/400))))
curve(P,.8,.9)
screen(756,yc+144,116,42); screen(756,yc+192,116,42)
f=lambda t,q:(S(t+q+.12*S(t))*.8+.2*S(4*t+q+.3*S(t)))
curve([(760+i*.54,yc+165-15*f(i/100,0)) for i in range(201)]);curve([(760+i*.54,yc+213-15*f(i/100,.25)) for i in range(201)])

# row D
yd=710
frame(14,yd,458,84,'PLAY')
lamp(38,yd+26,False,'DRONE'); lamp(38,yd+50,True,'KEYS')
for i,(n,v,val) in enumerate([('GLIDE',0,'off'),('ATTACK',.1,'4 ms'),('RELEASE',.45,'300 ms'),('VELOCITY',.5,'50%')]): knob(152+i*82,yd+32,v,n,val)
frame(480,yd,406,84,'OUTPUT')
for i,(n,v,val) in enumerate([('OSC',1,'100%'),('MOD',0,'0%'),('UFG',0,'0%'),('VOLUME',.7,'-6.0 dB')]): knob(518+i*68,yd+32,v,n,val)
for i in range(5): lamp(788+i*18,yd+32,i<3)
text('LEVEL',824,yd+54,SOFT,9,1.0)

# flow lines (between frames)
def flow(x1,y1,x2,y2,d,mid=None):
    line([(x1,y1),(x2,y2)] if mid is None else [(x1,y1)]+mid+[(x2,y2)]);node(x1,y1);arrow(x2,y2,d)
flow(100,290,100,268,'u')                        # Root -> UFG
flow(450,yb+90,458,yb+90,'r')                    # Root -> Mod
flow(450,y+130,458,y+130,'r')                    # UFG -> clock
flow(860,290,860,268,'u')                        # Mod -> data
flow(196,420,196,442,'d')                          # Root -> Osc
flow(607,420,607,442,'d')                        # Mod -> shaping
flow(228,yc+150,236,yc+150,'r');flow(472,yc+150,480,yc+150,'r');flow(734,yc+150,742,yc+150,'r')
flow(814,yc+hc,814,710,'d')

# text checks
bad=0
for i,a in enumerate(boxes):
    if a[1]<4 or a[3]>W-4: print('OUT',a);bad+=1
    for b in boxes[i+1:]:
        if a[1]<b[3]+1 and b[1]<a[3]+1 and a[2]<b[4] and b[2]<a[4]: print('HIT',a[0],'|',b[0]);bad+=1
print('texts',len(boxes),'collisions',bad)
b64=lambda f:base64.b64encode(open(F+f,'rb').read()).decode()
svg=f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}"><style>@font-face{{font-family:SG;src:url(data:font/ttf;base64,{b64("SpaceGrotesk-Regular.ttf")})}}@font-face{{font-family:MC;src:url(data:font/ttf;base64,{b64("Marcellus-Regular.ttf")})}}</style><rect width="{W}" height="{H}" rx="8" fill="{BG}"/>'+''.join(o)+'</svg>'
open('panel.svg','w').write(svg);open('p.html','w').write('<body style="margin:0;background:#000">'+svg)
from playwright.sync_api import sync_playwright
with sync_playwright() as p:
    b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox']);g=b.new_page(viewport={'width':W,'height':H},device_scale_factor=2);g.goto('file:///home/claude/panel/p.html');g.wait_for_timeout(400);g.screenshot(path='Kayak Ummulator panel draft.png');b.close()
