import cv2, numpy as np
from PIL import Image, ImageDraw, ImageFont
S=3
src=Image.open('/mnt/user-data/uploads/f4ef02fd-image.png').convert('RGB')
big=src.resize((src.width*S,src.height*S),Image.LANCZOS)
a=np.array(big)[:,:,::-1].copy()          # BGR
mask=np.zeros(a.shape[:2],np.uint8)
def R(x0,y0,x1,y1): cv2.rectangle(mask,(int(x0*S),int(y0*S)),(int(x1*S),int(y1*S)),255,-1)
def L(pts,w=6.5):
    # only light, grey pixels along the path (the leader lines are white)
    m=np.zeros_like(mask)
    for (x0,y0),(x1,y1) in zip(pts,pts[1:]): cv2.line(m,(int(x0*S),int(y0*S)),(int(x1*S),int(y1*S)),255,int(w*S))
    mask[m>0]=255
# --- text to remove / replace (original-pixel coordinates)
R(262,10,422,46)                                   # title + subtitle
R(46,77,98,98); R(52,110,98,132); R(60,143,98,165)  # L3, L2, L1 labels
R(8,197,129,218); L([(125,210),(196,210),(219,243)])   # E1-Ep dial: label + line
R(38,239,99,322)                                   # D-pad block
R(46,324,99,340)                                   # Share
R(68,352,99,368); L([(97,362),(200,362),(281,290)])     # Mode: label + line
R(558,78,650,98); L([(560,86),(463,86),(388,191)])      # R3
R(558,110,650,132); L([(560,119),(462,119),(409,194)])  # R2
R(558,143,650,165)                                 # R1 label
R(558,201,605,225)                                 # E+ / E-
R(515,247,656,320)                                 # cross diagram + face labels
R(558,331,650,353)                                 # Options
R(558,354,610,370); L([(560,362),(460,362),(381,290)])  # Display
R(314,398,340,412)                                 # [PS]
out=cv2.inpaint(a,mask,9,cv2.INPAINT_TELEA)
img=Image.fromarray(out[:,:,::-1])
d=ImageDraw.Draw(img)
d.rounded_rectangle((432*S,377*S,646*S,453*S),radius=6*S,fill=(14,10,10),outline=(150,150,150),width=S)
NB='/usr/share/fonts/truetype/liberation/LiberationSansNarrow-Bold.ttf'
f=lambda s: ImageFont.truetype(NB,int(s*S))
WHITE=(232,228,228); RED=(222,24,36); BLUE=(70,165,225)
def T(x,y,txt,col,size=8.6,anchor='la'): d.text((x*S,y*S),txt,fill=col,font=f(size),anchor=anchor)
def right(x,y,a,b):            # left side: right-aligned at x
    T(x,y,a,WHITE,anchor='ra'); T(x,y+9,b,RED,anchor='ra')
def left(x,y,a,b):
    T(x,y,a,WHITE); T(x,y+9,b,RED)
# title
R2=None
T(341,13,'GTA IV & EPISODES',(248,248,248),15.5,'ma'); T(341,31,'WHEELMODCE MAPPING',BLUE,11,'ma')
# left side
right(97,79,'[L3]','Horn')
right(97,112,'[L2]','Headlights (auto / on / off)')
right(97,145,'[L1]  left paddle','Shift down')
T(97,250,'[D-Up]',WHITE,anchor='ra');   T(97,259,'Hazard lights',RED,anchor='ra')
T(97,269,'[D-Left]',WHITE,anchor='ra'); T(97,278,'Left indicator',RED,anchor='ra')
T(97,288,'[D-Right]',WHITE,anchor='ra'); T(97,297,'Right indicator',RED,anchor='ra')
right(97,327,'[Share / Create]','Display: all / gear only / off')
# right side
left(562,145,'[R1]  right paddle','Shift up')
left(562,204,'[E+]','Phone')
left(526,276,'[Cross]','Siren on / off')
left(562,334,'[Options]','Get out of the vehicle')
T(327,399,'[PS]',WHITE,anchor='ma'); T(327,408,'Change camera',RED,anchor='ma')
# legend box
lines=[('Keyboard F7',' - wheel on / off',WHITE),
       ('Paddles:',' from 1st, shift down = N,',WHITE),
       ('',' again when (nearly) stopped = R',WHITE),
       ('Gear display:',' shows the last button pressed',WHITE),
       ('Change any button:',' WheelModCE.ini  [ButtonMap]',WHITE)]
y=386
for a_,b_,c in lines:
    if a_: T(444,y,a_,RED,8)
    w=d.textlength(a_,font=f(8))/S if a_ else 0
    T(444+w,y,b_,WHITE,8); y+=12.4
img.save('/mnt/user-data/outputs/T248-WheelModCE-mapping.png')
img.resize((src.width*2,src.height*2),Image.LANCZOS).save('/tmp/preview2x.png')
print(img.size)
