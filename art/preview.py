import json,math
from PIL import Image, ImageDraw
import spec as S
O='out/';SC=2
im=Image.open(O+'panel.jpg').convert('RGBA')
def paste(img,cx,cy):
    im.alpha_composite(img,(int(round(cx*SC-img.width/2)),int(round(cy*SC-img.height/2))))
import random;random.seed(2)
for k in S.knobs:
    kid,x,y,sz=k[:4];rot=Image.open(O+f'knob_{sz}_rot.png');li=Image.open(O+f'knob_{sz}_light.png')
    a=random.uniform(-135,135);paste(rot.rotate(-a,resample=Image.BICUBIC),x,y);paste(li,x,y)
led=Image.open(O+'led_on.png')
for (sid,x,y,opts,l) in S.sels:
    paste(Image.open(O+'btn_sel.png'),x,y); n=len(opts);y0=y-(n-1)*S.LED_DY/2;paste(led,x+21,y0+random.randrange(n)*S.LED_DY)
for (tid,x,y,l) in S.togs: paste(Image.open(O+'btn_tog.png'),x,y); paste(led,x,y)
d=ImageDraw.Draw(im)
for i,(x,y) in enumerate(S.presets):
    paste(Image.open(O+('btn_preset_dn.png' if i==3 else 'btn_preset.png')),x,y)
for k,(x,y,w,h,t) in S.buttons.items():
    nm={'store':'wide','fact':'wide','oup':'oct','odn':'oct','panic':'top','pow':'top'}[k];paste(Image.open(O+f'btn_{nm}.png'),x,y)
kx,ky,kw,kh=S.keys;ww=kw/S.WHITES;wi=0;blacks=[]
wk=Image.open(O+'key_white.png');bk=Image.open(O+'key_black.png');wkd=Image.open(O+'key_white_dn.png')
for n in range(S.LOW_NOTE,S.LOW_NOTE+S.NUM_KEYS):
    if n%12 in (1,3,6,8,10): blacks.append(wi)
    else:
        img=wkd if n==60 else wk; im.alpha_composite(img,(int(round((kx+wi*ww+.6)*SC)),int(ky*SC)));wi+=1
for b in blacks: im.alpha_composite(bk,(int(round((kx+b*ww-ww*.3)*SC)),int(ky*SC)))
rid=Image.open(O+'wheel_ridges.png').convert('RGBA');sh=Image.open(O+'wheel_shade.png')
for k,(x,y,w,h,t) in S.wheels.items():
    im.alpha_composite(rid.crop((0,100,rid.width,100+sh.height)),(x*SC,y*SC)); im.alpha_composite(sh,(x*SC,y*SC))
lx,ly,lw,lh=S.lcd
lc=Image.new('RGBA',(lw*SC,lh*SC));g=ImageDraw.Draw(lc)
for yy in range(lh*SC): g.line([(0,yy),(lw*SC,yy)],fill=(int(51-25*yy/(lh*SC)),int(96-40*yy/(lh*SC)),int(230-60*yy/(lh*SC)),255))
im.alpha_composite(lc,(lx*SC,ly*SC));im.alpha_composite(Image.open(O+'lcd_glass.png'),(lx*SC,ly*SC))
im.convert('RGB').save('/home/claude/art/preview.png')
im.convert('RGB').crop((0,0,1300,900)).save('/home/claude/art/prev_crop1.png')
im.convert('RGB').crop((1600,100,2480,950)).save('/home/claude/art/prev_crop2.png')
im.convert('RGB').crop((0,1100,1400,1640)).save('/home/claude/art/prev_crop3.png')
