# Original artwork (no EA assets): a sprout growing out of a monitor with a play mark.
from PIL import Image, ImageDraw, ImageFilter
import sys, math
N=1024
def bez(p0,p1,p2,p3,n=60):
    return [tuple((1-t)**3*a+3*(1-t)**2*t*b+3*(1-t)*t*t*c+t**3*d for a,b,c,d in zip(p0,p1,p2,p3)) for t in [i/n for i in range(n+1)]]
def grad(top,bot):
    g=Image.new('RGB',(1,N)); [g.putpixel((0,y),tuple(int(a+(b-a)*y/N) for a,b in zip(top,bot))) for y in range(N)]
    return g.resize((N,N))
def big_icon():
    im=Image.new('RGBA',(N,N),(0,0,0,0))
    m=Image.new('L',(N,N),0); ImageDraw.Draw(m).rounded_rectangle((24,24,1000,1000),210,fill=255)
    im.paste(grad((92,58,170),(34,20,82)),(0,0),m)
    d=ImageDraw.Draw(im); d.rounded_rectangle((24,24,1000,1000),210,outline=(20,12,48,255),width=26)
    # monitor
    d.rounded_rectangle((452,820,572,900),10,fill=(24,30,44)); d.rounded_rectangle((342,880,682,930),25,fill=(24,30,44))
    d.rounded_rectangle((170,440,854,840),64,fill=(24,30,44)); d.rounded_rectangle((214,484,810,796),34,fill=(126,214,82))
    d.polygon([(214,700),(400,640),(620,716),(810,650),(810,762),(776,796),(248,796),(214,762)],fill=(88,176,56))
    d.polygon([(446,548),(446,736),(612,642)],fill=(255,255,255))
    # stem and leaves
    o=(18,66,28,255)
    stem=bez((512,484),(500,400),(530,330),(512,250))
    [d.ellipse((x-36,y-36,x+36,y+36),fill=o) for x,y in stem]; [d.ellipse((x-19,y-19,x+19,y+19),fill=(74,168,58)) for x,y in stem]
    def leaf(side,c,c2):
        f=lambda p:(512+side*p[0],p[1])
        pts=bez(f((0,300)),f((50,120)),f((210,60)),f((330,110)))+bez(f((330,110)),f((300,270)),f((130,360)),f((0,300)))
        d.polygon(pts,fill=c); d.line(pts+pts[:2],fill=o,width=26,joint='curve')
        d.line(bez(f((30,284)),f((110,230)),f((190,180)),f((262,146))),fill=c2,width=16,joint='curve')
    leaf(-1,(112,206,72),(70,156,50)); leaf(1,(142,226,86),(84,176,58))
    return im
def small_icon():
    im=Image.new('RGBA',(N,N),(0,0,0,0))
    d=ImageDraw.Draw(im); d.rounded_rectangle((8,8,1016,1016),190,fill=(66,40,132,255))
    d.rounded_rectangle((90,470,934,930),90,fill=(16,20,32)); d.rounded_rectangle((160,540,864,860),40,fill=(126,214,82))
    d.polygon([(420,560),(420,840),(670,700)],fill=(255,255,255))
    d.rectangle((468,300,556,480),fill=(74,168,58))
    for side,c in((-1,(112,206,72)),(1,(150,232,92))):
        f=lambda p:(512+side*p[0],p[1])
        d.polygon(bez(f((0,400)),f((30,130)),f((230,60)),f((430,110)))+bez(f((430,110)),f((390,330)),f((190,450)),f((0,400))),fill=c)
    return im
big=big_icon(); little=small_icon()
out=sys.argv[1]; big.save(out+'/app.png')
sizes=[16,20,24,32,40,48,64,128,256]
frames=[(little if z<=32 else big).resize((z,z),Image.LANCZOS) for z in sizes]
frames[-1].save(out+'/app.ico',sizes=[(z,z) for z in sizes],append_images=frames[:-1])
if len(sys.argv)>2:
    sheet=Image.new('RGB',(800,280),(240,240,240)); x=10
    for z,t in reversed(list(zip(sizes,frames))):
        sheet.paste(t,(x,10),t); k=t.resize((z*3,z*3),0) if z<=32 else None
        if k: sheet.paste(k,(x,150),k)
        x+=max(z,z*3 if k else 0)+8
    sheet.save(sys.argv[2])
