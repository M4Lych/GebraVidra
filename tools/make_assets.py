import numpy as np, subprocess, wave, pathlib, sys
from PIL import Image, ImageDraw, ImageFont
W,H=960,540
MARKER=[(11,222,33),(244,7,155),(3,90,250),(250,201,1),(77,13,210),(19,240,180),(201,101,5),(128,64,32)]
def aurora(w,h,p):
    x,y=np.meshgrid(np.linspace(0,1,w),np.linspace(0,1,h)); a=2*np.pi*p
    img=np.zeros((h,w,3))+np.array([6,10,24])+y[...,None]*np.array([4,14,22])
    for i,col in enumerate([(30,210,150),(40,130,230),(150,70,210)]):
        c=.28+.14*i+.09*np.sin(2*np.pi*x*(1.1+.4*i)+a+i*2)+.04*np.sin(2*np.pi*x*3-a*(1+i%2)+i)
        d=y-c; band=np.exp(-(d/np.where(d<0,.16,.035))**2)
        rays=.75+.25*np.sin(2*np.pi*(x*(14+5*i))+a*(2 if i%2 else -2))
        img+=(band*rays*.8)[...,None]*np.array(col)
    return np.clip(img,0,255).astype(np.uint8)
root=pathlib.Path(__file__).resolve().parent.parent
pack=root/"pack"; pack.mkdir(parents=True,exist_ok=True)
try: font=ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",150)
except OSError: font=ImageFont.load_default()
icon=Image.fromarray(aurora(256,256,.2)); d=ImageDraw.Draw(icon)
d.text((128,128),"GV",font=font,fill=(255,255,255),anchor="mm")
icon.save(pack/"pack_icon.png")
# seamless 8 s sample clip
(root/"videos").mkdir(exist_ok=True)
sr=44100; t=np.arange(sr*8)/sr
s=sum(np.sin(2*np.pi*f*t) for f in (220,277.5,330))/3*(.6+.4*np.sin(2*np.pi*t/8))*.15
with wave.open("/tmp/pad.wav","wb") as w:
    w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr); w.writeframes((s*32767).astype("<i2").tobytes())
p=subprocess.Popen(["ffmpeg","-y","-loglevel","error","-f","rawvideo","-pix_fmt","rgb24","-s","640x360","-r","30","-i","-",
  "-i","/tmp/pad.wav","-vf","scale=1280:720","-c:v","libx264","-profile:v","main","-pix_fmt","yuv420p","-crf","25",
  "-c:a","aac","-b:a","96k","-movflags","+faststart","-shortest",str(root/"videos/aurora.mp4")],stdin=subprocess.PIPE)
for n in range(240): p.stdin.write(aurora(640,360,n/240).tobytes())
p.stdin.close(); assert p.wait()==0
