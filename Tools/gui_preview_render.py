# NATURA GUI preview renderer — reproduces the layout / colours / drawing rules of Source/GUI/*.cpp
import re, math, numpy as np, wave
from PIL import Image, ImageDraw, ImageFont, ImageFilter
SRC='/home/claude/NATURA/Source/Core/Parameters.cpp'
S=2  # supersampling
W,H=1748,1500; FR=20; FB=34
FD='/usr/share/fonts/truetype/dejavu/'
def F(kind,size):
    f={'title':'DejaVuSansCondensed-Bold.ttf','body':'DejaVuSans-Bold.ttf','plain':'DejaVuSans.ttf','lcd':'DejaVuSansMono.ttf'}[kind]
    return ImageFont.truetype(FD+f,max(1,int(size*S)))
def C(h,a=255): h=h&0xffffff; return ((h>>16)&255,(h>>8)&255,h&255,a)
cream=C(0x2A2C30); creamLow=C(0x222327); edge=C(0x3B3D43); header=C(0x323439); headerText=C(0xEDEAE3)
ink=C(0xD8D4CB); inkSoft=C(0x8C8982); section=C(0x25262A); lcdText=C(0xEDE9E0); lcdDim=C(0x86837C); lcdAcc=C(0xF3C672)
ledOn=C(0xFF6A3D); ledOff=C(0x4A2C24); chassis=C(0x131416); track=C(0x151619)
import os
VAR=os.environ.get('VARIANT','cool')
if VAR=='cool':
    cream=C(0x262A31); creamLow=C(0x1E2228); edge=C(0x384049); header=C(0x2D333B); section=C(0x22262C); track=C(0x13161A); lcdAcc=C(0x8FD3E8); ledOn=C(0x5CC8E6)
    ink=C(0xD6DCE2); inkSoft=C(0x87909A)
if VAR=='warm':
    cream=C(0x2E2A26); creamLow=C(0x25221F); edge=C(0x45403A); header=C(0x37322C); section=C(0x2A2723); track=C(0x181614); ink=C(0xE0D8CA); inkSoft=C(0x958B7C)
if VAR=='alu':
    cream=C(0xC9CCD1); creamLow=C(0xB3B7BD); edge=C(0x80858C); header=C(0xA9AEB5); headerText=C(0x1C2026); section=C(0xBCC0C6)
    track=C(0x24272B); ink=C(0x1E2227); inkSoft=C(0x4C535B); lcdAcc=C(0x8FD3E8); ledOn=C(0x4FB8DA)
if VAR=='cashmere':
    cream=C(0xDACCB9); creamLow=C(0xCBBBA6); edge=C(0x9E8D78); header=C(0xC6B49D); headerText=C(0x2E261E); section=C(0xD1C2AE)
    track=C(0x2A2622); ink=C(0x2C241C); inkSoft=C(0x6C5D4D); lcdAcc=C(0x8FD3E8); ledOn=C(0x4FB8DA)
if VAR=='creme':
    cream=C(0xF3EFE7); creamLow=C(0xE6E0D5); edge=C(0xBDB4A5); header=C(0xE3DCCF); headerText=C(0x2A2620); section=C(0xEBE6DC)
    track=C(0x2A2723); ink=C(0x2A2620); inkSoft=C(0x6F675B); lcdAcc=C(0x8FD3E8); ledOn=C(0x4FB8DA)
if VAR=='midnight':
    cream=C(0x1C1D20); creamLow=C(0x161719); edge=C(0x2E3034); header=C(0x232528); section=C(0x1A1B1E); track=C(0x101113)
ACC=[0xDB7A3C,0xC9604F,0xD6A23C,0x8EA45B,0x4F90A8,0x8AA7B8,0xA07D50,0xB26A90]
SUBC=0xC9604F; NOISEC=0xD8A23B; FXC=0xE07C68; GLOB=0x9A7A4F
def mix(a,b,t): return tuple(int(a[i]+(b[i]-a[i])*t) for i in range(3))+(255,)
def bri(c,k): return tuple(min(255,int(v+(255-v)*k)) for v in c[:3])+(255,) if k>0 else tuple(int(v*(1+k)) for v in c[:3])+(255,)

# ---------------------------------------------------------------- registry info
src=open(SRC).read()
def parse_specs(block):
    out=[];
    for m in re.finditer(r'\{ "(\w+)", "([^"]+)", (-?[\d.]+)f?, (-?[\d.]+)f?, (-?[\d.]+)f?, (-?[\d.]+)f?, "([^"]*)", (\{[^{}]*\}|onOff|\{ kSync[^}]*\})',block):
        k,n,mn,mx,df,ce,u,ch=m.groups(); mn,mx,df,ce=map(float,(mn,mx,df,ce))
        if ch=='onOff': choices=['Off','On']; kind='bool'
        elif 'kSync' in ch: choices=["2 bars","1 bar","1/2","1/4","1/4T","1/8D","1/8","1/8T","1/16D","1/16","1/16T","1/32D","1/32","1/32T","1/64","1/128"]; kind='choice'
        else:
            choices=re.findall(r'"([^"]+)"',ch); kind='choice' if choices else 'float'
        out.append(dict(key=k,name=n,min=mn,max=mx,df=df,ce=ce,choices=choices,kind=kind))
    return out
pb=src[src.index('physSpecs (int s)'):src.index('struct FxSpec')]
phys=[parse_specs(g) for g in pb.split('{ // ')[1:]]
fb=src[src.index('fxSpecs (int e)'):src.index('kLfoShapes')]
fxs=[parse_specs('{'+g) for g in re.split(r'\n        \{ \{',fb)[1:]]
FXT=["SPECTRAL MORPH","GRANULAR FREEZE","TIME WARP","RESONATOR","GLITCH / STUTTER","FREQUENCY SHIFTER","CONVOLUTION / SPACE","DOPPLER MOTION","PITCH DIMENSION","SPECTRAL DISTORTION","SPATIAL MOTION","SUB HARMONIC"]
def norm(mn,mx,df,ce=0,sym=False):
    p=(df-mn)/(mx-mn)
    if ce<=mn or ce>=mx or sym: return p
    sk=math.log(.5)/math.log((ce-mn)/(mx-mn)); return p**sk

# ---------------------------------------------------------------- canvas
img=Image.new('RGB',(W*S,H*S),(C(0x3B3F44) if VAR=='alu' else C(0x4A4036) if VAR=='cashmere' else C(0x5A5247) if VAR=='creme' else C(0x0F1215) if VAR=='cool' else C(0x16130F) if VAR=='warm' else C(0x0B0B0C) if VAR=='midnight' else C(0x131416))[:3]); d=ImageDraw.Draw(img,'RGBA')
def R(x): return int(round(x*S))
def box(x,y,w,h): return [R(x),R(y),R(x+w),R(y+h)]
def grad_rrect(x,y,w,h,c1,c2,rad,target=None):
    target=target or img
    ww,hh=R(w),R(h)
    if ww<=0 or hh<=0: return
    t=np.linspace(0,1,hh)[:,None,None]
    a=np.array(c1[:3]);b=np.array(c2[:3]); g=(a+(b-a)*t).repeat(ww,1)
    tile=Image.fromarray(g.astype(np.uint8),'RGB')
    m=Image.new('L',(ww,hh),0); ImageDraw.Draw(m).rounded_rectangle([0,0,ww-1,hh-1],R(rad),fill=c1[3] if len(c1)>3 else 255)
    target.paste(tile,(R(x),R(y)),m)
def text(x,y,w,h,s,font,col,align='c',fit=True):
    if fit:
        f=font; sz=font.size
        while f.getlength(s)>R(w) and sz>6: sz-=1; f=ImageFont.truetype(font.path,sz)
        font=f
    tw=font.getlength(s); bb=font.getbbox(s); th=bb[3]-bb[1]
    tx={'c':R(x)+(R(w)-tw)/2,'l':R(x),'r':R(x+w)-tw}[align]
    d.text((tx,R(y)+(R(h)-th)/2-bb[1]),s,font=font,fill=col)
def lcd(x,y,w,h,rad=5):
    d.rounded_rectangle([R(x),R(y+1.5),R(x+w),R(y+h+1.5)],R(rad),fill=(0,0,0,90))
    d.rounded_rectangle(box(x,y,w,h),R(rad),fill=C(0x2A2723))
    grad_rrect(x+2,y+2,w-4,h-4,C(0x1A1918),C(0x0E0E0D),rad-1)
    d.rounded_rectangle(box(x+2,y+2,w-4,(h-4)*.35),R(rad-1),fill=(255,255,255,10))
def screw(cx,cy,r,ang):
    d.ellipse(box(cx-r,cy-r,2*r,2*r),fill=C(0xB0A99D),outline=C(0x4A453E),width=max(1,R(.6)))
    d.ellipse(box(cx-r*.9,cy-r*.9,r,r),fill=C(0xD8D2C6))
    dx,dy=math.cos(ang)*r*.7,math.sin(ang)*r*.7
    d.line([R(cx-dx),R(cy-dy),R(cx+dx),R(cy+dy)],fill=C(0x4A453E),width=max(1,R(r*.28)))
def tag(x,y,w,h,s):
    d.rounded_rectangle(box(x,y,w,h),R(2),outline=ink[:3]+(140,),width=max(1,R(.8)))
    text(x,y,w,h,s,F('body',h*.62),ink)
def ang(n): return math.pi*1.25+n*math.pi*1.5
def knob(cx,cy,size,n,acc):
    acc=C(acc); Rr=size*.49; ar=Rr*.86; aw=max(2,size*.075)
    d.ellipse(box(cx-Rr,cy-Rr,2*Rr,2*Rr),fill=track,outline=(255,255,255,13),width=max(1,R(.8)))
    st=math.degrees(ang(0))-90; en=math.degrees(ang(1))-90; vv=math.degrees(ang(n))-90
    d.arc(box(cx-ar,cy-ar,2*ar,2*ar),st,en,fill=C(0x2E3035),width=max(1,R(aw)))
    if n>0.003:
        d.arc(box(cx-ar-aw*.5,cy-ar-aw*.5,2*ar+aw,2*ar+aw),st,vv,fill=acc[:3]+(64,),width=max(1,R(aw*2)))
        d.arc(box(cx-ar,cy-ar,2*ar,2*ar),st,vv,fill=acc,width=max(1,R(aw)))
    K=Rr*.66
    d.ellipse(box(cx-K,cy-K+size*.04,2*K,2*K),fill=(0,0,0,140))
    grad_rrect(cx-K,cy-K,2*K,2*K,C(0x2B2C2F),C(0x0A0A0B),K)
    d.ellipse(box(cx-K,cy-K,2*K,2*K),outline=C(0x45474C),width=max(1,R(max(.8,size*.018))))
    d.ellipse(box(cx-K*.7,cy-K*.85,K*1.4,K*.8),fill=(255,255,255,18))
    a2=ang(n); pw=max(1.6,size*.05)
    x1,y1=cx+K*.37*math.sin(a2),cy-K*.37*math.cos(a2); x2,y2=cx+K*.9*math.sin(a2),cy-K*.9*math.cos(a2)
    d.line([R(x1),R(y1),R(x2),R(y2)],fill=C(0xF6F2EA),width=max(1,R(pw)))
def pknob(x,y,w,h,label,n,acc):
    lh=max(10,min(14,h//5)); s=min(w,h-lh)
    knob(x+w/2,y+(h-lh)/2,s,n,acc)
    text(x,y+h-lh,w,lh,label.upper(),F('body',lh*.78),ink)
def choice(x,y,w,h,label,value):
    if label:
        text(x,y,w,12,label.upper(),F('body',10),ink,'l'); y+=13; h-=13
    bh=min(h,24); by=y+(h-bh)/2
    lcd(x,by,w,bh,4)
    text(x+5,by+1,w-20,bh-2,value,F('lcd',min(13,bh*.55)),lcdText,'l')
    s=min(6,bh*.22); tx=x+w-9; ty=by+bh/2
    d.polygon([(R(tx-s),R(ty-s*.45)),(R(tx),R(ty-s*.45)),(R(tx-s/2),R(ty+s*.5))],fill=lcdAcc)
def led(x,y,sz,on=False):
    c=sz/2; cx,cy=x+c,y+c
    d.ellipse(box(x+1,y+2.2,sz-2,sz-2),fill=(0,0,0,90))
    grad_rrect(x+1,y+1,sz-2,sz-2,C(0xEEE9DF),C(0x8A8378),sz/2)
    lr=(sz-2)*.36
    if on: d.ellipse(box(cx-lr-2,cy-lr-2,2*lr+4,2*lr+4),fill=ledOn[:3]+(90,)); grad_rrect(cx-lr,cy-lr,2*lr,2*lr,C(0xFFD2A8),bri(ledOn,-.2),lr)
    else: grad_rrect(cx-lr,cy-lr,2*lr,2*lr,bri(ledOff,.2),bri(ledOff,-.5),lr)
    pr=lr*.52; col=(255,255,255,240 if on else 140)
    d.arc(box(cx-pr,cy-pr,2*pr,2*pr),-90+35,270-35,fill=col,width=max(1,R(sz*.07)))
    d.line([R(cx),R(cy-pr*1.25),R(cx),R(cy-pr*.2)],fill=col,width=max(1,R(sz*.07)))
def bat(x,y,w,h,label,on=False):
    tw=min(w-4,34); th=tw*.52; tx=x+(w-tw)/2; ty=y+4
    d.rounded_rectangle(box(tx,ty,tw,th),R(th/2),fill=ledOn if on else track,outline=(255,255,255,20),width=max(1,R(.8)))
    kd=th-4; kx=tx+tw-kd-2 if on else tx+2
    d.ellipse(box(kx,ty+3,kd,kd),fill=(0,0,0,90)); d.ellipse(box(kx,ty+2,kd,kd),fill=C(0xEDEAE3))
    text(x,y+h-11,w,11,label,F('body',9.5),inkSoft)
def button(x,y,w,h,label,on=False):
    off1,off2,offe=(C(0xE4E6E9),C(0xB7BBC1),C(0x7D828A)) if VAR=='alu' else (C(0xEDE3D6),C(0xC9B9A4),C(0x8E7D69)) if VAR=='cashmere' else (C(0xFBF9F4),C(0xDDD6C9),C(0xA49B8C)) if VAR=='creme' else (C(0x3A3C41),C(0x2C2E32),C(0x4A4C52))
    if VAR in ('alu','cashmere','creme'): d.rounded_rectangle(box(x,y+1.2,w,h),R(4),fill=(0,0,0,50))
    grad_rrect(x,y,w,h,lcdAcc if on else off1,bri(lcdAcc,-.25) if on else off2,4)
    d.rounded_rectangle(box(x,y,w,h),R(4),outline=bri(lcdAcc,-.4) if on else offe,width=max(1,R(.8)))
    text(x+4,y,w-8,h,label,F('body',min(12,h*.46)),C(0x1A1A1A) if on else ink)

# paper texture overlay
rng=np.random.default_rng(3)
def paper(x,y,w,h,rad):
    ww,hh=R(w),R(h); n=rng.random((hh//2+1,ww//2+1)); n=np.kron(n,np.ones((2,2)))[:hh,:ww]
    a=np.where(n>.5,(n-.5)*26,(.5-n)*13).astype(np.uint8); col=np.where(n>.5,255,0).astype(np.uint8)
    m=Image.new('L',(ww,hh),0); ImageDraw.Draw(m).rounded_rectangle([0,0,ww-1,hh-1],R(rad),fill=255)
    mw=Image.fromarray(np.where(n>.5,a,0).astype(np.uint8),'L'); mb=Image.fromarray(np.where(n<=.5,a,0).astype(np.uint8),'L')
    from PIL import ImageChops
    img.paste((255,255,255),(R(x),R(y),R(x)+ww,R(y)+hh),ImageChops.multiply(mw,m)); img.paste((0,0,0),(R(x),R(y),R(x)+ww,R(y)+hh),ImageChops.multiply(mb,m))
_brush_cache={}
def brushed(x,y,w,h,rad,strength=1.0):
    if VAR not in ('alu','cashmere','creme'): return
    ww,hh=R(w),R(h)
    if ww<=0 or hh<=0: return
    rr=np.random.default_rng(ww*7+hh)
    if VAR=='alu':
        rows=rr.random((hh,1)); fine=rr.random((hh,ww))*0.35
        k=np.ones(25)/25; fine=np.apply_along_axis(lambda r: np.convolve(r,k,'same'),1,fine)
        n=np.clip(rows*0.6+fine,0,1); amt=38
    else:   # cashmere: soft, matte, woven grain (no streaks)
        g=rr.random((hh//3+2,ww//3+2)); g=np.kron(g,np.ones((3,3)))[:hh,:ww]
        n=np.clip(0.5+(g-0.5)*0.55+(rr.random((hh,ww))-0.5)*0.35,0,1); amt=22 if VAR=='cashmere' else 14
    a=(np.abs(n-0.5)*2*amt*strength).astype(np.uint8)
    m=Image.new('L',(ww,hh),0); ImageDraw.Draw(m).rounded_rectangle([0,0,ww-1,hh-1],R(rad),fill=255)
    from PIL import ImageChops
    mw=Image.fromarray(np.where(n>.5,a,0).astype(np.uint8),'L'); mb=Image.fromarray(np.where(n<=.5,a//2,0).astype(np.uint8),'L')
    img.paste((255,255,255),(R(x),R(y),R(x)+ww,R(y)+hh),ImageChops.multiply(mw,m)); img.paste((0,0,0),(R(x),R(y),R(x)+ww,R(y)+hh),ImageChops.multiply(mb,m))
def shadow(x,y,w,h):
    d.rounded_rectangle(box(x-1,y+3-1,w+2,h+2),R(7),fill=(0,0,0,150))
def panel(x,y,w,h,title,acc,power=None,hl=False,tabs=None,tabw=96,cur=0):
    shadow(x,y,w,h)
    grad_rrect(x,y,w,h,cream,creamLow,6); brushed(x,y,w,h,6)
    grad_rrect(x+.5,y+.5,w-1,30,bri(header,.06),header,6); brushed(x+.5,y+.5,w-1,30,6,.7)
    d.rectangle(box(x+.5,y+20,w-1,10.5),fill=header)
    d.rectangle(box(x+.5,y+30,w-1,2),fill=C(acc))
    d.rounded_rectangle(box(x,y,w,h),R(6),outline=C(acc) if hl else edge,width=max(1,R(1.8 if hl else 1.0)))
    tx=34 if power is not None else 12; tabsW=(len(tabs)*tabw+12) if tabs else 0
    text(x+tx,y,w-tx-tabsW,30,title,F('title',14),headerText,'l')
    if power is not None: led(x+5,y+4,22,power)
    if tabs:
        xx=x+w-8-len(tabs)*tabw
        for i,t in enumerate(tabs): button(xx+2+i*tabw,y+4,tabw-4,22,t,on=(i==cur))
def sectionbox(x,y,w,h,title):
    d.rounded_rectangle(box(x,y,w,h),R(4),fill=section,outline=edge,width=max(1,R(.9))); brushed(x,y,w,h,4,.5)
    if VAR in ('alu','cashmere','creme'): d.line([R(x+4),R(y+h-1),R(x+w-4),R(y+h-1)],fill=(255,255,255,120),width=R(1)); d.line([R(x+4),R(y+1),R(x+w-4),R(y+1)],fill=(0,0,0,60),width=R(1))
    tw=F('body',10).getlength(title)/S+14; tag(x+6,y+4,tw,14,title)
def flow(area,items,cw,ch,ww=0):
    ax,ay,aw,ah=area; rows=[[]]; xx=0
    for it in items:
        w=ww if it.get('wide') else cw
        if xx+w>aw and rows[-1]: rows.append([]); xx=0
        rows[-1].append(it); xx+=w
    yy=ay
    for row in rows:
        rw=sum(ww if i.get('wide') else cw for i in row); cx=ax+(aw-rw)//2
        for it in row:
            w=ww if it.get('wide') else cw; it['rect']=(cx,yy,w,ch); cx+=w
        yy+=ch
def draw_item(it,acc):
    x,y,w,h=it['rect']
    if it['t']=='k': pknob(x,y,w,h,it['l'],it['n'],acc)
    elif it['t']=='c': choice(x,y,w,h,it['l'],it['v'])
    elif it['t']=='b': bat(x,y,w,h,it['l'],it.get('on',False))
def K(l,n): return dict(t='k',l=l,n=n)
def CH(l,v,wide=True): return dict(t='c',l=l,v=v,wide=wide)
def BT(l,on=False): return dict(t='b',l=l,on=on)
SHORT={"Movement Irregularity":"Irregular","Movement Speed":"Speed","Aerodynamic Noise":"Aero Noise","Wing Flexibility":"Flex","Feather Density":"Feathers","Flight Intensity":"Intensity","Air Resistance":"Air Resist","Body Resonance":"Body Res","Wing Asymmetry":"Asymmetry","Flapping Rate":"Flap Rate","Jump Probability":"Jump","Step Frequency":"Step Freq","Buzz Harmonics":"Harmonics","Swarm Density":"Swarm","Organic Texture":"Texture","Surface Impact":"Impact","Stereo Spread":"Spread","Whistle Pitch":"Whis.Pitch","Whistle Focus":"Focus","Atmos Movement":"Movement","Air Pressure":"Pressure","Body Impacts":"Impacts","Shoe Hardness":"Shoe","Body Weight":"Weight","Body Mass":"Mass","Impact Force":"Impact","Body Movement":"Body Move","Flight Speed":"Speed"}

# ---------------------------------------------------------------- layout (Content::resized)
G=8; X0=G; Y0=G; CW=W-2*G
hy=Y0; srcY=hy+90+G; srcH=380; midY=srcY+srcH+G; midH=330; fxY=midY+midH+G; fxH=290; botY=fxY+fxH+G; botH=H-G-botY
sw=(CW-7*G)//8

# ---- header
shadow(X0,hy,CW,90); grad_rrect(X0,hy,CW,90,cream if VAR in ('alu','cashmere','creme') else header,creamLow,6); brushed(X0,hy,CW,90,6)
d.rounded_rectangle(box(X0,hy,CW,90),R(6),outline=edge,width=R(1))
f=F('title',42); s='NATURA'; xx=X0+22
for ch in s: d.text((R(xx),R(hy+12)),ch,font=f,fill=ink); xx+=f.getlength(ch)/S+11
text(X0+24,hy+58,420,16,"PROCEDURAL  NATURE  SYNTHESIS  &  CINEMATIC  SOUND  DESIGN",F('body',9.8),inkSoft,'l')
for i in range(8): d.rounded_rectangle(box(X0+24+i*14,hy+78,11,3.5),R(1.5),fill=C(ACC[i]))
for vx in (454,1000,1176,1460): d.line([R(X0+vx),R(hy+12),R(X0+vx),R(hy+78)],fill=edge,width=R(1))
for (tx,tw,s) in ((470,64,"PRESET"),(1016,70,"RANDOM"),(1192,60,"MORPH"),(1470,64,"OUTPUT"),(CW-86,52,"ZOOM")): tag(X0+tx,hy+6,tw,13,s)
by=hy+26
button(X0+470,by,26,28,"<"); lcd(X0+500,by,300,28,4); text(X0+506,by,288,28,"EXPERIMENTAL  /  Init",F('lcd',13),lcdText)
button(X0+804,by,26,28,">"); button(X0+834,by,28,28,"+"); button(X0+866,by,120,28,"PRESETS")
lcd(X0+500,by+34,300,22,4); text(X0+508,by+34,280,22,"search presets",F('lcd',12),lcdDim,'l')
button(X0+1016,by,100,28,"RANDOMIZE"); pknob(X0+1120,hy+14,50,66,"Intensity",.5,GLOB)
button(X0+1192,by,30,28,"A"); button(X0+1226,by,30,28,"B"); pknob(X0+1262,hy+14,50,66,"Morph",0,GLOB)
lcd(X0+1318,hy+20,134,50,4); text(X0+1325,hy+24,120,20,"BIRDS WING SIZE",F('lcd',10.5),lcdDim,'l'); text(X0+1325,hy+44,120,22,"0.50",F('lcd',14),lcdText,'l')
mvn=norm(-60,6,0,-12)
pknob(X0+1468,hy+18,56,66,"Natural",1,ACC[3]); pknob(X0+1524,hy+18,56,66,"Cinematic",1,FXC); pknob(X0+1580,hy+18,56,66,"Master",mvn,NOISEC)
choice(X0+CW-86,by,76,28,"","75%")

# ---- 8 source panels
TITLES=["BIRDS & WINGS","ANIMAL MOVEMENT","HUMAN FOLEY","INSECTS & ORGANISMS","WATER & FLUID","WIND & AIR","EARTH & VEGETATION","ABSTRACT ORGANIC"]
for si in range(8):
    x=X0+si*(sw+G); y=srcY; acc=ACC[si]
    panel(x,y,sw,srcH,f"{si+1:02d}  {TITLES[si]}",acc,power=(si==0),hl=(si==0))
    bx,byy,bw,bh=x+8,y+36,sw-16,srcH-44
    lcd(bx+10,byy,bw-20,24,4); text(bx+10,byy,bw-20,24,"IDLE",F('lcd',13),lcdText)
    hero={0:[0,1,6,8],1:[0,1,5,3],2:[0,3,5,6],3:[0,3,5,6],4:[0,1,2,3],5:[0,1,3,4],6:[0,1,6,7],7:[0,1,2,3]}[si]
    hb=(bx,byy+30,bw,bh-30-64); cw=hb[2]//2; ch=hb[3]//2
    for i,k in enumerate(hero):
        p=phys[si][k]; lab=SHORT.get(p['name'],p['name']); cx_,cy_=hb[0]+(i%2)*cw+4,hb[1]+(i//2)*ch+2
        if p['kind']=='choice': choice(cx_,cy_+(ch-4-44)/2,cw-8,44,lab,p['choices'][int(p['df'])])
        else: pknob(cx_,cy_,cw-8,ch-4,lab,norm(p['min'],p['max'],p['df'],p['ce']),acc)
    main=[K("Level",.7),K("Pan",.5),K("Freq",.5),K("Reso",.3)]
    flow((bx,byy+bh-58,bw,58),main,bw//4,58)
    for it in main: draw_item(it,acc)

# ---- detail panel (page: PHYSICAL MODEL)
dx,dy,dw,dh=X0,midY,1092,midH; acc=ACC[0]
panel(dx,dy,dw,dh,"SOURCE 01  ·  BIRDS & WINGS  ·  DETAIL",acc,tabs=["PHYSICAL MODEL","ENV / LFO / FILTER","ARP / BEHAVIOUR"],tabw=150,cur=0)
pbx=(dx+16,dy+36,dw-32,dh-44); sectionbox(*pbx,"PHYSICAL MODEL")
r_=(pbx[0]+10,pbx[1]+30,pbx[2]-20,pbx[3]-30); cwd=r_[2]//10; rowy=r_[1]+(r_[3]-118)/2
for k,p in enumerate(phys[0]):
    lab=SHORT.get(p['name'],p['name']); x_=r_[0]+k*cwd+6
    pknob(x_,rowy,cwd-12,118,lab,norm(p['min'],p['max'],p['df'],p['ce']),acc)

# ---- sub & noise (MAIN pages)
sx=X0+1092+G; panel(sx,midY,300,midH,"SUB OSC",SUBC,power=False,tabs=["MAIN","ENV / LFO"],tabw=84)
items=[CH("Waveform","Sine",False),CH("Octave","-1",False),CH("Output Routing","Dry Only",False)]
bb_=(sx+12,midY+40,276,midH-52); flow((bb_[0],bb_[1],bb_[2],88),items,136,44); [draw_item(i,SUBC) for i in items]
ks=[K("Tune",.5),K("Level",.6),K("Drive",0),K("Pan",.5),K("FX Send",0)]
flow((bb_[0],bb_[1]+96,bb_[2],bb_[3]-96),ks,90,84); [draw_item(i,SUBC) for i in ks]
nx=sx+300+G; nw=X0+CW-nx; panel(nx,midY,nw,midH,"NOISE",NOISEC,power=False,tabs=["MAIN","SHAPE","CHARACTER"],tabw=80)
bb_=(nx+12,midY+40,nw-24,midH-52)
items=[CH("Type","Pink",False),CH("Filter Type","Low Pass",False),CH("Output Routing","Main + FX",False)]
flow((bb_[0],bb_[1],bb_[2],44),items,100,44); [draw_item(i,NOISEC) for i in items]
ks=[K("Frequency",norm(20,20000,8000,1000)),K("Resonance",.2),K("Level",.4),K("Stereo Width",.6),K("Pan",.5),K("FX Send",.3)]
flow((bb_[0],bb_[1]+52,bb_[2],bb_[3]-52),ks,96,100); [draw_item(i,NOISEC) for i in ks]

# ---- FX section
panel(X0,fxY,CW,fxH,"CINEMATIC MASTER EFFECTS",FXC)
lcd(X0+300,fxY+4,CW-470,22,4)
order=[8,5,0,9,1,2,4,3,11,7,10,6]; keys=["smorph","gran","twarp","reso","glitch","fshift","space","doppler","pitch","sdist","spatial","subh"]
text(X0+307,fxY+4,80,11,"SIGNAL CHAIN",F('lcd',9),lcdDim,'l')
text(X0+307,fxY+13,CW-490,13," > ".join(keys[e].upper() for e in order),F('lcd',10),lcdText,'l')
choice(X0+CW-150,fxY+3,140,24,"","Serial")
fb_=(X0+8,fxY+38,CW-16,fxH-46); cw_=(fb_[2]-40)//6; ch_=(fb_[3]-8)//2
accs=[FXC,NOISEC,ACC[4],ACC[3]]
for slot,e in enumerate(order):
    x=fb_[0]+(slot%6)*(cw_+8); y=fb_[1]+(slot//6)*(ch_+8); a=accs[e%4]
    d.rounded_rectangle(box(x,y,cw_,ch_),R(4),fill=section,outline=edge,width=R(1)); brushed(x,y,cw_,ch_,4,.5)
    d.rounded_rectangle(box(x,y,cw_,24),R(4),fill=header); brushed(x,y,cw_,24,4,.6)
    text(x+28,y,cw_-100,24,FXT[e],F('title',12),headerText,'l'); led(x+4,y+2,20,False)
    for k,lb in enumerate(("<",">","P")): button(x+cw_-62+k*20,y+3,18,18,lb)
    items=[K("Mix",.4),K("Level",norm(-24,12,0))]
    for p in fxs[e]:
        if p['kind']=='choice': items.append(CH(p['name'],p['choices'][int(p['df'])]))
        elif p['kind']=='bool': items.append(BT(p['name'].upper()))
        else: items.append(K(p['name'],norm(p['min'],p['max'],p['df'],p['ce'],p['key'] in('shift',) and e==5)))
    import json; FS=dict(json.load(open('fxshort.json')))
    for it in items: it['l']=FS.get(it['l'],it['l'])
    pg=[]; u=0; npg=1
    for it in items:
        uu=2 if it.get('wide') else 1
        if u+uu>5: npg+=1; u=0
        if npg==1: pg.append(it)
        u+=uu
    if npg>1: button(x+cw_-96,y+3,30,18,f"1/{npg}")
    aw_=cw_-8; flow((x+4,y+28+((ch_-30)-72)/2,aw_,72),pg,aw_//5,72,2*(aw_//5)); [draw_item(i,a) for i in pg]

# ---- workbench (matrix page)
panel(X0,botY,1092,botH,"WORKBENCH",GLOB)
tabsn=["MOD MATRIX","EVENT SEQUENCER","MOTION DESIGNER","GLOBAL / RANDOM","SAMPLE & ANALYSIS"]
tx0=X0+130+4; tw=(1092-130-8)//5
for i,t in enumerate(tabsn): button(tx0+i*tw+2,botY+3,tw-4,24,t,on=(i==0))
pb_=(X0+6+6,botY+34+22,1092-24,botH-38-8-44); colW=(pb_[2]-12)//2; rowH=pb_[3]//8
for c in range(2):
    xx=pb_[0]+c*(colW+12)+24
    for off,wd,t in ((0,132,"SOURCE"),(136,194,"DESTINATION"),(330,44,"DEPTH"),(374,72,"POLARITY"),(450,80,"CURVE")):
        text(xx+off,botY+34+4,wd,14,t,F('body',10),inkSoft,'l' if t!="DEPTH" else 'c')
for m in range(16):
    x=pb_[0]+(m//8)*(colW+12); y=pb_[1]+(m%8)*rowH
    lcd(x,y+4,20,rowH-8,3); text(x,y+4,20,rowH-8,str(m+1),F('lcd',11),lcdAcc[:3]+(60,))
    xx=x+24; yy=y+2; hh=rowH-4
    choice(xx,yy,132,hh,"","None"); choice(xx+136,yy,194,hh,"","None")
    knob(xx+334+18,yy+hh/2+3,min(36,hh),.5,GLOB)
    choice(xx+374,yy,72,hh,"","Bipolar"); choice(xx+450,yy,colW-24-450,hh,"","Linear")

# ---- spectrum display (fed with a real NATURA render)
sx0=X0+1092+G; sw0=X0+CW-sx0
shadow(sx0,botY,sw0,botH); lcd(sx0,botY,sw0,botH,6)
inn=[sx0+12,botY+10,sw0-24,botH-20]
text(inn[0],inn[1],300,14,"CINEMATIC DRONES",F('lcd',11),lcdDim,'l'); text(inn[0],inn[1]+14,400,20,"Abyssal Organism",F('lcd',17),lcdText,'l')
meter=(inn[0]+inn[2]-70,inn[1],70,inn[3]); plot=(inn[0]+26,inn[1]+34,inn[2]-70-26,inn[3]-34-16)
w=wave.open('/home/claude/demo/wav/19_Abyssal_Organism.wav'); x=np.frombuffer(w.readframes(w.getnframes()),dtype=np.int16).reshape(-1,2).mean(1)/32768.
seg=x[int(6*48000):int(6*48000)+2048]; mag=np.abs(np.fft.rfft(seg*np.hanning(2048)))
def yfor(db): return plot[1]+(min(0,max(-90,db))/-90)*plot[3]
def xfor(hz): return plot[0]+math.log(hz/20)/math.log(1000)*plot[2]
for db in (0,-18,-36,-54,-72):
    d.line([R(plot[0]),R(yfor(db)),R(plot[0]+plot[2]),R(yfor(db))],fill=(255,255,255,18),width=R(1)); text(inn[0],yfor(db)-6,24,12,str(db),F('lcd',10),lcdDim,'l')
for hz,t in ((50,"50"),(100,"100"),(500,"500"),(1000,"1K"),(5000,"5K"),(10000,"10K")):
    d.line([R(xfor(hz)),R(plot[1]),R(xfor(hz)),R(plot[1]+plot[3])],fill=(255,255,255,18),width=R(1)); text(xfor(hz)-15,plot[1]+plot[3]+2,30,12,t,F('lcd',10),lcdDim)
pts=[(R(plot[0]),R(plot[1]+plot[3]))]
for bnd in range(160):
    f0=20*1000**(bnd/160); f1=20*1000**((bnd+1)/160); k0=int(f0/48000*2048); k1=max(k0+1,int(f1/48000*2048))
    m=mag[k0:min(k1,1024)].max() if k0<1024 else 0
    db=20*math.log10(m/512+1e-5)+4.5*math.log2(bnd/16+1)
    pts.append((R(plot[0]+plot[2]*(bnd+.5)/160),R(yfor(db))))
pts.append((R(plot[0]+plot[2]),R(plot[1]+plot[3])))
d.polygon(pts,fill=(160,156,150,150)); d.line(pts[1:-1],fill=C(0xF4F1EA),width=R(1.3))
mx_,my_,mw_,mh_=meter[0]+6,meter[1],meter[2]-12,meter[3]-22; scl=24
for db in (0,-6,-12,-24,-48): yy=my_+mh_-(db+60)/60*mh_; text(mx_,yy-5,22,10,str(db),F('lcd',9.5),lcdDim,'r')
bw_=(mw_-scl)/2-2
for i,lv in enumerate((-12.5,-13.4)):
    bx_=mx_+scl+i*(bw_+4); d.rounded_rectangle(box(bx_,my_,bw_,mh_),R(2),fill=C(0x1E1C1A))
    hgt=(lv+60)/60*mh_; grad_rrect(bx_,my_+mh_-hgt,bw_,hgt,lcdText,C(0x6F6B64),2)
text(meter[0],meter[1]+meter[3]-20,meter[2],20,"-6.5",F('lcd',15),lcdText)

# ---------------------------------------------------------------- editor frame (wood) + plaque
def woodtex(w,h,vertical):
    if VAR=='warm': return woodtex_walnut(w,h,vertical)
    if VAR in ('cashmere','creme'):
        ww,hh=(h,w) if vertical else (w,h)
        rr=np.random.default_rng(9)
        t=np.clip(.5+(rr.random((hh,ww))-.5)*.25,0,1)[...,None]
        a,b=(np.array([0x7A,0x6A,0x58]),np.array([0x9C,0x8A,0x75])) if VAR=='cashmere' else (np.array([0xB5,0xAD,0x9F]),np.array([0xD2,0xCB,0xBE])); c=a+(b-a)*t
        g=np.linspace(1.15,.75,hh)[:,None,None]; c=np.clip(c*g,0,255).astype(np.uint8)
        im=Image.fromarray(c,'RGB'); return im.rotate(90,expand=True) if vertical else im
    if VAR=='alu':
        ww,hh=(h,w) if vertical else (w,h)
        rr=np.random.default_rng(9); streak=rr.random(hh)[:,None]
        t=np.clip(.45*streak+.25*rr.random((hh,ww))+.2,0,1)[...,None]
        a=np.array([0x6E,0x73,0x7A]);b=np.array([0x9E,0xA3,0xAA]); c=a+(b-a)*t
        g=np.linspace(1.18,.72,hh)[:,None,None]; c=np.clip(c*g,0,255).astype(np.uint8)
        im=Image.fromarray(c,'RGB'); return im.rotate(90,expand=True) if vertical else im
    ww,hh=(h,w) if vertical else (w,h)
    rr=np.random.default_rng(51); streak=rr.random(hh)[:,None]
    t=np.clip(.35+.35*streak+.12*rr.random((hh,ww))+.06*np.sin(np.arange(ww)[None,:]*.0065+streak*6),0,1)[...,None]
    a=np.array([0x16,0x17,0x19]);b=np.array([0x22,0x23,0x26]); c=(a+(b-a)*t)
    g=np.linspace(1.25,.8,hh)[:,None,None]; c=np.clip(c*g,0,255).astype(np.uint8)
    im=Image.fromarray(c,'RGB'); return im.rotate(90,expand=True) if vertical else im
def woodtex_walnut(w,h,vertical):
    ww,hh=(h,w) if vertical else (w,h)
    yy,xx=np.mgrid[0:hh,0:ww].astype(np.float32)/S
    fy=yy+9*np.sin(xx*.012+np.sin(yy*.05)*1.5)+3*np.sin(xx*.047)
    ring=.5+.5*np.sin(fy*.21+2*np.sin(fy*.031))
    t=np.clip(ring*.75+np.random.default_rng(5).random((hh,ww))*.12,0,1)[...,None]
    a=np.array([0x2A,0x18,0x0E]);b=np.array([0x55,0x33,0x1C]); c=a+(b-a)*t
    g=np.linspace(1.1,.75,hh)[:,None,None]; c=np.clip(c*g,0,255).astype(np.uint8)
    im=Image.fromarray(c,'RGB'); return im.rotate(90,expand=True) if vertical else im
z=1.0; vw=1800-12; VH=1200
frameW=1800; frameH=1200
canvas=Image.new('RGB',(frameW*S,frameH*S),(0,0,0))
canvas.paste(woodtex(frameW*S,FR*S,False),(0,0)); canvas.paste(woodtex(frameW*S,FB*S,False),(0,(frameH-FB)*S))
canvas.paste(woodtex(FR*S,(frameH-FR-FB)*S,True),(0,FR*S)); canvas.paste(woodtex(FR*S,(frameH-FR-FB)*S,True),((frameW-FR)*S,FR*S))
view=img.crop((0,0,W*S,(frameH-FR-FB)*S)); canvas.paste(view,(FR*S,FR*S))
dc=ImageDraw.Draw(canvas,'RGBA')
# scrollbar
sbx=(FR+W)*S; dc.rectangle([sbx,FR*S,(frameW-FR)*S,(frameH-FB)*S],fill=C(0x2C2F33) if VAR=='alu' else C(0x3A3229) if VAR=='cashmere' else C(0x8A8274) if VAR=='creme' else C(0x0E0F10))
th=int(((frameH-FR-FB)/H)*(frameH-FR-FB)*S); dc.rounded_rectangle([sbx+2*S,FR*S+2*S,(frameW-FR)*S-2*S,FR*S+th],6,fill=C(0x3A3C41))
dc.rectangle([FR*S-2,FR*S-2,(frameW-FR)*S+2,(frameH-FB)*S+2],outline=(0,0,0,150),width=3)
for a_,b_ in (((0,0),(FR,FR)),((frameW,0),(frameW-FR,FR)),((0,frameH),(FR,frameH-FB)),((frameW,frameH),(frameW-FR,frameH-FB))):
    dc.line([a_[0]*S,a_[1]*S,b_[0]*S,b_[1]*S],fill=(0,0,0,115),width=2*S)
fnt=ImageFont.truetype(FD+'DejaVuSans-Bold.ttf',13*S); xx=(FR+6)*S
for chh in "NATURA  v1.0": dc.text((xx,(frameH-FB/2-8)*S),chh,font=fnt,fill=(30,33,38,200) if VAR in ('alu','cashmere','creme') else (233,217,190,140)); xx+=fnt.getlength(chh)+2*S
# plaque
ph=FB*.72; pw=ph*6.2; px=frameW-FR-pw-4; py=frameH-FB+(FB-ph)/2
dc.rounded_rectangle([px*S,(py+1.5)*S,(px+pw)*S,(py+ph+1.5)*S],int(ph*.22*S),fill=(0,0,0,110))
dc.rounded_rectangle([px*S,py*S,(px+pw)*S,(py+ph)*S],int(ph*.22*S),fill=C(0x2A2723))
dc.rounded_rectangle([(px+2)*S,(py+2)*S,(px+pw-2)*S,(py+ph-2)*S],int(ph*.2*S),fill=C(0x121211))
for sx_,a_ in ((px+ph*.32,.6),(px+pw-ph*.32,1.7)):
    r_=ph*.13; dc.ellipse([(sx_-r_)*S,(py+ph/2-r_)*S,(sx_+r_)*S,(py+ph/2+r_)*S],fill=C(0xB0A99D))
    dc.line([(sx_-r_*.7)*S,(py+ph/2)*S,(sx_+r_*.7)*S,(py+ph/2)*S],fill=C(0x4A453E),width=S)
logo=Image.open('/home/claude/NATURA/Resources/fiftyone3_logo.png').convert('RGBA')
ih_=int((ph-ph*.32)*S); lw_=int(ih_*logo.width/logo.height); lg=logo.resize((lw_,ih_),Image.LANCZOS)
lg.putalpha(lg.getchannel('A').point(lambda v:int(v*.92)))
ix_=int((px+ph*.62)*S); canvas.paste(lg,(ix_,int((py+ph*.16)*S)),lg)
ft=ImageFont.truetype(FD+'DejaVuSansCondensed-Bold.ttf',int(ph*.56*S)); s_="fiftyONE3"
tx_=ix_+lw_+int(ph*.22*S); areaw=int((px+pw-ph*.62)*S)-tx_; tw_=ft.getlength(s_)
bb=ft.getbbox(s_); dc.text((tx_+(areaw-tw_)/2,(py+ph/2)*S-(bb[3]+bb[1])/2),s_,font=ft,fill=lcdText)

canvas.convert('RGB').resize((frameW,frameH),Image.LANCZOS).save(f'/home/claude/guiprev/win_{VAR}.png')
# full instrument (whole scrollable content inside the frame)
full=Image.new('RGB',((W+2*FR)*S,(H+FR+FB)*S),(0,0,0))
full.paste(woodtex((W+2*FR)*S,FR*S,False),(0,0)); full.paste(woodtex((W+2*FR)*S,FB*S,False),(0,(H+FR)*S))
full.paste(woodtex(FR*S,H*S,True),(0,FR*S)); full.paste(woodtex(FR*S,H*S,True),((W+FR)*S,FR*S)); full.paste(img,(FR*S,FR*S))
pl=canvas.crop((int((px-4)*S),int((frameH-FB)*S),(frameW-FR)*S,frameH*S)); full.paste(pl,((W+2*FR)*S-pl.width-FR*S,(H+FR)*S))
full.convert('RGB').resize((W+2*FR,H+FR+FB),Image.LANCZOS).save(f'/home/claude/guiprev/full_{VAR}.png')
print('ok')
