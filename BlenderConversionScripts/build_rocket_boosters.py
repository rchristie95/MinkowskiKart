"""Builds the solid rocket booster model. Game coordinates: +X right, +Y up, +Z forward.
Origin at the middle of the casing. Usage: python make_srb.py <out dir> <repository>"""
import sys,numpy as np
sys.path.insert(0,sys.argv[2]+'/BlenderConversionScripts')
from split_kart_wheels import write_spm
from PIL import Image,ImageDraw,ImageFont
out=sys.argv[1]; W,H=1024,512; R=.085; rng=np.random.default_rng(3)
# Texture: u runs along the booster (0 nozzle, 1 nose), v around it
im=Image.new('RGB',(W,H),(226,226,220)); d=ImageDraw.Draw(im); X=lambda u:int(u*W)
def band(a,b,c): d.rectangle((X(a),0,X(b),H),fill=c)
band(0,.06,(38,36,36)); band(.06,.17,(196,194,186)); band(.165,.175,(60,60,62))
for u in (.33,.50,.67): band(u-.008,u+.008,(150,150,148)); band(u-.002,u+.002,(70,70,72))
band(.735,.775,(24,24,26)); band(.80,.815,(200,70,28)); band(.845,.853,(90,90,92))
for u in (.175,.33,.50,.67,.845):
    for v in range(0,H,32): d.ellipse((X(u)-2,v+14,X(u)+2,v+18),fill=(110,110,110))
try: font=ImageFont.truetype('arialbd.ttf',74)
except OSError: font=ImageFont.load_default()
def text(flip):
    t=Image.new('RGBA',(300,90),(0,0,0,0)); ImageDraw.Draw(t).text((150,45),'E = mc²',font=ImageFont.truetype('arialbd.ttf',60),fill=(28,60,140,255),anchor='mm')
    return t.transpose(Image.FLIP_TOP_BOTTOM) if flip else t.transpose(Image.ROTATE_180)
r=text(True)  # outer side of the right booster, across the seam of the texture
for y in (-45,H-45): im.paste(r,(X(.36),y),r)
l=text(False); im.paste(l,(X(.36),H//2-45),l)
a=np.asarray(im).astype(float); u=np.linspace(0,1,W)[None,:,None]; a*=1-.55*np.exp(-u/.07); a*=1-.04*rng.random((H,W,1)); a*=1-.07*(rng.random((H,1,1))>.93)
Image.fromarray(a.clip(0,255).astype('uint8')).resize((512,256),Image.LANCZOS).save(out+'/mk_srb.png')
T=[]; N=28
def ring(prof,uv,x0=0,y0=0,n=N,normals=None):
    prof=np.array(prof,float); seg=np.diff(prof,axis=0); nn=np.stack([seg[:,0],-seg[:,1]],1); nn/=np.linalg.norm(nn,axis=1)[:,None] # z,r
    for s in range(len(seg)):
        for i in range(n):
            q=[]
            for (k,j) in ((s,i),(s+1,i),(s+1,i+1),(s,i+1)):
                p=2*np.pi*j/n; z,r=prof[k]; c,e=np.cos(p),np.sin(p)
                nr,nz=(nn[s,0],nn[s,1]) if normals is None else normals[k]
                q.append(np.r_[x0+r*c,y0+r*e,z,nr*c,nr*e,nz,uv[k],j/n])
            A,B,C,D=q
            for t in ((A,B,C),(A,C,D)):
                g=np.cross(t[1][:3]-t[0][:3],t[2][:3]-t[0][:3])
                if np.linalg.norm(g)<1e-12: continue
                m=sum(v[3:6] for v in t); T.append(list(t) if np.dot(g,m)>0 else [t[0],t[2],t[1]])
L=.42 # half length of the casing
nose=[(L+.17*np.sin(a),R*np.cos(a)) for a in np.linspace(0,np.pi/2,8)]
z=[(-L-.02,R*1.42),(-L+.10,R*1.02),(-L+.10,R),(L,R)]; uv=lambda z:.06+.94*(z+L+.02)/(2*L+.19)
ring(z,[uv(a) for a,_ in z])
nt=[(R*0+np.cos(a)/R,np.sin(a)/.17) for a in np.linspace(0,np.pi/2,8)]; nt=[(x/np.hypot(x,y),y/np.hypot(x,y)) for x,y in nt]
ring(nose,[min(uv(a),.995) for a,_ in nose],normals=nt)
for c in (-.14,.0,.14,-L+.13,L-.02): ring([(c-.012,R),(c-.012,R*1.07),(c+.012,R*1.07),(c+.012,R)],[uv(c)]*4)
ring([(-L-.02,R*.55),(-L-.02,R*1.42)],[.03,.05]) # closing plate of the skirt
ring([(-L-.02,R*.55),(-L-.10,R*.98)],[.04,.01]); ring([(-L-.10,R*.98),(-L-.10,R*.90),(-L-.02,R*.45),(-L-.021,.0)],[.01,.01,.03,.03])
def box(c,h,u=.17):
    c,h=np.array(c),np.array(h)
    for ax in range(3):
        for s in (-1,1):
            n=np.zeros(3); n[ax]=s; a=np.zeros(3); b=np.zeros(3); a[(ax+1)%3]=h[(ax+1)%3]; b[(ax+2)%3]=h[(ax+2)%3]; p=c+n*h
            q=[np.r_[p+i*a+j*b,n,u,.5] for i,j in ((-1,-1),(1,-1),(1,1),(-1,1))]
            for t in ((q[0],q[1],q[2]),(q[0],q[2],q[3])): T.append(list(t) if s>0 else [t[0],t[2],t[1]])
# Struts and a thrust block towards the kart, which is at -X (the left booster is turned round)
for c in (-.27,.27): box((-R-.05,-.02,c),(.055,.012,.016)); box((-R-.10,-.02,c),(.008,.035,.035))
T=np.array(T,float); M=T[:,::-1].copy(); M[...,0]*=-1; M[...,3]*=-1; M[...,7]+=.5
for n,t in (('right',T),('left',M)): print(n,write_spm(f'{out}/mk_srb_{n}.spm',t,'mk_srb.png'),len(t),'triangles',t[...,:3].min((0,1)).round(3),t[...,:3].max((0,1)).round(3))
np.save(sys.argv[3]+'/srb.npy',T)

# --- Flame, attached to the nozzle: origin at the nozzle, burning to -Z -------
FW, FH = 256, 128
u = np.linspace(0, 1, FW)[None, :]; v = np.arange(FH)[:, None] / FH
streak = np.zeros((FH, FW))
for k, amount in ((3, .5), (7, .3), (13, .2)):
    streak += amount * np.sin(2 * np.pi * (k * 2 * v + rng.random()) + 5 * u * rng.random())
inner = (v >= .5)
stops = [0, .25, .6, 1]
outer_rgb = np.stack([np.interp(u, stops, c) for c in ((255, 255, 250, 200), (190, 140, 80, 40), (70, 35, 12, 5))], -1)
inner_rgb = np.stack([np.interp(u, stops, c) for c in ((255, 255, 255, 255), (252, 235, 180, 110), (225, 170, 70, 20))], -1)
rgb = np.where(inner[..., None], inner_rgb, outer_rgb)
alpha = np.where(inner, 245 * (1 - u ** 2.5), 190 * (1 - u) ** .8) * (1 + .22 * streak * (.3 + u))
Image.fromarray(np.concatenate([np.broadcast_to(rgb, (FH, FW, 3)), alpha[..., None]], -1).clip(0, 255).astype('uint8')).save(out + '/mk_srb_flame.png')
T = []
def flame(radius, length, v0):
    s = np.linspace(0, 1, 9); r = radius * np.interp(s, [0, .18, .5, 1], [.85, 1.12, .8, .02])
    first = len(T); ring([(-length * a, b) for a, b in zip(s, r)], [min(max(a, .01), .97) for a in s], n=16)
    for t in T[first:]:
        for q in t: q[7] = v0 + .02 + (q[7] % 1.0001) * .46
flame(R * 1.0, .62, 0.); flame(R * .62, .40, .5)
T = np.array(T, float); print('flame', write_spm(out + '/mk_srb_flame.spm', T, 'mk_srb_flame.png'), len(T))
